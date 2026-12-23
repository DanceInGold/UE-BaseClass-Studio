/**
 * Macht aus Landflächen (Länge und Breite in Grad) die Kachelpyramide der Seekarte. Läuft nur in der Pipeline,
 * nie im Spiel (D-5). Gleiche Eingabe, gleiche Ausgabe.
 *
 * Grobe Stufen kommen aus einer Quelle (Natural Earth), feine aus einer anderen (OpenStreetMap), siehe D-3.
 * Je Stufe wird vereinfacht: Punkte, die weniger als etwa ein Bildpunkt ausmachen, fallen weg.
 */
import earcut from 'earcut';
import { encodeLandTile, joinBanks, TILE_EXTENT, TileState, type LandTile, type MapEntry } from './format.js';
import { geoToUnit } from './geo.js';
import { banksOf, subtractWater, touchesWater, type BankAt, type Waterways } from './waterways.js';

/**
 * Stand der Rechnung in dieser Datei. Hochzählen, sobald dieselben Rohdaten andere Kacheln ergeben: Erst dann baut `setup`
 * fertige Teile neu. Ob es nötig ist, sagt packages/core/test/world-parts.test.ts.
 */
export const LAND_VERSION = 1;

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
  /** Flüsse und Häfen, die in der feinen Quelle fehlen. Gilt ab `coarseStage + 1`. */
  water?: Waterways;
  /** Wie viel beim Vereinfachen verloren gehen darf, als Anteil der Kachelkante. Größer = kleinere Datei. */
  tolerance?: number;
  /** Nimmt den Inhalt einer Kachel und nennt seinen Platz in der Datei. */
  write: (blob: Uint8Array) => number;
}

/** Zweig der Pyramide: eine Kachel der Stufe `splitStage` mit allem darunter. */
export interface MapPart {
  column: number;
  row: number;
}

export interface BuiltPart extends MapPart {
  /** `TileState` der obersten Kachel, wie ihn der Vorfahr in `children` einträgt. */
  state: number;
  entries: MapEntry[];
}

/** Einstellungen, die jeder Thread braucht. `fine` ist hier nur ein Ja oder Nein. */
export type PartOptions = Pick<BuildOptions, 'coarseStage' | 'worldStage' | 'detail' | 'tolerance' | 'water'> & { hasFine: boolean };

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

export function weighRing(r: Ring): void {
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

export interface Box {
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

/** Inhalt einer Kachel: vereinfacht, auf 16 Bit gerundet, in Dreiecke zerlegt. `null`, wenn nichts übrig bleibt. `bankAt` ordnet die Küste nach Ufern. */
export function makeTile(polygons: Polygon[], box: Box, relativeTolerance = DEFAULT_TOLERANCE, bankAt?: BankAt): LandTile | null {
  const size = box.east - box.west;
  const tolerance = (size * relativeTolerance) ** 2;
  const points: number[] = [];
  const triangles: number[] = [];
  /** Nach Ufer: Meer, Fluss, Kai. */
  const coast: [number[], number[], number[]] = [[], [], []];
  // So weit vor der Küste fragen, dass die Vereinfachung nicht stört
  const off = size * relativeTolerance * 2;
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
        if (border) continue;
        let bank: 0 | 1 | 2 = 0;
        if (bankAt) {
          // Wasser liegt in Laufrichtung rechts
          const length = Math.hypot(bx - ax, by - ay);
          bank = bankAt(box.west + ((ax + bx) / 2 / TILE_EXTENT) * size - ((by - ay) / length) * off, box.north + ((ay + by) / 2 / TILE_EXTENT) * size + ((bx - ax) / length) * off);
        }
        coast[bank].push(base + a, base + b);
      }
    }
  }
  if (!triangles.length) return null;
  return { points: Uint16Array.from(points), triangles: Uint16Array.from(triangles), coast: Uint16Array.from(joinBanks(...coast)) };
}

