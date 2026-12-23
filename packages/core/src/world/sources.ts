/** Rohdaten der Seekarte lesen: GeoJSON und Shapefile. Nur für Node, siehe scripts/world-map.mjs. */
import { closeSync, openSync, readFileSync, readSync, fstatSync } from 'node:fs';
import { geoToUnit } from './geo.js';
import { prepareRing, type Polygon } from './tiler.js';

/** Westen, Süden, Osten, Norden in Grad. */
export type GeoBounds = [number, number, number, number];

const outside = (b: GeoBounds, areas: GeoBounds[] | null) => areas !== null && !areas.some((a) => b[0] <= a[2] && b[2] >= a[0] && b[1] <= a[3] && b[3] >= a[1]);

/** Liest Landflächen. `areas` beschränkt auf Flächen, die eines der Gebiete berühren (N-5). */
export function readLand(path: string, areas: GeoBounds[] | null = null): Polygon[] {
  return /\.shp$/i.test(path) ? readShapefile(path, areas) : readGeoJsonLand(path, areas);
}

export function readGeoJsonLand(path: string, areas: GeoBounds[] | null = null): Polygon[] {
  const data = JSON.parse(readFileSync(path, 'utf8')) as { features: { properties?: { featurecla?: string } | null; geometry: { type: string; coordinates: number[][][] | number[][][][] } | null }[] };
  const out: Polygon[] = [];
  for (const f of data.features) {
    if (!f.geometry) continue;
    // Natural Earth führt bei 0°/0° eine erfundene Insel, 1 km groß. Im Spiel läge sie genau am Weltursprung
    if (/^null island$/i.test(f.properties?.featurecla ?? '')) continue;
    const polygons = f.geometry.type === 'Polygon' ? [f.geometry.coordinates as number[][][]] : f.geometry.type === 'MultiPolygon' ? (f.geometry.coordinates as number[][][][]) : [];
    for (const p of polygons) {
      const flat = p.map((ring) => Float64Array.from(ring.flatMap((c) => [c[0]!, c[1]!])));
      if (flat[0] && outside(ringBounds(flat[0]), areas)) continue;
      push(out, flat);
    }
  }
  return out;
}

function ringBounds(r: Float64Array): GeoBounds {
  const b: GeoBounds = [Infinity, Infinity, -Infinity, -Infinity];
  for (let i = 0; i < r.length; i += 2) {
    b[0] = Math.min(b[0], r[i]!);
    b[1] = Math.min(b[1], r[i + 1]!);
    b[2] = Math.max(b[2], r[i]!);
    b[3] = Math.max(b[3], r[i + 1]!);
  }
  return b;
}

function push(out: Polygon[], rings: Float64Array[]): void {
  const polygon: Polygon = [];
  for (let i = 0; i < rings.length; i++) {
    const ring = prepareRing(rings[i]!);
    if (ring) polygon.push(ring);
    else if (i === 0) return;
  }
  if (polygon.length) out.push(polygon);
}

const signedArea = (r: Float64Array) => {
  let sum = 0;
  for (let i = 0, p = r.length - 2; i < r.length; p = i, i += 2) sum += (r[p]! - r[i]!) * (r[p + 1]! + r[i + 1]!);
  return sum / 2;
};

function contains(ring: Float64Array, x: number, y: number): boolean {
  let inside = false;
  for (let i = 0, j = ring.length - 2; i < ring.length; j = i, i += 2) {
    const ay = ring[i + 1]!, by = ring[j + 1]!;
    if (ay > y !== by > y && x < ((ring[j]! - ring[i]!) * (y - ay)) / (by - ay) + ring[i]!) inside = !inside;
  }
  return inside;
}

/** Zahlen je Satz in `indexShapefile`: Platz in der Datei, Länge, Westen, Süden, Osten, Norden. */
export const RECORD_FIELDS = 6;

/** Verzeichnis eines Shapefiles: wo welche Fläche steht. Liegt in geteiltem Speicher, damit jeder Thread nur seine Flächen liest. */
export function indexShapefile(path: string, areas: GeoBounds[] | null = null, onProgress?: (at: number, size: number) => void): Float64Array {
  const fd = openSync(path, 'r');
  try {
    const size = fstatSync(fd).size;
    const read = reader(fd, path);
    const head = read(0, 100);
    if (head.readInt32BE(0) !== 9994) throw new Error(`${path}: kein Shapefile.`);
    const type = head.readInt32LE(32);
    if (![5, 15, 25].includes(type)) throw new Error(`${path}: enthält keine Flächen (Typ ${type}).`);
    const world: GeoBounds = [head.readDoubleLE(36), head.readDoubleLE(44), head.readDoubleLE(52), head.readDoubleLE(60)];
    if (Math.max(...world.map(Math.abs)) > 360) throw new Error(`${path}: Koordinaten sind nicht in Grad. Bitte die Fassung WGS84 (4326) nehmen.`);
    const found: number[] = [];
    for (let at = 100; at + 8 <= size;) {
      onProgress?.(at, size);
      const recordHead = read(at, Math.min(52, size - at));
      const length = recordHead.readInt32BE(4) * 2;
      if (length >= 44 && recordHead.readInt32LE(8) === type) {
        const b: GeoBounds = [recordHead.readDoubleLE(12), recordHead.readDoubleLE(20), recordHead.readDoubleLE(28), recordHead.readDoubleLE(36)];
        if (at + 8 + length > size) throw new Error(`${path}: Datei ist unvollständig.`);
        if (!outside(b, areas)) found.push(at + 8, length, ...b);
      }
      at += 8 + length;
    }
    const out = new Float64Array(new SharedArrayBuffer(found.length * 8));
    out.set(found);
    return out;
  } finally {
    closeSync(fd);
  }
}

