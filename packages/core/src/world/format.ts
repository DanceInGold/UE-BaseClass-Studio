/**
 * Kartenpaket `.bcsmap`: eine Kachelpyramide in einer Datei, little-endian. Die App liest es für die Weltkarte,
 * das Spiel über den Baustein `ws_tiles`. Beschreibung: docs/konzepte/weltsystem.md.
 *
 *   Kopf (64 Byte)   "BCSMAP01", Version, höchste Stufe, Zahl der Einträge, Ort von Verzeichnis und Beschreibung
 *   Kacheln          je Kachel Ebenen: Kennung, Länge, Inhalt. Unbekannte Ebenen überspringt der Leser (D-12)
 *   Beschreibung     JSON: Name, Quellen, Namensnennung
 *   Verzeichnis      24 Byte je Kachel, sortiert nach Stufe, Zeile, Spalte
 *   Höhen            zweites Verzeichnis in derselben Form, Ort und Anzahl im Kopf ab Byte 40. Ohne Höhen 0
 *
 * Kacheln ganz aus Wasser oder Land stehen nur im Verzeichnis (D-4): Jeder Eintrag kennt den Zustand seiner vier
 * Kinder. Fehlt eine Kachel, gilt der Zustand, den der nächste vorhandene Vorfahr für diesen Zweig nennt.
 */
export const MAP_MAGIC = 'BCSMAP01';
export const MAP_VERSION = 1;
export const MAP_HEADER_SIZE = 64;
export const MAP_ENTRY_SIZE = 24;
/** Kantenlänge einer Kachel in Kachel-Einheiten. Punkte liegen von 0 bis 65535. */
export const TILE_EXTENT = 65535;

export const TileState = {
  /** Ganz Wasser, bis zur feinsten Stufe. */
  Water: 0,
  /** Ganz Land, bis zur feinsten Stufe. */
  Land: 1,
  /** Hat einen eigenen Eintrag. */
  Entry: 2,
  /** Das Paket weiß hier nichts Feineres, die gröbere Kachel gilt weiter. */
  Coarser: 3,
} as const;

/** Ebenen einer Kachel. Weitere kommen später dazu, etwa Wassertiefen (GEBCO) und Seezeichen (OpenSeaMap). */
export const MapLayer = { Land: 1, Depth: 2, SeaMarks: 3, Heights: 4 } as const;

/** Höhenkachel: 64 Zellen je Kante, dazu zwei Punkte Rand auf jeder Seite. Jede Kachel reicht damit für sich allein. */
export const HEIGHT_CELLS = 64;
export const HEIGHT_BORDER = 2;
export const HEIGHT_SAMPLES = HEIGHT_CELLS + 1 + 2 * HEIGHT_BORDER;

export interface MapEntry {
  stage: number;
  column: number;
  row: number;
  /** Zustand der eigenen Kachel, wenn sie keinen Inhalt hat: Wasser oder Land. Mit Inhalt: Entry. */
  own: number;
  /** Zustand der Kinder: 0 Nordwest, 1 Nordost, 2 Südwest, 3 Südost. */
  children: [number, number, number, number];
  offset: number;
  size: number;
}

/** Landflächen einer Kachel. Koordinaten von 0 bis 65535, x nach Osten, y nach Süden. */
export interface LandTile {
  /** x, y je Punkt. */
  points: Uint16Array;
  /** Drei Punkte je Dreieck, von oben gesehen gegen den Uhrzeigersinn (Norden oben). */
  triangles: Uint16Array;
  /**
   * Zwei Punkte je Stück Küste, Land liegt in Laufrichtung links. Kachelränder sind keine Küste. Mit Flüssen oder Häfen steht erst die
   * Meeresküste, dann das Flussufer, dann der Kai. Dazwischen je ein Stück mit zweimal demselben Punkt als Trenner, siehe `coastBanks`.
   */
  coast: Uint16Array;
}

export interface MapSource {
  name: string;
  license: string;
  attribution: string;
  /** Stand der Rohdaten, soweit bekannt. */
  date?: string;
}

