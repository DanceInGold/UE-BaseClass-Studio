/**
 * Höhen des Kartenpakets: macht aus Höhenkacheln (Terrarium-PNG, Web-Mercator, gleiches Raster wie unsere Kacheln)
 * kleine Raster je Kachel. Läuft nur in Node, das Spiel liest das Ergebnis über den Baustein `ws_heights`.
 *
 * Je Punkt drei Werte: mittlere Höhe des Landes, Rauheit (was zwischen den Punkten fehlt) und Steilheit der Küste.
 * Die feinen Formen erzeugt das Spiel daraus selbst. Beschreibung: docs/konzepte/weltsystem.md.
 */
import { deflateSync, inflateSync } from 'node:zlib';
import { HEIGHT_BORDER, HEIGHT_CELLS, HEIGHT_SAMPLES, MapLayer, tileKey, type TileLookup } from './format.js';

/** Wie `LAND_VERSION`, für die Höhenkacheln: hochzählen, sobald dieselben Rohdaten andere Höhen ergeben. */
export const HEIGHTS_VERSION = 1;

/** Bildpunkte einer Höhenkachel der Quelle. */
export const SOURCE_SIZE = 256;

export interface HeightTile {
  /** Höhe in Metern über dem Meer, nur Land gemittelt. Zeile für Zeile von Nordwest, HEIGHT_SAMPLES je Zeile. */
  height: Float32Array;
  /** Mittlere Abweichung in Metern von der glatten Fläche zwischen den Punkten. */
  relief: Float32Array;
  /** Falls hier Küste ist: 0 flacher Strand, 1 Steilküste. */
  cliff: Float32Array;
}

/** Holt eine Kachel der Quelle als Höhen in Metern, `null`, wenn es sie nicht gibt (Meer). */
export type HeightSource = (zoom: number, column: number, row: number) => Float32Array | null;

/** Kleiner PNG-Leser für 8 Bit RGB oder RGBA ohne Interlace, mehr liefert die Quelle nicht. */
export function decodeRgbPng(png: Uint8Array): { width: number; height: number; channels: number; data: Uint8Array } {
  const view = new DataView(png.buffer, png.byteOffset, png.byteLength);
  if (png.byteLength < 33 || view.getUint32(0) !== 0x89504e47) throw new Error('Keine PNG-Datei.');
  const width = view.getUint32(16);
  const height = view.getUint32(20);
  const type = png[25];
  if (png[24] !== 8 || (type !== 2 && type !== 6) || png[28] !== 0) throw new Error('PNG hat ein Format, das hier nicht vorkommt.');
  if (!width || !height || width > 4096 || height > 4096) throw new Error('PNG hat eine ungültige Größe.');
  const channels = type === 2 ? 3 : 4;
  const parts: Uint8Array[] = [];
  for (let at = 8; at + 8 <= png.byteLength; ) {
    const size = view.getUint32(at);
    if (view.getUint32(at + 4) === 0x49444154) parts.push(png.subarray(at + 8, at + 8 + size));
    at += size + 12;
  }
  const stride = width * channels;
  const raw = inflateSync(Buffer.concat(parts), { maxOutputLength: (stride + 1) * height });
  if (raw.length !== (stride + 1) * height) throw new Error('PNG ist unvollständig.');
  const data = new Uint8Array(stride * height);
  for (let y = 0; y < height; y++) {
    const filter = raw[y * (stride + 1)]!;
    const from = y * (stride + 1) + 1;
    const to = y * stride;
    for (let i = 0; i < stride; i++) {
      const left = i >= channels ? data[to + i - channels]! : 0;
      const up = y ? data[to + i - stride]! : 0;
      let add = 0;
      if (filter === 1) add = left;
      else if (filter === 2) add = up;
      else if (filter === 3) add = (left + up) >> 1;
      else if (filter === 4) {
        const corner = y && i >= channels ? data[to + i - stride - channels]! : 0;
        const p = left + up - corner;
        const a = Math.abs(p - left), b = Math.abs(p - up), c = Math.abs(p - corner);
        add = a <= b && a <= c ? left : b <= c ? up : corner;
      }
      data[to + i] = raw[from + i]! + add;
    }
  }
  return { width, height, channels, data };
}

/** Terrarium-Kachel: Höhe = Rot × 256 + Grün + Blau / 256 − 32768. */
export function decodeTerrarium(png: Uint8Array): Float32Array {
  const { width, height, channels, data } = decodeRgbPng(png);
  if (width !== SOURCE_SIZE || height !== SOURCE_SIZE) throw new Error('Höhenkachel hat nicht 256 × 256 Punkte.');
  const out = new Float32Array(width * height);
  for (let i = 0, p = 0; i < out.length; i++, p += channels) out[i] = data[p]! * 256 + data[p + 1]! + data[p + 2]! / 256 - 32768;
  return out;
}