const reader = (fd: number, path: string) => (at: number, length: number) => {
  const b = Buffer.allocUnsafe(length);
  if (readSync(fd, b, 0, length, at) !== length) throw new Error(`${path}: Datei ist unvollständig.`);
  return b;
};

/** Ruft `visit` für jeden Satz des Verzeichnisses auf, der eines der Gebiete berührt. */
function eachRecord(path: string, index: Float64Array, areas: GeoBounds[] | null, visit: (bounds: GeoBounds, length: number, load: () => Buffer) => void): void {
  const fd = openSync(path, 'r');
  try {
    const read = reader(fd, path);
    for (let i = 0; i < index.length; i += RECORD_FIELDS) {
      const b: GeoBounds = [index[i + 2]!, index[i + 3]!, index[i + 4]!, index[i + 5]!];
      if (!outside(b, areas)) visit(b, index[i + 1]!, () => read(index[i]!, index[i + 1]!));
    }
  } finally {
    closeSync(fd);
  }
}

/** Liest die Flächen aus einem Verzeichnis von `indexShapefile`. */
export function readIndexed(path: string, index: Float64Array, areas: GeoBounds[] | null = null): Polygon[] {
  const out: Polygon[] = [];
  eachRecord(path, index, areas, (_bounds, _length, load) => {
    const r = load();
    const parts = r.readInt32LE(36);
    const points = r.readInt32LE(40);
    const outers: Float64Array[][] = [];
    const holes: Float64Array[] = [];
    for (let p = 0; p < parts; p++) {
      const from = r.readInt32LE(44 + p * 4);
      const to = p + 1 < parts ? r.readInt32LE(44 + (p + 1) * 4) : points;
      const ring = new Float64Array((to - from) * 2);
      const base = 44 + parts * 4 + from * 16;
      for (let i = 0; i < ring.length; i++) ring[i] = r.readDoubleLE(base + i * 8);
      // Im Shapefile laufen äußere Ringe im Uhrzeigersinn, Löcher dagegen
      if (signedArea(ring) < 0 || !outers.length) outers.push([ring]);
      else holes.push(ring);
    }
    for (const hole of holes) {
      const owner = outers.length === 1 ? outers[0] : outers.find((o) => contains(o[0]!, hole[0]!, hole[1]!));
      owner?.push(hole);
    }
    for (const rings of outers) push(out, rings);
  });
  return out;
}

/** Schätzt die Arbeit je Kachel einer Stufe (Zeile × 2^Stufe + Spalte) aus der Zahl der Küstenpunkte, um sie gerecht zu verteilen. */
export function weighTiles(path: string, index: Float64Array, stage: number): Float64Array {
  const n = 2 ** stage;
  const weights = new Float64Array(n * n);
  const tile = (longitude: number, latitude: number) => {
    const [u, v] = geoToUnit(longitude, latitude);
    return Math.max(0, Math.min(n - 1, Math.floor(v * n))) * n + Math.max(0, Math.min(n - 1, Math.floor(u * n)));
  };
  eachRecord(path, index, null, (b, length, load) => {
    const first = tile(b[0], b[3]);
    if (first === tile(b[2], b[1])) {
      weights[first]! += length / 16;
      return;
    }
    // Eine große Fläche zählt dort, wo ihre Küste wirklich verläuft. Jeder achte Punkt genügt
    const r = load();
    const from = 44 + r.readInt32LE(36) * 4;
    const end = from + r.readInt32LE(40) * 16;
    for (let at = from; at < end; at += 128) weights[tile(r.readDoubleLE(at), r.readDoubleLE(at + 8))]! += 8;
  });
  return weights;
}

/** Liest die Flächen eines Shapefiles satzweise, damit auch die 1,3 GB von OpenStreetMap gehen. */
export function readShapefile(path: string, areas: GeoBounds[] | null = null): Polygon[] {
  return readIndexed(path, indexShapefile(path, areas));
}