export interface MapInfo {
  name: string;
  sources: MapSource[];
  /** Bis zu dieser Stufe weltweit. */
  worldStage: number;
  /** Gebiete mit feineren Stufen: Name, Westen, Süden, Osten, Norden in Grad, Stufe. */
  regions: { name: string; bounds: [number, number, number, number]; stage: number }[];
  /** Feinste Stufe der Höhen, weltweit und je Revier. Fehlt, wenn das Paket keine Höhen hat. */
  heights?: { worldStage: number; stage: number };
  /** Auswahl aus world/map-packages.json, wenn `world-map setup` das Paket gebaut hat. */
  selection?: string[];
  /** Woraus das Paket gebaut wurde. Gleich: `setup` nimmt es noch einmal, statt neu zu bauen. */
  setupKey?: string;
}

/** Sortierschlüssel wie im Verzeichnis. Passt in eine genaue Zahl, weil die Stufe höchstens 16 ist. */
export function tileKey(stage: number, column: number, row: number): number {
  return stage * 2 ** 32 + row * 65536 + column;
}

/** Reiht Küstenstücke nach Ufern auf, mit Trennern nur, wenn es welche gibt. */
export function joinBanks(sea: number[], river: number[], quay: number[]): number[] {
  return river.length || quay.length ? [...sea, 0, 0, ...river, 0, 0, ...quay] : sea;
}

/** Ufer je Stück Küste: 0 Meer, 1 Fluss, 2 Kai. Trenner bekommen 255. */
export function coastBanks(t: LandTile): Uint8Array {
  const out = new Uint8Array(t.coast.length / 2);
  let bank = 0;
  for (let i = 0; i < out.length; i++) {
    if (t.coast[i * 2] === t.coast[i * 2 + 1]) {
      bank++;
      out[i] = 255;
    } else out[i] = bank;
  }
  return out;
}

export function encodeLandTile(t: LandTile): Uint8Array {
  const bytes = 12 + (t.points.length + t.triangles.length + t.coast.length) * 2;
  const out = new Uint8Array(8 + bytes);
  const view = new DataView(out.buffer);
  view.setUint32(0, MapLayer.Land, true);
  view.setUint32(4, bytes, true);
  view.setUint32(8, t.points.length / 2, true);
  view.setUint32(12, t.triangles.length / 3, true);
  view.setUint32(16, t.coast.length / 2, true);
  let at = 20;
  for (const list of [t.points, t.triangles, t.coast]) {
    for (let i = 0; i < list.length; i++, at += 2) view.setUint16(at, list[i]!, true);
  }
  return out;
}

export function decodeLandTile(blob: Uint8Array): LandTile | null {
  const view = new DataView(blob.buffer, blob.byteOffset, blob.byteLength);
  let at = 0;
  while (at + 8 <= blob.byteLength) {
    const layer = view.getUint32(at, true);
    const size = view.getUint32(at + 4, true);
    at += 8;
    if (at + size > blob.byteLength) return null;
    if (layer === MapLayer.Land) {
      if (size < 12) return null;
      const counts = [view.getUint32(at, true) * 2, view.getUint32(at + 4, true) * 3, view.getUint32(at + 8, true) * 2];
      if (12 + (counts[0]! + counts[1]! + counts[2]!) * 2 !== size) return null;
      let pos = at + 12;
      const read = (n: number) => {
        const list = new Uint16Array(n);
        for (let i = 0; i < n; i++, pos += 2) list[i] = view.getUint16(pos, true);
        return list;
      };
      return { points: read(counts[0]!), triangles: read(counts[1]!), coast: read(counts[2]!) };
    }
    at += size;
  }
  return null;
}

/** Kopf mit Verzeichnissen und Beschreibung. `entries` und `heights` müssen schon Offsets und Größen haben. */
export function encodeIndex(entries: MapEntry[], info: MapInfo, dataEnd: number, heights: MapEntry[] = []): { header: Uint8Array; tail: Uint8Array } {
  const byKey = (a: MapEntry, b: MapEntry) => tileKey(a.stage, a.column, a.row) - tileKey(b.stage, b.column, b.row);
  const sorted = [...entries].sort(byKey);
  const all = [...sorted, ...[...heights].sort(byKey)];
  const meta = new TextEncoder().encode(JSON.stringify(info));
  const header = new Uint8Array(MAP_HEADER_SIZE);
  const h = new DataView(header.buffer);
  for (let i = 0; i < 8; i++) header[i] = MAP_MAGIC.charCodeAt(i);
  h.setUint32(8, MAP_VERSION, true);
  h.setUint32(12, sorted.reduce((m, e) => Math.max(m, e.stage), 0), true);
  h.setUint32(16, sorted.length, true);
  h.setUint32(20, meta.length, true);
  h.setBigUint64(24, BigInt(dataEnd), true);
  h.setBigUint64(32, BigInt(dataEnd + meta.length), true);
  if (heights.length) {
    h.setBigUint64(40, BigInt(dataEnd + meta.length + sorted.length * MAP_ENTRY_SIZE), true);
    h.setUint32(48, heights.length, true);
  }
  const tail = new Uint8Array(meta.length + all.length * MAP_ENTRY_SIZE);
  tail.set(meta, 0);
  const t = new DataView(tail.buffer);
  all.forEach((e, i) => {
    const at = meta.length + i * MAP_ENTRY_SIZE;
    t.setUint8(at, e.stage);
    t.setUint8(at + 1, e.children[0] | (e.children[1] << 2) | (e.children[2] << 4) | (e.children[3] << 6));
    t.setUint8(at + 2, e.own);
    t.setUint16(at + 4, e.column, true);
    t.setUint16(at + 6, e.row, true);
    t.setUint32(at + 8, e.size, true);
    t.setBigUint64(at + 16, BigInt(e.offset), true);
  });
  return { header, tail };
}