/** Feiner teilt niemand auf: 1024 Zweige sind klein genug, um einzelne neu zu bauen, und groß genug für mehrere Kerne. */
const FINEST_SPLIT = 5;

/** Stufe, an der die Pyramide in unabhängige Zweige zerfällt. Darüber genügt immer die grobe Quelle. */
export function splitStage(options: Pick<BuildOptions, 'coarseStage'>): number {
  return Math.min(FINEST_SPLIT, options.coarseStage);
}

export function tileBox(stage: number, column: number, row: number): Box {
  const n = 2 ** stage;
  return { west: column / n, east: (column + 1) / n, north: row / n, south: (row + 1) / n };
}

const touches = (d: DetailArea, box: Box) => d.west < box.east && d.east > box.west && d.north < box.south && d.south > box.north;

/** Reviere, die einen Zweig berühren. Andere ändern an ihm nichts. */
export function detailFor(detail: DetailArea[], part: MapPart, stage: number): DetailArea[] {
  const box = tileBox(stage, part.column, part.row);
  return detail.filter((d) => touches(d, box));
}

type Visit = (stage: number, column: number, row: number, coarse: Polygon[], fine: Polygon[]) => number;

/** Beschneidet beide Quellen auf eine Kachel. Immer Stufe für Stufe von oben, sonst weichen Schnittpunkte im letzten Bit ab. */
function clipSources(options: PartOptions, stage: number, box: Box, coarse: Polygon[], fine: Polygon[]): [Polygon[], Polygon[]] {
  let land = options.hasFine ? clipPolygons(fine, box) : [];
  // Einmal, an der ersten feinen Stufe. Alles darunter kommt aus dem Ergebnis
  if (stage === options.coarseStage + 1 && touchesWater(options.water, box)) land = subtractWater(land, options.water, box);
  return [stage <= options.coarseStage || !options.hasFine ? clipPolygons(coarse, box) : [], land];
}

/** Mit `built` endet der Weg an der Teilungsstufe, dort gilt das Ergebnis der Zweige. */
function visitor(options: PartOptions, entries: MapEntry[], write: BuildOptions['write'], built?: (column: number, row: number) => number): Visit {
  const { hasFine } = options;
  const split = splitStage(options);
  const limitFor = (box: Box): number => {
    let limit = options.worldStage;
    for (const d of options.detail) if (touches(d, box)) limit = Math.max(limit, d.stage);
    return limit;
  };

  const visit: Visit = (stage, column, row, coarse, fine) => {
    if (built && stage === split) return built(column, row);
    const box = tileBox(stage, column, row);
    const limit = limitFor(box);
    const useFine = hasFine && stage > options.coarseStage;
    const own = useFine ? fine : coarse;
    // Unter dieser Kachel kann die feine Quelle noch etwas anderes zeigen als die grobe
    const pending = hasFine && !useFine && limit > options.coarseStage ? fine : [];
    const ownLand = own.length > 0 && coversBox(own, box);
    // Nur Abkürzungen: Ohne sie käme unten aus den Kindern dasselbe heraus. Über den Zweigen fehlt die feine Quelle dafür
    if (!built) {
      if (!own.length && !pending.length) return TileState.Water;
      if (ownLand && (!(hasFine && !useFine && limit > options.coarseStage) || (coversBox(pending, box) && !touchesWater(options.water, box)))) return TileState.Land;
    }

    const children: MapEntry['children'] = [TileState.Coarser, TileState.Coarser, TileState.Coarser, TileState.Coarser];
    if (stage < limit) {
      for (let c = 0; c < 4; c++) {
        const cc = column * 2 + (c & 1);
        const cr = row * 2 + (c >> 1);
        const cb = tileBox(stage + 1, cc, cr);
        if (stage + 1 > limitFor(cb)) continue;
        children[c] = visit(stage + 1, cc, cr, ...clipSources(options, stage + 1, cb, coarse, fine));
      }
    }
    const tile = own.length && !ownLand ? makeTile(own, box, options.tolerance, useFine && touchesWater(options.water, box) ? banksOf(options.water, box) : undefined) : null;
    const uniform = ownLand ? TileState.Land : TileState.Water;
    // Nach dem Vereinfachen ist nichts übrig, und darunter gibt es auch nichts anderes
    if (!tile && children.every((s) => s === uniform || s === TileState.Coarser)) return uniform;
    const blob = tile ? encodeLandTile(tile) : null;
    entries.push({ stage, column, row, own: tile ? TileState.Entry : uniform, children, offset: blob ? write(blob) : 0, size: blob?.length ?? 0 });
    return TileState.Entry;
  };
  return visit;
}

