/**
 * Macht aus Landflächen (Länge und Breite in Grad) die Kachelpyramide der Seekarte. Läuft nur in der Pipeline,
 * nie im Spiel (D-5). Gleiche Eingabe, gleiche Ausgabe.
 *
 * Grobe Stufen kommen aus einer Quelle (Natural Earth), feine aus einer anderen (OpenStreetMap), siehe D-3.
 * Je Stufe wird vereinfacht: Punkte, die weniger als etwa ein Bildpunkt ausmachen, fallen weg.
 */
import earcut from 'earcut';
import { encodeLandTile, TILE_EXTENT, TileState, type LandTile, type MapEntry } from './format.js';
import { geoToUnit } from './geo.js';

/** Ein Ring als flache Liste u, v, Gewicht. Das Gewicht sagt, bis zu welcher Toleranz ein Punkt bleibt. */
type Ring = Float64Array;
/** Fläche: erst der äußere Ring, dann Löcher. */
export type Polygon = Ring[];

/** Gebiet mit eigener höchster Stufe, in Weltanteilen. */
export interface DetailArea {
  west: number;
  east: number;
  north: number;
  south: number;
  stage: number;
}

export interface BuildOptions {
  coarse: Polygon[];
  /** Quelle ab `coarseStage + 1`. Leer: alles aus `coarse`. */
  fine: Polygon[];
  /** Letzte Stufe aus der groben Quelle. */
  coarseStage: number;
  /** Bis zu dieser Stufe weltweit. */
  worldStage: number;
  detail: DetailArea[];
  /** Wie viel beim Vereinfachen verloren gehen darf, als Anteil der Kachelkante. Größer = kleinere Datei. */
  tolerance?: number;
  /** Nimmt den Inhalt einer Kachel und nennt seinen Platz in der Datei. */
  write: (blob: Uint8Array) => number;
  onTile?: (stage: number, points: number) => void;
  /** Fortschritt von 0 bis 1, nach Fläche der schon besuchten Kacheln. Wird sehr oft gerufen. */
  onProgress?: (part: number) => void;
}

/** Toleranz je Kachel: ein Tausendstel der Kante, bei 330 Bildpunkten je Kachel ein Drittel Bildpunkt. */
export const DEFAULT_TOLERANCE = 1 / 1000;
/** Punkte am Kachelrand und Ankerpunkte bleiben immer. */
const KEEP = Infinity;

/** Bereitet einen Ring auf: Projektion, doppelte Punkte weg, Gewicht je Punkt (Douglas-Peucker). */
export function prepareRing(lonLat: ArrayLike<number>): Ring | null {
  const n = lonLat.length / 2;
  const out = new Float64Array(n * 3);
  let count = 0;
  for (let i = 0; i < n; i++) {
    const [u, v] = geoToUnit(lonLat[i * 2]!, lonLat[i * 2 + 1]!);
    if (count && out[count * 3 - 3] === u && out[count * 3 - 2] === v) continue;
    out[count * 3] = u;
    out[count * 3 + 1] = v;
    count++;
  }
  // Der letzte Punkt wiederholt in GeoJSON und Shapefiles den ersten
  while (count > 1 && out[0] === out[count * 3 - 3] && out[1] === out[count * 3 - 2]) count--;
  if (count < 3) return null;
  const ring = out.slice(0, count * 3);
  weighRing(ring);
  return ring;
}