export interface MapIndex {
  info: MapInfo;
  maxStage: number;
  entries: MapEntry[];
  /** Höhenkacheln. Größe 0: hier ist alles Meer. Ohne eigenen Eintrag gilt der nächste Vorfahr. */
  heights: MapEntry[];
}

const viewOf = (b: Uint8Array) => new DataView(b.buffer, b.byteOffset, b.byteLength);

/** Prüft den Kopf und sagt, wo Beschreibung und Verzeichnisse liegen. */
export function readMapHeader(header: Uint8Array, fileSize: number) {
  if (header.byteLength < MAP_HEADER_SIZE || String.fromCharCode(...header.subarray(0, 8)) !== MAP_MAGIC) throw new Error('Keine Kartendatei (.bcsmap).');
  const h = viewOf(header);
  const version = h.getUint32(8, true);
  if (version !== MAP_VERSION) throw new Error(`Kartendatei hat Version ${version}, erwartet ist ${MAP_VERSION}.`);
  const heightsAt = Number(h.getBigUint64(40, true));
  const out = {
    maxStage: h.getUint32(12, true),
    count: h.getUint32(16, true),
    metaSize: h.getUint32(20, true),
    metaAt: Number(h.getBigUint64(24, true)),
    indexAt: Number(h.getBigUint64(32, true)),
    heightsAt,
    heightCount: heightsAt ? h.getUint32(48, true) : 0,
  };
  if (out.metaAt + out.metaSize > fileSize || out.indexAt + out.count * MAP_ENTRY_SIZE > fileSize || heightsAt + out.heightCount * MAP_ENTRY_SIZE > fileSize) throw new Error('Kartendatei ist unvollständig.');
  return out;
}

/** Liest Kopf, Beschreibung und Verzeichnis. `read` holt einen Ausschnitt der Datei. */
export function readMapIndex(read: (at: number, length: number) => Uint8Array, fileSize: number): MapIndex {
  const { maxStage, count, metaSize, metaAt, indexAt, heightsAt, heightCount } = readMapHeader(read(0, Math.min(MAP_HEADER_SIZE, fileSize)), fileSize);
  const info = JSON.parse(new TextDecoder().decode(read(metaAt, metaSize))) as MapInfo;
  const entries = readEntries(viewOf(read(indexAt, count * MAP_ENTRY_SIZE)), count);
  const heights = heightCount ? readEntries(viewOf(read(heightsAt, heightCount * MAP_ENTRY_SIZE)), heightCount) : [];
  return { info, maxStage, entries, heights };
}

function readEntries(view: DataView, count: number): MapEntry[] {
  return Array.from({ length: count }, (_, i) => readEntry(view, i));
}

/** Der i-te Eintrag eines Verzeichnisses. */
export function readEntry(view: DataView, i: number): MapEntry {
  const at = i * MAP_ENTRY_SIZE;
  const c = view.getUint8(at + 1);
  return {
    stage: view.getUint8(at),
    children: [c & 3, (c >> 2) & 3, (c >> 4) & 3, (c >> 6) & 3],
    own: view.getUint8(at + 2),
    column: view.getUint16(at + 4, true),
    row: view.getUint16(at + 6, true),
    size: view.getUint32(at + 8, true),
    offset: Number(view.getBigUint64(at + 16, true)),
  };
}