/**
 * Baut einzelne Zweige, unabhängig von allen anderen und darum in jedem Thread. `coarse` und `fine` brauchen nur die Flächen,
 * die einen der Zweige berühren. `write` bekommt die Kacheln eines Zweigs am Stück, danach kommt `onPart`.
 */
export function buildParts(options: PartOptions & Pick<BuildOptions, 'coarse' | 'fine' | 'write'>, parts: MapPart[], onPart: (part: BuiltPart) => void): void {
  const split = splitStage(options);
  const descend = (stage: number, column: number, row: number, coarse: Polygon[], fine: Polygon[], wanted: MapPart[]) => {
    if (stage === split) {
      const entries: MapEntry[] = [];
      const state = visitor(options, entries, options.write)(stage, column, row, coarse, fine);
      onPart({ column, row, state, entries });
      return;
    }
    for (let c = 0; c < 4; c++) {
      const cc = column * 2 + (c & 1);
      const cr = row * 2 + (c >> 1);
      const shift = split - stage - 1;
      const inside = wanted.filter((p) => p.column >> shift === cc && p.row >> shift === cr);
      if (inside.length) descend(stage + 1, cc, cr, ...clipSources(options, stage + 1, tileBox(stage + 1, cc, cr), coarse, fine), inside);
    }
  };
  if (parts.length) descend(0, 0, 0, options.coarse, options.fine, parts);
}

/** Alle Zweige der Pyramide, Nachbarn stehen nah beieinander (Z-Kurve). */
export function listParts(options: Pick<BuildOptions, 'coarseStage'>): MapPart[] {
  const split = splitStage(options);
  return Array.from({ length: 4 ** split }, (_, i) => {
    const part = { column: 0, row: 0 };
    for (let b = 0; b < split; b++) {
      part.column |= ((i >> (2 * b)) & 1) << b;
      part.row |= ((i >> (2 * b + 1)) & 1) << b;
    }
    return part;
  });
}

/** Setzt die Stufen über den Zweigen darauf. Liefert alle Einträge, die der Zweige mit ihren Plätzen aus `parts`. */
export function joinParts(options: PartOptions & Pick<BuildOptions, 'coarse' | 'write'>, parts: BuiltPart[]): MapEntry[] {
  const split = splitStage(options);
  const states = new Map(parts.map((p) => [p.row * 2 ** split + p.column, p.state]));
  const entries: MapEntry[] = [];
  const state = visitor(options, entries, options.write, (column, row) => {
    const found = states.get(row * 2 ** split + column);
    if (found === undefined) throw new Error(`Zweig ${split}/${column}/${row} fehlt.`);
    return found;
  })(0, 0, 0, options.coarse, []);
  for (const p of parts) for (const e of p.entries) entries.push(e);
  if (state !== TileState.Entry) entries.push({ stage: 0, column: 0, row: 0, own: state, children: [3, 3, 3, 3], offset: 0, size: 0 });
  return entries;
}

/** Baut die ganze Pyramide in einem Thread. */
export function buildPyramid(options: BuildOptions): MapEntry[] {
  const settings = { ...options, hasFine: options.fine.length > 0 };
  const built: BuiltPart[] = [];
  buildParts(settings, listParts(options), (p) => built.push(p));
  return joinParts(settings, built);
}
