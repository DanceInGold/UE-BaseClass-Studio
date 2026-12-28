import { decodeLandTile, lookupTile, MAP_ENTRY_SIZE, MAP_HEADER_SIZE, readEntry, readMapHeader, tileKey, type LandMap, type LandTile, type MapEntry, type MapInfo, type TileLookup } from './format.js';

export interface ByteRange {
  at: number;
  length: number;
}

/** Eine Kartendatei, aus der sich Ausschnitte lesen lassen: über das Plugin aus dem Projekt oder eine gewählte Datei. */
export interface MapFile {
  size: number;
  read(ranges: ByteRange[]): Promise<Uint8Array[]>;
}

/** So viel holt eine Anfrage höchstens. Das Plugin nimmt nicht mehr als `MAX_MAP_READ` an. */
export const MAX_MAP_READ = 4 * 1024 * 1024;
const CHUNK = 1024 * 1024;
const TILES_PER_READ = 48;
const PARALLEL = 3;
/** So viele Kacheln bleiben im Speicher, die am längsten nicht gebrauchten fallen heraus. */
const KEEP = 600;

async function readLong(file: MapFile, at: number, length: number): Promise<Uint8Array> {
  const out = new Uint8Array(length);
  const offsets = Array.from({ length: Math.ceil(length / CHUNK) }, (_, i) => i * CHUNK);
  const work = async () => {
    for (let o = offsets.shift(); o !== undefined; o = offsets.shift()) out.set((await file.read([{ at: at + o, length: Math.min(CHUNK, length - o) }]))[0]!, o);
  };
  await Promise.all(Array.from({ length: PARALLEL }, work));
  return out;
}

/** Verzeichnis in seiner Dateiform. Eine Weltkarte hat fast eine Million Einträge, als Objekte wären das einige 100 MB. */
class Directory {
  private readonly view: DataView;
  private readonly count: number;
  private readonly found = new Map<number, MapEntry | undefined>();

  constructor(bytes: Uint8Array) {
    this.view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    this.count = bytes.byteLength / MAP_ENTRY_SIZE;
  }

  get(key: number): MapEntry | undefined {
    if (this.found.has(key)) return this.found.get(key);
    let [low, high] = [0, this.count];
    while (low < high) {
      const mid = (low + high) >> 1;
      const at = mid * MAP_ENTRY_SIZE;
      if (tileKey(this.view.getUint8(at), this.view.getUint16(at + 4, true), this.view.getUint16(at + 6, true)) < key) low = mid + 1;
      else high = mid;
    }
    const entry = low < this.count ? readEntry(this.view, low) : undefined;
    const match = entry && tileKey(entry.stage, entry.column, entry.row) === key ? entry : undefined;
    this.found.set(key, match);
    return match;
  }
}

/**
 * Kartenpaket, das nicht ganz geladen wird: Am Anfang kommt nur das Verzeichnis, jede Kachel erst, wenn jemand sie
 * braucht. So geht auch „Ganze Welt genau“ mit fast 1 GB. `onChange` meldet, dass neue Kacheln da sind.
 */
export class StreamedMap implements LandMap {
  onChange: () => void = () => undefined;
  private readonly tiles = new Map<MapEntry, LandTile | null>();
  /** Zuletzt gewünschte stehen hinten und kommen zuerst dran. */
  private readonly wanted = new Set<MapEntry>();
  private readonly loading = new Set<MapEntry>();
  private running = 0;
  private scheduled = false;

  private constructor(
    private readonly file: MapFile,
    readonly info: MapInfo,
    readonly maxStage: number,
    private readonly entries: Directory,
  ) {}

  static async open(file: MapFile): Promise<StreamedMap> {
    const header = (await file.read([{ at: 0, length: Math.min(MAP_HEADER_SIZE, file.size) }]))[0]!;
    const { maxStage, count, metaAt, metaSize, indexAt } = readMapHeader(header, file.size);
    const [meta, index] = await Promise.all([readLong(file, metaAt, metaSize), readLong(file, indexAt, count * MAP_ENTRY_SIZE)]);
    return new StreamedMap(file, JSON.parse(new TextDecoder().decode(meta)) as MapInfo, maxStage, new Directory(index));
  }

  /** Kacheln, die gerade fehlen. */
  get pending(): number {
    return this.wanted.size + this.loading.size;
  }

  lookup(stage: number, column: number, row: number): TileLookup {
    return lookupTile(this.entries, stage, column, row);
  }

  /** Schon geladene Kachel, ohne sie anzufordern. */
  peek(entry: MapEntry): LandTile | null | undefined {
    return this.tiles.get(entry);
  }

  tile(entry: MapEntry): LandTile | null | undefined {
    const known = this.tiles.get(entry);
    if (known !== undefined) {
      this.tiles.delete(entry);
      this.tiles.set(entry, known);
      return known;
    }
    if (!this.loading.has(entry)) {
      this.wanted.delete(entry);
      this.wanted.add(entry);
      this.schedule();
    }
    return undefined;
  }

  /** Vergisst Wünsche, die noch nicht unterwegs sind, z. B. weil der Ausschnitt weitergezogen ist. */
  forgetWanted(): void {
    this.wanted.clear();
  }

  private schedule(): void {
    if (this.scheduled) return;
    this.scheduled = true;
    // Erst alles sammeln, was ein Bild braucht, dann zusammen holen
    setTimeout(() => {
      this.scheduled = false;
      while (this.running < PARALLEL && this.wanted.size) void this.loadNext();
    }, 0);
  }

  private async loadNext(): Promise<void> {
    const batch: MapEntry[] = [];
    let bytes = 0;
    for (const entry of [...this.wanted].reverse()) {
      if (batch.length && (batch.length >= TILES_PER_READ || bytes + entry.size > CHUNK)) break;
      batch.push(entry);
      bytes += entry.size;
      this.wanted.delete(entry);
      this.loading.add(entry);
    }
    this.running++;
    let failed = false;
    try {
      const blobs = await this.file.read(batch.map((e) => ({ at: e.offset, length: e.size })));
      batch.forEach((entry, i) => this.tiles.set(entry, decodeLandTile(blobs[i]!)));
      for (const old of this.tiles.keys()) {
        if (this.tiles.size <= KEEP) break;
        this.tiles.delete(old);
      }
    } catch {
      // Verbindung weg: Beim nächsten Zeichnen wird neu gefragt, bis dahin gilt die gröbere Karte
      failed = true;
      this.wanted.clear();
    }
    for (const entry of batch) this.loading.delete(entry);
    this.running--;
    if (this.wanted.size) this.schedule();
    if (!failed) this.onChange();
  }
}