function weighRing(r: Ring): void {
  const n = r.length / 3;
  // Zwei Anker teilen den geschlossenen Ring: der erste Punkt und der am weitesten entfernte
  let far = 0;
  let best = -1;
  for (let i = 1; i < n; i++) {
    const d = (r[i * 3]! - r[0]!) ** 2 + (r[i * 3 + 1]! - r[1]!) ** 2;
    if (d > best) {
      best = d;
      far = i;
    }
  }
  // Der Ring hat höchstens diese Ausdehnung, darüber bleibt nichts von ihm übrig
  r[2] = best;
  r[far * 3 + 2] = best;
  const stack = [0, far, best, far, n, best];
  while (stack.length) {
    const limit = stack.pop()!;
    const last = stack.pop()!;
    const first = stack.pop()!;
    if (last - first < 2) continue;
    const e = (last % n) * 3;
    const ax = r[first * 3]!, ay = r[first * 3 + 1]!;
    const dx = r[e]! - ax, dy = r[e + 1]! - ay;
    const len = dx * dx + dy * dy;
    let index = first + 1;
    let max = -1;
    for (let i = first + 1; i < last; i++) {
      const px = r[i * 3]! - ax, py = r[i * 3 + 1]! - ay;
      const t = len > 0 ? Math.max(0, Math.min(1, (px * dx + py * dy) / len)) : 0;
      const d = (px - t * dx) ** 2 + (py - t * dy) ** 2;
      if (d > max) {
        max = d;
        index = i;
      }
    }
    // Nie größer als beim übergeordneten Punkt, sonst wären die Stufen nicht ineinander geschachtelt
    const weight = Math.min(max, limit);
    r[index * 3 + 2] = weight;
    stack.push(first, index, weight, index, last, weight);
  }
}

/** Schneidet einen Ring an einer senkrechten (axis 0) oder waagrechten (axis 1) Linie ab. */
function clipHalf(r: Ring, axis: 0 | 1, at: number, keepGreater: boolean, buf: { data: Float64Array }): Ring | null {
  const n = r.length;
  if (buf.data.length < n * 2 + 6) buf.data = new Float64Array(n * 2 + 6);
  const out = buf.data;
  let o = 0;
  let p = n - 3;
  let inP = keepGreater ? r[p + axis]! >= at : r[p + axis]! <= at;
  for (let i = 0; i < n; i += 3) {
    const inI = keepGreater ? r[i + axis]! >= at : r[i + axis]! <= at;
    if (inI !== inP) {
      // Immer in derselben Richtung rechnen, damit beide Nachbarkacheln denselben Schnittpunkt bekommen
      const swap = r[p + axis]! > r[i + axis]!;
      const a = swap ? i : p;
      const b = swap ? p : i;
      const t = (at - r[a + axis]!) / (r[b + axis]! - r[a + axis]!);
      const other = 1 - axis;
      out[o + axis] = at;
      out[o + other] = r[a + other]! + (r[b + other]! - r[a + other]!) * t;
      out[o + 2] = KEEP;
      o += 3;
    }
    if (inI) {
      out[o] = r[i]!;
      out[o + 1] = r[i + 1]!;
      out[o + 2] = r[i + 2]!;
      o += 3;
    }
    p = i;
    inP = inI;
  }
  return o >= 9 ? out.slice(0, o) : null;
}

interface Box {
  west: number;
  east: number;
  north: number;
  south: number;
}

function bounds(r: Ring): Box {
  const b = { west: Infinity, east: -Infinity, north: Infinity, south: -Infinity };
  for (let i = 0; i < r.length; i += 3) {
    b.west = Math.min(b.west, r[i]!);
    b.east = Math.max(b.east, r[i]!);
    b.north = Math.min(b.north, r[i + 1]!);
    b.south = Math.max(b.south, r[i + 1]!);
  }
  return b;
}

const clipBuffer = { data: new Float64Array(1024) };

/** Beschneidet Flächen auf ein Rechteck in Weltanteilen. */
export function clipPolygons(polygons: Polygon[], box: Box): Polygon[] {
  const out: Polygon[] = [];
  for (const polygon of polygons) {
    const rings: Ring[] = [];
    for (let i = 0; i < polygon.length; i++) {
      let ring: Ring | null = polygon[i]!;
      const b = bounds(ring);
      if (b.east <= box.west || b.west >= box.east || b.south <= box.north || b.north >= box.south) ring = null;
      if (ring && b.west < box.west) ring = clipHalf(ring, 0, box.west, true, clipBuffer);
      if (ring && b.east > box.east) ring = clipHalf(ring, 0, box.east, false, clipBuffer);
      if (ring && b.north < box.north) ring = clipHalf(ring, 1, box.north, true, clipBuffer);
      if (ring && b.south > box.south) ring = clipHalf(ring, 1, box.south, false, clipBuffer);
      if (ring) rings.push(ring);
      else if (i === 0) break;
    }
    if (rings.length) out.push(rings);
  }
  return out;
}