/** Zoom der Quelle: ein Punkt der Kachel ist dann 2^extra Bildpunkte breit. */
export function heightSourceZoom(stage: number, extra: number): number {
  return stage + Math.log2(HEIGHT_CELLS / SOURCE_SIZE) + extra;
}

/** Ab so vielen Punkten ohne Meer ringsum gilt Land als Binnenland, ganz ab dem zweiten Wert. */
const INLAND: [number, number] = [6, 10];
/** Im Binnenland liegen echte Höhen nur noch in diesem Abstand, dazwischen ist es glatt. */
const INLAND_STEP = 8;
/** Reicht für Rand, Auffüllen, Steilheit und Binnenland über die Kachel hinaus, in Punkten. */
const MARGIN = HEIGHT_BORDER + INLAND_STEP + INLAND_STEP / 2;

/** Kacheln der Quelle, die `makeHeightTile` liest. */
export function heightSourceTiles(stage: number, column: number, row: number, extra: number): { zoom: number; column: number; row: number }[] {
  const zoom = heightSourceZoom(stage, extra);
  const n = 2 ** zoom;
  const step = 2 ** extra;
  const first = (v: number) => Math.floor((v * HEIGHT_CELLS - MARGIN) * step / SOURCE_SIZE);
  const last = (v: number) => Math.floor((((v + 1) * HEIGHT_CELLS + MARGIN) * step - 1) / SOURCE_SIZE);
  const out = [];
  for (let r = Math.max(0, first(row)); r <= Math.min(n - 1, last(row)); r++) {
    for (let c = first(column); c <= last(column); c++) out.push({ zoom, column: ((c % n) + n) % n, row: r });
  }
  return out;
}

/** Steilheit aus dem Anstieg auf einer Strecke: bis 8 m auf 150 m Strand, ab 60 m Steilküste. Auf längerer Strecke mehr. */
function cliffShare(rise: number, distance: number): number {
  const far = Math.sqrt(Math.max(distance, 150) / 150);
  return Math.max(0, Math.min(1, Math.log(Math.max(rise, 0.01) / (8 * far)) / Math.log(7.5)));
}

/** Zählt Punkte in Rechtecken (bis vor `right` und `bottom`) aus einer Summentabelle. */
function areaCounter(values: Float32Array, size: number, test: (v: number) => boolean) {
  const n = size + 1;
  const sums = new Int32Array(n * n);
  for (let y = 0; y < size; y++) {
    let line = 0;
    for (let x = 0; x < size; x++) {
      if (test(values[y * size + x]!)) line++;
      sums[(y + 1) * n + x + 1] = sums[y * n + x + 1]! + line;
    }
  }
  return (left: number, top: number, right: number, bottom: number) => sums[bottom * n + right]! - sums[top * n + right]! - sums[bottom * n + left]! + sums[top * n + left]!;
}

/**
 * Rechnet das Raster einer Kachel. Nachbarkacheln bekommen am gemeinsamen Rand genau dieselben Werte.
 * Mit `smoothInland` bleiben im Binnenland nur grobe Höhen, das halbiert die Datei und ist vom Meer aus nicht zu sehen.
 */