export interface TileLookup {
  /** Eintrag mit Inhalt, der für die gesuchte Kachel gilt: sie selbst oder ein Vorfahr. `null`: ganz Wasser oder Land. */
  entry: MapEntry | null;
  land: boolean;
}

/** Was für eine Kachel gilt. `entries` nach `tileKey`. */
export function lookupTile(entries: { get(key: number): MapEntry | undefined }, stage: number, column: number, row: number): TileLookup {
  let best: MapEntry | null = null;
  let land = false;
  for (let s = 0; s <= stage; s++) {
    const shift = stage - s;
    const entry = entries.get(tileKey(s, column >> shift, row >> shift));
    if (!entry) break;
    if (entry.size > 0) best = entry;
    else {
      best = null;
      land = entry.own === TileState.Land;
    }
    if (s === stage) break;
    const child = ((column >> (shift - 1)) & 1) | (((row >> (shift - 1)) & 1) << 1);
    const state = entry.children[child]!;
    if (state === TileState.Water || state === TileState.Land) return { entry: null, land: state === TileState.Land };
    if (state === TileState.Coarser) break;
  }
  return { entry: best, land };
}

/** Was die App zum Zeichnen braucht, egal ob das Paket im Speicher liegt oder stückweise kommt. */
export interface LandMap {
  readonly info: MapInfo;
  readonly maxStage: number;
  lookup(stage: number, column: number, row: number): TileLookup;
  /** `undefined`: wird noch geladen. */
  tile(entry: MapEntry): LandTile | null | undefined;
}

/** Liest ein Kartenpaket, das ganz im Speicher liegt (App, Tests, Pipeline). */
export class MapPack implements LandMap {
  readonly info: MapInfo;
  readonly maxStage: number;
  readonly heights: MapEntry[];
  private readonly entries = new Map<number, MapEntry>();
  private readonly decoded = new Map<MapEntry, LandTile | null>();

  constructor(private readonly data: Uint8Array) {
    const index = readMapIndex((at, length) => data.subarray(at, at + length), data.byteLength);
    this.info = index.info;
    this.maxStage = index.maxStage;
    this.heights = index.heights;
    for (const entry of index.entries) this.entries.set(tileKey(entry.stage, entry.column, entry.row), entry);
  }

  get entryCount(): number {
    return this.entries.size;
  }

  allEntries(): MapEntry[] {
    return [...this.entries.values()];
  }

  /** Was für eine Kachel gilt, auch wenn das Paket sie nicht selbst hat. */
  lookup(stage: number, column: number, row: number): TileLookup {
    return lookupTile(this.entries, stage, column, row);
  }

  /** Rohdaten eines Eintrags, z. B. einer Höhenkachel für `decodeHeightTile`. */
  blob(entry: MapEntry): Uint8Array {
    return this.data.subarray(entry.offset, entry.offset + entry.size);
  }

  tile(entry: MapEntry): LandTile | null {
    let t = this.decoded.get(entry);
    if (t === undefined) {
      t = decodeLandTile(this.blob(entry));
      this.decoded.set(entry, t);
    }
    return t;
  }

  /** Liegt der Punkt (Weltanteile) auf Land, in der feinsten vorhandenen Stufe? */
  isLand(u: number, v: number, stage = this.maxStage): boolean {
    const n = 2 ** stage;
    const x = (u - Math.floor(u)) * n;
    const y = Math.max(0, Math.min(1 - 1e-12, v)) * n;
    const { entry, land } = this.lookup(stage, Math.floor(x), Math.floor(y));
    if (!entry) return land;
    const t = this.tile(entry);
    if (!t) return false;
    const scale = 2 ** (entry.stage - stage);
    return pointInTile(t, (x * scale - entry.column) * TILE_EXTENT, (y * scale - entry.row) * TILE_EXTENT);
  }
}

export function pointInTile(t: LandTile, px: number, py: number): boolean {
  const { points: p, triangles: tri } = t;
  for (let i = 0; i < tri.length; i += 3) {
    const a = tri[i]! * 2, b = tri[i + 1]! * 2, c = tri[i + 2]! * 2;
    const ax = p[a]!, ay = p[a + 1]!, bx = p[b]!, by = p[b + 1]!, cx = p[c]!, cy = p[c + 1]!;
    const d1 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
    const d2 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
    const d3 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
    if ((d1 >= 0 && d2 >= 0 && d3 >= 0) || (d1 <= 0 && d2 <= 0 && d3 <= 0)) return true;
  }
  return false;
}