/** Ist das Rechteck ganz von Land bedeckt? Dann besteht der äußere Ring nur aus Randpunkten und es gibt keine Löcher. */
function coversBox(polygons: Polygon[], box: Box): boolean {
  const area = (box.east - box.west) * (box.south - box.north);
  return polygons.some((p) => p.length === 1 && Math.abs(Math.abs(signedArea(p[0]!)) - area) < area * 1e-9);
}

function signedArea(r: Ring): number {
  let sum = 0;
  for (let i = 0, p = r.length - 3; i < r.length; p = i, i += 3) sum += (r[p]! - r[i]!) * (r[p + 1]! + r[i + 1]!);
  return sum / 2;
}

/** Inhalt einer Kachel: vereinfacht, auf 16 Bit gerundet, in Dreiecke zerlegt. `null`, wenn nichts übrig bleibt. */
export function makeTile(polygons: Polygon[], box: Box, relativeTolerance = DEFAULT_TOLERANCE): LandTile | null {
  const size = box.east - box.west;
  const tolerance = (size * relativeTolerance) ** 2;
  const points: number[] = [];
  const triangles: number[] = [];
  const coast: number[] = [];
  const quantize = (value: number, from: number) => Math.max(0, Math.min(TILE_EXTENT, Math.round(((value - from) / size) * TILE_EXTENT)));
  for (const polygon of polygons) {
    const flat: number[] = [];
    const holes: number[] = [];
    const rings: [number, number][] = [];
    for (let k = 0; k < polygon.length; k++) {
      const source = polygon[k]!;
      const ring: number[] = [];
      for (let i = 0; i < source.length; i += 3) {
        if (source[i + 2]! < tolerance) continue;
        const x = quantize(source[i]!, box.west);
        const y = quantize(source[i + 1]!, box.north);
        const l = ring.length;
        if (l && ring[l - 2] === x && ring[l - 1] === y) continue;
        ring.push(x, y);
      }
      while (ring.length > 2 && ring[0] === ring[ring.length - 2] && ring[1] === ring[ring.length - 1]) ring.length -= 2;
      let area = 0;
      for (let i = 0, p = ring.length - 2; i < ring.length; p = i, i += 2) area += (ring[p]! - ring[i]!) * (ring[p + 1]! + ring[i + 1]!);
      if (ring.length < 6 || area === 0) {
        if (k === 0) break;
        continue;
      }
      // Außen gegen den Uhrzeigersinn auf der Karte (y zeigt nach Süden), Löcher andersherum: Land liegt immer links
      const counterClockwise = area < 0;
      if (counterClockwise !== (k === 0)) {
        for (let i = 0, j = ring.length - 2; i < j; i += 2, j -= 2) {
          const x = ring[i]!, y = ring[i + 1]!;
          ring[i] = ring[j]!;
          ring[i + 1] = ring[j + 1]!;
          ring[j] = x;
          ring[j + 1] = y;
        }
      }
      if (k > 0) holes.push(flat.length / 2);
      rings.push([flat.length / 2, ring.length / 2]);
      for (const c of ring) flat.push(c);
    }
    if (!rings.length) continue;
    const base = points.length / 2;
    const found = earcut(flat, holes);
    if (!found.length) continue;
    if (base + flat.length / 2 > 65536) throw new Error('Kachel hat mehr als 65.536 Punkte.');
    for (const c of flat) points.push(c);
    for (let i = 0; i < found.length; i += 3) {
      const a = found[i]!, b = found[i + 1]!, c = found[i + 2]!;
      const cross = (flat[b * 2]! - flat[a * 2]!) * (flat[c * 2 + 1]! - flat[a * 2 + 1]!) - (flat[b * 2 + 1]! - flat[a * 2 + 1]!) * (flat[c * 2]! - flat[a * 2]!);
      if (cross === 0) continue;
      // y zeigt nach Süden: gegen den Uhrzeigersinn auf der Karte heißt hier cross < 0
      if (cross < 0) triangles.push(base + a, base + b, base + c);
      else triangles.push(base + a, base + c, base + b);
    }
    for (const [start, count] of rings) {
      for (let i = 0; i < count; i++) {
        const a = start + i;
        const b = start + ((i + 1) % count);
        const ax = flat[a * 2]!, ay = flat[a * 2 + 1]!, bx = flat[b * 2]!, by = flat[b * 2 + 1]!;
        const border = (ax === bx && (ax === 0 || ax === TILE_EXTENT)) || (ay === by && (ay === 0 || ay === TILE_EXTENT));
        if (!border) coast.push(base + a, base + b);
      }
    }
  }
  if (!triangles.length) return null;
  return { points: Uint16Array.from(points), triangles: Uint16Array.from(triangles), coast: Uint16Array.from(coast) };
}