export function makeHeightTile(source: HeightSource, stage: number, column: number, row: number, extra: number, smoothInland = false): HeightTile | null {
  const step = 2 ** extra;
  const zoom = heightSourceZoom(stage, extra);
  const world = SOURCE_SIZE * 2 ** zoom;
  const west = (column * HEIGHT_CELLS - MARGIN) * step;
  const north = (row * HEIGHT_CELLS - MARGIN) * step;
  const size = (HEIGHT_CELLS + 2 * MARGIN) * step;
  // Meer ist überall 0, auch unterhalb der Karte
  const land = new Float32Array(size * size);
  let any = false;
  for (const t of heightSourceTiles(stage, column, row, extra)) {
    const data = source(t.zoom, t.column, t.row);
    if (!data) continue;
    // Über die Naht hinweg liegt dieselbe Kachel eine Weltbreite weiter
    let left = t.column * SOURCE_SIZE - west;
    if (left >= size) left -= world;
    else if (left <= -SOURCE_SIZE) left += world;
    const top = t.row * SOURCE_SIZE - north;
    for (let y = Math.max(0, -top); y < SOURCE_SIZE && top + y < size; y++) {
      for (let x = Math.max(0, -left); x < SOURCE_SIZE && left + x < size; x++) {
        const h = data[y * SOURCE_SIZE + x]!;
        if (h > 0) {
          land[(top + y) * size + left + x] = h;
          any = true;
        }
      }
    }
  }
  if (!any) return null;

  // Wo steigt das Land wie steil? Grob gemessen zählt nur Land mit Meer daneben, sonst wären Berge dahinter Klippen.
  // Fein gemessen zählt alles, denn dort liegt die Küste der Höhendaten oft neben der Küste der Karte
  const coastOnly = extra >= 3;
  const latitude = Math.atan(Math.sinh(Math.PI * (1 - (2 * (row + 0.5)) / 2 ** stage)));
  const pixel = (40075016.686 / world) * Math.cos(latitude);
  const steepness = new Float32Array(size * size).fill(-1);
  for (let y = 1; y < size - 1; y++) {
    for (let x = 1; x < size - 1; x++) {
      const i = y * size + x;
      if (!land[i] || (coastOnly && land[i - 1]! && land[i + 1]! && land[i - size]! && land[i + size]!)) continue;
      let high = 0, low = Infinity;
      for (let dy = -1; dy <= 1; dy++) {
        for (let dx = -1; dx <= 1; dx++) {
          const h = land[i + dy * size + dx]!;
          if (h > high) high = h;
          if (h < low) low = h;
        }
      }
      steepness[i] = cliffShare(high - low, pixel * 2);
    }
  }

  // Wie viele Landpunkte und Punkte mit Steilheit liegen in einem Rechteck? Spart die Rechnung überall, wo nichts ist
  const countLand = areaCounter(land, size, (h) => h > 0);
  const countSteep = areaCounter(steepness, size, (s) => s >= 0);
  const count = HEIGHT_SAMPLES * HEIGHT_SAMPLES;
  const out: HeightTile = { height: new Float32Array(count), relief: new Float32Array(count), cliff: new Float32Array(count) };
  const half = Math.max(1, step / 2);
  const reliefHalf = Math.max(2, step / 2);
  const mean = (x: number, y: number, r: number): number => {
    if (!countLand(x - r, y - r, x + r, y + r)) return 0;
    let sum = 0, n = 0;
    for (let v = y - r; v < y + r; v++) {
      for (let u = x - r; u < x + r; u++) {
        const h = land[v * size + u]!;
        if (h) {
          sum += h;
          n++;
        }
      }
    }
    return n ? sum / n : 0;
  };
  // Binnenland: Mittel um jeden achten Punkt des weltweiten Rasters, dazwischen linear
  const nodes = new Map<number, number>();
  const node = (i: number, j: number) => {
    let h = nodes.get(j * 1000 + i);
    if (h === undefined) {
      h = mean((i * INLAND_STEP + MARGIN) * step, (j * INLAND_STEP + MARGIN) * step, (INLAND_STEP / 2) * step);
      nodes.set(j * 1000 + i, h);
    }
    return h;
  };
  const inlandHeight = (i: number, j: number) => {
    const ci = Math.floor(i / INLAND_STEP), cj = Math.floor(j / INLAND_STEP);
    const pi = i / INLAND_STEP - ci, pj = j / INLAND_STEP - cj;
    return (node(ci, cj) * (1 - pi) + node(ci + 1, cj) * pi) * (1 - pj) + (node(ci, cj + 1) * (1 - pi) + node(ci + 1, cj + 1) * pi) * pj;
  };
  const inlandShare = (x: number, y: number) => {
    let r = INLAND[0];
    while (r <= INLAND[1] && countLand(x - r * step, y - r * step, x + r * step, y + r * step) === (2 * r * step) ** 2) r++;
    return (r - INLAND[0]) / (INLAND[1] - INLAND[0] + 1);
  };
  for (let j = 0; j < HEIGHT_SAMPLES; j++) {
    for (let i = 0; i < HEIGHT_SAMPLES; i++) {
      const at = j * HEIGHT_SAMPLES + i;
      const x = (i - HEIGHT_BORDER + MARGIN) * step;
      const y = (j - HEIGHT_BORDER + MARGIN) * step;
      // Über dem Meer gilt die Höhe des Landes daneben, sonst zieht die Interpolation jede Küste herunter
      out.height[at] = mean(x, y, half) || mean(x, y, Math.ceil(step * 1.5));
      if (!out.height[at]) continue;
      if (smoothInland) {
        const share = inlandShare(x, y);
        if (share > 0) out.height[at] = out.height[at]! * (1 - share) + inlandHeight(i - HEIGHT_BORDER, j - HEIGHT_BORDER) * share;
      }
      // Abweichung von der Ebene durch die Punkte, nur Land
      let n = 0, sh = 0, sx = 0, sy = 0;
      for (let v = -reliefHalf; v < reliefHalf; v++) {
        for (let u = -reliefHalf; u < reliefHalf; u++) {
          const h = land[(y + v) * size + x + u]!;
          if (!h) continue;
          n++; sh += h; sx += u; sy += v;
        }
      }
      if (n >= 6) {
        const mh = sh / n, mx = sx / n, my = sy / n;
        let xx = 0, yy = 0, xy = 0, xh = 0, yh = 0, hh = 0;
        for (let v = -reliefHalf; v < reliefHalf; v++) {
          for (let u = -reliefHalf; u < reliefHalf; u++) {
            const h = land[(y + v) * size + x + u]!;
            if (!h) continue;
            const a = u - mx, b = v - my, c = h - mh;
            xx += a * a; yy += b * b; xy += a * b; xh += a * c; yh += b * c; hh += c * c;
          }
        }
        const det = xx * yy - xy * xy;
        const p = det > 1e-6 ? (xh * yy - yh * xy) / det : 0;
        const q = det > 1e-6 ? (yh * xx - xh * xy) / det : 0;
        out.relief[at] = Math.sqrt(Math.max(0, hh - p * xh - q * yh) / n);
      }
      // Eine Klippe ist nur ein, zwei Bildpunkte breit. Darum zählen die steilen Punkte der Umgebung viel mehr als die flachen
      const reach = coastOnly ? step * 2 : Math.max(2, step);
      if (!countSteep(x - reach, y - reach, x + reach + 1, y + reach + 1)) continue;
      let weight = 0, steep = 0;
      for (let v = -reach; v <= reach; v++) {
        for (let u = -reach; u <= reach; u++) {
          const s = steepness[(y + v) * size + x + u]!;
          if (s < 0) continue;
          const w = 1 / (1 + (u * u + v * v) / (half * half));
          weight += w;
          steep += w * s ** 4;
        }
      }
      out.cliff[at] = weight ? (steep / weight) ** 0.25 : 0;
    }
  }
  return out;
}