/** Baut die Pyramide von oben nach unten. Ganz gleiche Zweige brechen sofort ab. */
export function buildPyramid(options: BuildOptions): MapEntry[] {
  const entries: MapEntry[] = [];
  const hasFine = options.fine.length > 0;

  const limitFor = (box: Box): number => {
    let limit = options.worldStage;
    for (const d of options.detail) {
      if (d.west < box.east && d.east > box.west && d.north < box.south && d.south > box.north) limit = Math.max(limit, d.stage);
    }
    return limit;
  };

  const visit = (stage: number, column: number, row: number, coarse: Polygon[], fine: Polygon[], from: number): number => {
    options.onProgress?.(from);
    const n = 2 ** stage;
    const box: Box = { west: column / n, east: (column + 1) / n, north: row / n, south: (row + 1) / n };
    const limit = limitFor(box);
    const useFine = hasFine && stage > options.coarseStage;
    const own = useFine ? fine : coarse;
    // Unter dieser Kachel kann die feine Quelle noch etwas anderes zeigen als die grobe
    const pending = hasFine && !useFine && limit > options.coarseStage ? fine : [];
    const ownLand = own.length > 0 && coversBox(own, box);
    if (!own.length && !pending.length) return TileState.Water;
    if (ownLand && (!(hasFine && !useFine && limit > options.coarseStage) || coversBox(pending, box))) return TileState.Land;

    const children: MapEntry['children'] = [TileState.Coarser, TileState.Coarser, TileState.Coarser, TileState.Coarser];
    if (stage < limit) {
      for (let c = 0; c < 4; c++) {
        const cc = column * 2 + (c & 1);
        const cr = row * 2 + (c >> 1);
        const m = n * 2;
        const cb: Box = { west: cc / m, east: (cc + 1) / m, north: cr / m, south: (cr + 1) / m };
        if (stage + 1 > limitFor(cb)) continue;
        children[c] = visit(stage + 1, cc, cr, stage + 1 <= options.coarseStage || !hasFine ? clipPolygons(coarse, cb) : [], hasFine ? clipPolygons(fine, cb) : [], from + c / 4 ** (stage + 1));
      }
    }
    const tile = own.length && !ownLand ? makeTile(own, box, options.tolerance) : null;
    const uniform = ownLand ? TileState.Land : TileState.Water;
    // Nach dem Vereinfachen ist nichts übrig, und darunter gibt es auch nichts anderes
    if (!tile && children.every((s) => s === uniform || s === TileState.Coarser)) return uniform;
    const blob = tile ? encodeLandTile(tile) : null;
    if (tile) options.onTile?.(stage, tile.points.length / 2);
    entries.push({ stage, column, row, own: tile ? TileState.Entry : uniform, children, offset: blob ? options.write(blob) : 0, size: blob?.length ?? 0 });
    return TileState.Entry;
  };

  if (visit(0, 0, 0, options.coarse, options.fine, 0) !== TileState.Entry) {
    entries.push({ stage: 0, column: 0, row: 0, own: TileState.Water, children: [3, 3, 3, 3], offset: 0, size: 0 });
  }
  return entries;
}