const PLANES = 4;

/** Stufen je Wurzel aus einem Meter (Höhe, Rauheit) und Stufen von 0 bis 1 (Steilheit). Weniger = kleinere Datei. */
export interface HeightPrecision {
  height: number;
  relief: number;
  cliff: number;
}
export const FINE_HEIGHTS: HeightPrecision = { height: 16, relief: 4, cliff: 7 };
/** Für die Grundkarte: Fehler bei 100 m Höhe höchstens 2,5 m, bei 5 km zwischen den Punkten fällt das nicht auf. */
export const COARSE_HEIGHTS: HeightPrecision = { height: 4, relief: 2, cliff: 3 };

const HEADER = 16;

/** Packt ein Raster: Höhe als Wurzel (nahe am Meer genau), Unterschied zum Nachbarn, dann zlib. */
export function encodeHeightTile(t: HeightTile, precision = FINE_HEIGHTS): Uint8Array {
  const n = HEIGHT_SAMPLES;
  const planes = Buffer.alloc(n * n * PLANES);
  const put = (plane: number, values: ArrayLike<number>, wide: boolean) => {
    const bits = wide ? 0xffff : 0xff;
    for (let y = 0; y < n; y++) {
      for (let x = 0; x < n; x++) {
        const at = y * n + x;
        const left = x ? values[at - 1]! : 0;
        const up = y ? values[at - n]! : 0;
        const corner = x && y ? values[at - n - 1]! : 0;
        const delta = (values[at]! - (left + up - corner)) & bits;
        if (wide) planes[(plane + 1) * n * n + at] = delta >> 8;
        planes[plane * n * n + at] = delta & 0xff;
      }
    }
  };
  const quantize = (values: Float32Array, factor: number, max: number, root: boolean) =>
    Array.from(values, (v) => Math.max(0, Math.min(max, Math.round((root ? Math.sqrt(Math.max(0, v)) : v) * factor))));
  put(0, quantize(t.height, precision.height, 0xffff, true), true);
  put(2, quantize(t.relief, precision.relief, 255, true), false);
  put(3, quantize(t.cliff, precision.cliff, 255, false), false);
  const packed = deflateSync(planes, { level: 9 });
  const out = new Uint8Array(HEADER + packed.length);
  const view = new DataView(out.buffer);
  view.setUint32(0, MapLayer.Heights, true);
  view.setUint32(4, out.length - 8, true);
  view.setUint8(8, n);
  view.setUint8(9, precision.height);
  view.setUint8(10, precision.relief);
  view.setUint8(11, precision.cliff);
  out.set(packed, HEADER);
  return out;
}

/** Entpackte Ebenen einer Höhenkachel, so wie das Spiel sie nach dem Entpacken sieht. */
export function unpackHeightTile(blob: Uint8Array): { precision: HeightPrecision; planes: Uint8Array } | null {
  const view = new DataView(blob.buffer, blob.byteOffset, blob.byteLength);
  if (blob.byteLength < HEADER || view.getUint32(0, true) !== MapLayer.Heights || view.getUint32(4, true) + 8 > blob.byteLength) return null;
  const precision = { height: view.getUint8(9), relief: view.getUint8(10), cliff: view.getUint8(11) };
  if (view.getUint8(8) !== HEIGHT_SAMPLES || !precision.height || !precision.relief || !precision.cliff) return null;
  const size = HEIGHT_SAMPLES * HEIGHT_SAMPLES * PLANES;
  const planes = inflateSync(blob.subarray(HEADER, 8 + view.getUint32(4, true)), { maxOutputLength: size });
  return planes.length === size ? { precision, planes } : null;
}

export function decodeHeightTile(blob: Uint8Array): HeightTile | null {
  const raw = unpackHeightTile(blob);
  if (!raw) return null;
  const n = HEIGHT_SAMPLES;
  const take = (plane: number, wide: boolean) => {
    const out = new Int32Array(n * n);
    for (let y = 0; y < n; y++) {
      for (let x = 0; x < n; x++) {
        const at = y * n + x;
        const delta = raw.planes[plane * n * n + at]! | (wide ? raw.planes[(plane + 1) * n * n + at]! << 8 : 0);
        const guess = (x ? out[at - 1]! : 0) + (y ? out[at - n]! : 0) - (x && y ? out[at - n - 1]! : 0);
        out[at] = (guess + delta) & (wide ? 0xffff : 0xff);
      }
    }
    return out;
  };
  return {
    height: Float32Array.from(take(0, true), (v) => (v / raw.precision.height) ** 2),
    relief: Float32Array.from(take(2, false), (v) => (v / raw.precision.relief) ** 2),
    cliff: Float32Array.from(take(3, false), (v) => v / raw.precision.cliff),
  };
}

/** Kacheln, für die sich Höhen lohnen: Land in der Kachel oder direkt daneben, damit auch der Strand vor der Küste stimmt. */
export function heightTilesFor(
  lookup: (stage: number, column: number, row: number) => TileLookup,
  stage: number,
  box: { west: number; east: number; north: number; south: number },
  coastOnly?: number,
): { column: number; row: number }[] {
  const n = 2 ** stage;
  const known = new Map<number, 0 | 1 | 2>();
  /** 0 Wasser, 1 Land, 2 beides oder unbekannt */
  const state = (s: number, c: number, r: number): 0 | 1 | 2 => {
    const m = 2 ** s;
    if (r < 0 || r >= m) return 0;
    const column = ((c % m) + m) % m;
    const key = tileKey(s, column, r);
    let v = known.get(key);
    if (v === undefined) {
      const found = lookup(s, column, r);
      v = found.entry ? 2 : found.land ? 1 : 0;
      known.set(key, v);
    }
    return v;
  };
  const around = (s: number, c: number, r: number, test: (v: 0 | 1 | 2) => boolean) => {
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) if (test(state(s, c + dx, r + dy))) return true;
    return false;
  };
  const out = [];
  const lastRow = Math.min(n - 1, Math.ceil(box.south * n) - 1);
  const lastColumn = Math.min(n - 1, Math.ceil(box.east * n) - 1);
  for (let row = Math.max(0, Math.floor(box.north * n)); row <= lastRow; row++) {
    for (let column = Math.max(0, Math.floor(box.west * n)); column <= lastColumn; column++) {
      if (!around(stage, column, row, (v) => v > 0)) continue;
      if (coastOnly !== undefined) {
        // Tief im Land reicht die gröbere Stufe, vom Meer aus sieht das niemand
        const shift = Math.max(0, stage - coastOnly);
        if (!around(stage - shift, column >> shift, row >> shift, (v) => v !== 1)) continue;
      }
      out.push({ column, row });
    }
  }
  return out;
}
