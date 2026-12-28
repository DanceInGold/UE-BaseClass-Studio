import { geoToUnit, unitToGeo } from './geo.js';
import { RANDOM_COVER_SOURCE, seededRandom } from './random-zones.js';
import { kindOf, zoneContains, zoneId, type LonLat, type WorldZone, type ZonePolygon, type ZoneSide } from './zones.js';

export interface CoverZoneOptions {
  /** Wie viele Zonen je Seite. Zusammen bedecken sie alles Wasser. */
  counts: Record<ZoneSide, number>;
  /** Gleicher Startwert, gleiche Zonen. */
  seed: number;
  isLand: (u: number, v: number) => boolean;
  /** Namen der neuen Zonen, z. B. „Feindliche Zone 3“. */
  nameOf: (side: ZoneSide, index: number) => string;
}

/** Bis hier reichen die Zonen, dort steht im Spiel das Packeis. */
export const COVER_MAX_LATITUDE = 80;

/** Felder der Rechnung einmal um die Erde, eines ist am Äquator etwa 39 km breit. */
const COLUMNS = 1024;
/** So viele Felder ragen die Zonen über die Küste ins Land. Damit gehören auch Buchten, Häfen und Flüsse bis Hamburg dazu. */
const SHORE = 4;
/** Kleinere Gewässer sind Seen, an ihnen liegt keine Zone. */
const MIN_SEA = 60;
/** Wege über Land zählen so viel mehr. Darum folgen die Grenzen dem Meer, und abgetrennte Meere bekommen trotzdem eine Zone. */
const LAND_COST = 8;
/** Die Umrisse dürfen so viele Felder abweichen. Unter 1, sonst entstünden Lücken zu vorhandenen Gebieten. */
const TOLERANCE = 0.75;
/** Dasselbe für den Rand an Land, den im Spiel niemand erreicht. */
const SHORE_TOLERANCE = 1;
const CANDIDATES = 24;

const NONE = -1;

/**
 * Teilt alles Wasser der Welt lückenlos in Zonen auf, die aneinander anschließen. Nachbarn haben an der gemeinsamen
 * Grenze genau dieselben Punkte. Gebiete aus `existing` bleiben frei, sie behalten ihren Platz.
 */
export function coverZones(existing: WorldZone[], options: CoverZoneOptions): WorldZone[] {
  const random = seededRandom(options.seed);
  const sides = (Object.entries(options.counts) as [ZoneSide, number][]).flatMap(([side, n]) => Array.from({ length: Math.max(0, Math.floor(n)) }, () => side));
  if (!sides.length) return [];

  const top = Math.round(geoToUnit(0, COVER_MAX_LATITUDE)[1] * COLUMNS);
  const grid = new Grid(COLUMNS, COLUMNS - 2 * top);
  const land = new Uint8Array(grid.size);
  for (let i = 0; i < grid.size; i++) land[i] = options.isLand((grid.x(i) + 0.5) / COLUMNS, (grid.y(i) + top + 0.5) / COLUMNS) ? 1 : 0;

  const kept = occupied(grid, top, existing);
  const sea = seaOf(grid, land);
  const free: number[] = [];
  for (let i = 0; i < grid.size; i++) if (sea[i] && kept[i] === NONE) free.push(i);
  if (!free.length) return [];

  const labels = spread(grid, land, pickStarts(grid, free, sides.length, random), kept);
  trim(grid, labels, land, sea);
  const count = Math.min(sides.length, free.length);
  overlapKept(grid, labels, count);
  fillLandlocked(grid, labels);

  const order = arrangeSides(sides.slice(0, count), neighbours(grid, labels, count), random);
  const outlines = trace(grid, labels, count);
  const ids = existing.map((z) => z.id);
  const names = new Set(existing.map((z) => z.name));
  const numbers: Record<ZoneSide, number> = { enemy: 0, friendly: 0, neutral: 0 };
  return outlines.flatMap((rings, i) => {
    if (!rings.length) return [];
    const side = order[i]!;
    let name = '';
    do name = options.nameOf(side, ++numbers[side]);
    while (names.has(name));
    names.add(name);
    const id = zoneId(name, ids);
    ids.push(id);
    return [{ id, name, side, source: RANDOM_COVER_SOURCE, polygons: toPolygons(rings, top) }];
  });
}

/** Rechteckiges Raster, das nach Osten und Westen zusammenhängt. */
class Grid {
  readonly size: number;
  constructor(readonly width: number, readonly height: number) {
    this.size = width * height;
  }
  x(i: number): number {
    return i % this.width;
  }
  y(i: number): number {
    return Math.floor(i / this.width);
  }
  /** Feld um (dx, dy) daneben, `NONE` über den Nord- und Südrand hinaus. */
  step(i: number, dx: number, dy: number): number {
    const y = this.y(i) + dy;
    if (y < 0 || y >= this.height) return NONE;
    return y * this.width + ((this.x(i) + dx + this.width) % this.width);
  }
  at(x: number, y: number): number {
    return y < 0 || y >= this.height ? NONE : y * this.width + (((x % this.width) + this.width) % this.width);
  }
}

const SIDES_4 = [[1, 0], [0, 1], [-1, 0], [0, -1]] as const;
const SIDES_8 = [...SIDES_4, [1, 1], [-1, 1], [-1, -1], [1, -1]] as const;

/** Zusammenhängende Felder mit derselben Eigenschaft. */
function* patches(grid: Grid, wanted: (i: number) => boolean): Generator<number[]> {
  const seen = new Uint8Array(grid.size);
  for (let start = 0; start < grid.size; start++) {
    if (seen[start] || !wanted(start)) continue;
    const patch = [start];
    seen[start] = 1;
    for (let k = 0; k < patch.length; k++) {
      for (const [dx, dy] of SIDES_4) {
        const next = grid.step(patch[k]!, dx, dy);
        if (next === NONE || seen[next] || !wanted(next)) continue;
        seen[next] = 1;
        patch.push(next);
      }
    }
    yield patch;
  }
}

/** Meere ohne Seen. */
function seaOf(grid: Grid, land: Uint8Array): Uint8Array {
  const sea = new Uint8Array(grid.size);
  for (const patch of patches(grid, (i) => !land[i])) if (patch.length >= MIN_SEA) for (const i of patch) sea[i] = 1;
  return sea;
}

/** Felder, deren Mitte in einem vorhandenen Gebiet liegt. */
function occupied(grid: Grid, top: number, existing: WorldZone[]): Int32Array {
  const kept = new Int32Array(grid.size).fill(NONE);
  for (const [n, zone] of existing.entries()) {
    if (kindOf(zone) !== 'territory') continue;
    const points = zone.polygons.flatMap(([outer]) => outer!.map((p) => geoToUnit(...p)));
    const [us, vs] = [points.map((p) => p[0] * COLUMNS), points.map((p) => p[1] * COLUMNS - top)];
    const west = Math.floor(Math.min(...us));
    const east = Math.min(Math.ceil(Math.max(...us)), west + COLUMNS);
    for (let y = Math.max(0, Math.floor(Math.min(...vs))); y < Math.min(grid.height, Math.ceil(Math.max(...vs))); y++) {
      const latitude = unitToGeo(0.5, (y + top + 0.5) / COLUMNS).latitude;
      for (let x = west; x < east; x++) {
        const longitude = ((x + 0.5) / COLUMNS - 0.5) * 360;
        if (zoneContains(zone.polygons, longitude - 360 * Math.round(longitude / 360), latitude)) kept[grid.at(x, y)] = n;
      }
    }
  }
  return kept;
}

/** Startfelder mit möglichst viel Abstand: Unter einigen zufälligen gewinnt das, dessen nächster Nachbar am weitesten weg ist. */
function pickStarts(grid: Grid, free: number[], count: number, random: () => number): number[] {
  const starts: number[] = [];
  const taken = new Set<number>();
  while (starts.length < Math.min(count, free.length)) {
    let best = NONE;
    let bestDistance = -1;
    for (let k = 0; k < CANDIDATES; k++) {
      let at = Math.floor(random() * free.length);
      while (taken.has(free[at]!)) at = (at + 1) % free.length;
      const cell = free[at]!;
      const nearest = Math.min(Infinity, ...starts.map((s) => {
        const dx = Math.abs(grid.x(cell) - grid.x(s));
        return Math.hypot(Math.min(dx, grid.width - dx), grid.y(cell) - grid.y(s));
      }));
      if (nearest > bestDistance) [best, bestDistance] = [cell, nearest];
    }
    starts.push(best);
    taken.add(best);
  }
  return starts;
}

/** Jedes Feld gehört zum Start mit dem kürzesten Weg übers Wasser. Vorhandene Gebiete (`-2 - n`) wachsen nur an Land weiter. */
function spread(grid: Grid, land: Uint8Array, starts: number[], kept: Int32Array): Int32Array {
  const labels = new Int32Array(grid.size).fill(NONE);
  const cost = new Int32Array(grid.size).fill(0x7fffffff);
  // Wege sind kurze ganze Zahlen (5 gerade, 7 schräg), dafür reicht ein Ring aus Eimern
  const ring: number[][] = Array.from({ length: 7 * LAND_COST + 1 }, () => []);
  let waiting = 0;
  const put = (cell: number, label: number, value: number) => {
    labels[cell] = label;
    cost[cell] = value;
    ring[value % ring.length]!.push(cell);
    waiting++;
  };
  for (let i = 0; i < grid.size; i++) if (kept[i] !== NONE) put(i, -2 - kept[i]!, 0);
  starts.forEach((cell, n) => put(cell, n, 0));
  for (let now = 0; waiting; now++) {
    const bucket = ring[now % ring.length]!;
    for (const cell of bucket) {
      waiting--;
      if (cost[cell] !== now) continue;
      SIDES_8.forEach(([dx, dy], k) => {
        const next = grid.step(cell, dx, dy);
        if (next === NONE || (labels[cell]! < NONE && !land[next])) return;
        const value = now + (k < 4 ? 5 : 7) * (land[next] ? LAND_COST : 1);
        if (value < cost[next]!) put(next, labels[cell]!, value);
      });
    }
    bucket.length = 0;
  }
  return labels;
}

/** Nimmt alles weg, was weiter als `SHORE` vom Meer liegt. Flüsse und Fjorde in Reichweite zählen zum Meer. */
function trim(grid: Grid, labels: Int32Array, land: Uint8Array, sea: Uint8Array): void {
  const small = [...patches(grid, (i) => !land[i] && !sea[i])];
  for (;;) {
    let near = sea;
    for (let k = 0; k < SHORE; k++) {
      const wider = near.slice();
      for (let i = 0; i < grid.size; i++) {
        if (near[i]) continue;
        // Abwechselnd vier und acht Nachbarn, damit der Rand rund wird
        if ((k % 2 ? SIDES_8 : SIDES_4).some(([dx, dy]) => near[grid.step(i, dx, dy)])) wider[i] = 1;
      }
      near = wider;
    }
    const reached = small.filter((patch) => !sea[patch[0]!] && patch.some((i) => near[i]));
    if (!reached.length) {
      for (let i = 0; i < grid.size; i++) if (!near[i]) labels[i] = NONE;
      return;
    }
    for (const patch of reached) for (const i of patch) sea[i] = 1;
  }
}

/** Neue Zonen reichen ein Feld weit unter vorhandene Gebiete, sonst bliebe an der Grenze ein schmaler Spalt. */
function overlapKept(grid: Grid, labels: Int32Array, count: number): void {
  const before = labels.slice();
  for (let i = 0; i < grid.size; i++) {
    if (before[i]! >= NONE) continue;
    const beside = SIDES_4.map(([dx, dy]) => before[grid.step(i, dx, dy)] ?? NONE).filter((l) => l >= 0 && l < count);
    if (beside.length) labels[i] = Math.min(...beside);
  }
}

/** Land, das ganz in einer Zone liegt, gehört dazu. Das spart Löcher, zum Beispiel für Australien. */
function fillLandlocked(grid: Grid, labels: Int32Array): void {
  const inside: [number[], number][] = [];
  for (const patch of patches(grid, (i) => labels[i] === NONE)) {
    const around = new Set<number>();
    for (const i of patch) for (const [dx, dy] of SIDES_4) around.add(labels[grid.step(i, dx, dy)] ?? NONE - 1);
    around.delete(NONE);
    const [only] = around;
    if (around.size === 1 && only! >= 0) inside.push([patch, only!]);
  }
  for (const [patch, label] of inside) for (const i of patch) labels[i] = label;
}

function neighbours(grid: Grid, labels: Int32Array, count: number): Set<number>[] {
  const out = Array.from({ length: count }, () => new Set<number>());
  for (let i = 0; i < grid.size; i++) {
    for (const [dx, dy] of SIDES_4.slice(0, 2)) {
      const [a, b] = [labels[i]!, labels[grid.step(i, dx, dy)] ?? NONE];
      if (a >= 0 && b >= 0 && a !== b) {
        out[a]!.add(b);
        out[b]!.add(a);
      }
    }
  }
  return out;
}

/** Mischt die Seiten so, dass möglichst selten zwei gleiche nebeneinander liegen. */
function arrangeSides(sides: ZoneSide[], beside: Set<number>[], random: () => number): ZoneSide[] {
  const order = [...sides];
  const swap = (i: number, j: number) => ([order[i], order[j]] = [order[j]!, order[i]!]);
  for (let i = order.length - 1; i > 0; i--) swap(i, Math.floor(random() * (i + 1)));
  const same = (i: number) => [...beside[i]!].filter((n) => order[n] === order[i]).length;
  for (let k = 0; k < order.length * 40; k++) {
    const [i, j] = [Math.floor(random() * order.length), Math.floor(random() * order.length)];
    if (order[i] === order[j]) continue;
    const before = same(i) + same(j);
    swap(i, j);
    if (same(i) + same(j) > before) swap(i, j);
  }
  return order;
}

/** Punkt in Feldern. x zählt über den Rand der Welt hinaus weiter. */
type Point = [number, number];

/** Umlauf um ein Feld, das Feld liegt rechts: Startecke, Richtung und Nachbar jeder Seite. */
const EDGES = [
  { corner: [0, 0], move: [1, 0], beside: [0, -1] },
  { corner: [1, 0], move: [0, 1], beside: [1, 0] },
  { corner: [1, 1], move: [-1, 0], beside: [0, 1] },
  { corner: [0, 1], move: [0, -1], beside: [-1, 0] },
] as const;

interface Step {
  corner: Point;
  mid: Point;
  /** Nummer der Seite, für beide Nachbarn dieselbe. */
  key: number;
  /** Gegenüber liegt keine Zone. */
  open: boolean;
}

/** Umrisse aller Zonen als geschlossene Ringe. */
function trace(grid: Grid, labels: Int32Array, count: number): Point[][][] {
  const cells: number[][] = Array.from({ length: count }, () => []);
  for (let i = 0; i < grid.size; i++) if (labels[i]! >= 0) cells[labels[i]!]!.push(i);
  // Reicht eine Zone einmal um die Erde, hat sie keinen geschlossenen Umriss. Dann ist an der Naht Schluss.
  const cut = new Set<number>();
  const labelBeside = (cell: number, dx: number, dy: number): number => {
    const next = grid.step(cell, dx, dy);
    if (next === NONE) return NONE;
    if (dx && cut.has(labels[cell]!) && Math.abs(grid.x(next) - grid.x(cell)) > 1) return NONE;
    return labels[next]!;
  };
  /** An dieser Ecke treffen sich mehr als zwei Zonen, oder eine endet an der Naht. Solche Ecken bleiben immer stehen. */
  const isJunction = (x: number, y: number): boolean => {
    const around = [grid.at(x - 1, y - 1), grid.at(x, y - 1), grid.at(x, y), grid.at(x - 1, y)].map((i) => (i === NONE ? NONE : Math.max(NONE, labels[i]!)));
    if (x % grid.width === 0 && around.some((l) => cut.has(l)) && around.some((l) => l !== around[0])) return true;
    return around.filter((l, k) => l !== around[(k + 1) % 4]).length > 2;
  };
  const ringsOf = (label: number): Point[][] | null => {
    const seen = new Set<number>();
    const rings: Point[][] = [];
    for (const start of cells[label]!) {
      for (let first = 0; first < 4; first++) {
        const [bx, by] = EDGES[first]!.beside;
        if (labelBeside(start, bx, by) === label || seen.has(start * 4 + first)) continue;
        const walk: Step[] = [];
        let [cell, side, x, y] = [start, first, grid.x(start), grid.y(start)];
        do {
          seen.add(cell * 4 + side);
          const { corner, move, beside } = EDGES[side]!;
          const at: Point = [x + corner[0], y + corner[1]];
          const [kx, ky] = [Math.min(at[0], at[0] + move[0]), Math.min(at[1], at[1] + move[1])];
          walk.push({ corner: at, mid: [at[0] + move[0] / 2, at[1] + move[1] / 2], key: (ky * grid.width + (((kx % grid.width) + grid.width) % grid.width)) * 2 + (move[0] ? 0 : 1), open: labelBeside(cell, beside[0], beside[1]) === NONE });
          // Am Ende der Seite: um das eigene Feld herum, geradeaus weiter oder ins schräge Feld
          const [ax, ay] = EDGES[(side + 1) % 4]!.beside;
          if (labelBeside(cell, ax, ay) !== label) side = (side + 1) % 4;
          else {
            const ahead = grid.step(cell, ax, ay);
            [x, y] = [x + ax, y + ay];
            const [ox, oy] = EDGES[side]!.beside;
            if (labelBeside(ahead, ox, oy) !== label) cell = ahead;
            else {
              cell = grid.step(ahead, ox, oy);
              [x, y] = [x + ox, y + oy];
              side = (side + 3) % 4;
            }
          }
        } while (cell !== start || side !== first);
        if (x !== grid.x(start)) return null;
        rings.push(smooth(walk, isJunction));
      }
    }
    return rings;
  };
  for (let label = 0; label < count; label++) if (!ringsOf(label)) cut.add(label);
  return cells.map((_, label) => ringsOf(label)!.filter((r) => r.length > 2));
}

/** Vereinfacht den Umriss Stück für Stück zwischen den Ecken, an denen sich Zonen treffen. Beide Nachbarn kommen auf dieselben Punkte. */
function smooth(walk: Step[], isJunction: (x: number, y: number) => boolean): Point[] {
  const n = walk.length;
  let breaks = walk.flatMap((e, i) => (isJunction(...e.corner) ? [i] : []));
  const closed = !breaks.length;
  if (closed) {
    // Ohne feste Ecke: an der Seite mit der kleinsten Nummer und der am weitesten davon entfernten teilen
    const first = walk.reduce((best, e, i) => (e.key < walk[best]!.key ? i : best), 0);
    const from = walk[first]!.mid;
    const far = walk.reduce((best, e, i) => {
      const [d, b] = [Math.hypot(e.mid[0] - from[0], e.mid[1] - from[1]), Math.hypot(walk[best]!.mid[0] - from[0], walk[best]!.mid[1] - from[1])];
      return d > b || (d === b && e.key < walk[best]!.key) ? i : best;
    }, first);
    breaks = [first, far].sort((a, b) => a - b);
  }
  const out: Point[] = [];
  breaks.forEach((from, k) => {
    const length = ((breaks[(k + 1) % breaks.length]! - from + n - 1) % n) + 1;
    const part = Array.from({ length }, (_, i) => walk[(from + i) % n]!);
    const next = walk[(from + length) % n]!;
    const points: Point[] = closed ? [...part.map((e) => e.mid), next.mid] : [part[0]!.corner, ...part.map((e) => e.mid), next.corner];
    // Immer in derselben Richtung rechnen, egal von welcher Zone aus
    const flip = part[0]!.key > (closed ? next.key : part.at(-1)!.key);
    const line = simplify(flip ? points.reverse() : points, part.every((e) => e.open) ? SHORE_TOLERANCE : TOLERANCE);
    if (flip) line.reverse();
    out.push(...line.slice(0, -1));
  });
  return out;
}

/** Douglas-Peucker. Anfang und Ende bleiben stehen. */
function simplify(points: Point[], tolerance: number): Point[] {
  const keep = new Uint8Array(points.length);
  keep[0] = keep[points.length - 1] = 1;
  const parts: [number, number][] = [[0, points.length - 1]];
  while (parts.length) {
    const [from, to] = parts.pop()!;
    const [[ax, ay], [bx, by]] = [points[from]!, points[to]!];
    const [dx, dy] = [bx - ax, by - ay];
    let worst = tolerance;
    let at = NONE;
    for (let i = from + 1; i < to; i++) {
      const [px, py] = [points[i]![0] - ax, points[i]![1] - ay];
      const t = Math.max(0, Math.min(1, (px * dx + py * dy) / (dx * dx + dy * dy || 1)));
      const off = Math.hypot(px - dx * t, py - dy * t);
      if (off > worst + 1e-9) [worst, at] = [off, i];
    }
    if (at === NONE) continue;
    keep[at] = 1;
    parts.push([from, at], [at, to]);
  }
  return points.filter((_, i) => keep[i]);
}

/** Ringe rechtsherum sind Flächen, linksherum Löcher (y zeigt nach Süden). */
function toPolygons(rings: Point[][], top: number): ZonePolygon[] {
  const area = (r: Point[]) => r.reduce((sum, [x, y], i) => sum + x * r[(i + 1) % r.length]![1] - r[(i + 1) % r.length]![0] * y, 0) / 2;
  const shifted = (r: Point[], by: number) => r.map(([x, y]): Point => [x + by, y]);
  const outers = rings.filter((r) => area(r) > 0).sort((a, b) => area(b) - area(a)).map((r) => {
    const xs = r.map((p) => p[0]);
    // Die Mitte liegt zwischen -180° und 180°, darüber hinaus zählt die Länge einfach weiter
    return [shifted(r, -COLUMNS * Math.floor((Math.min(...xs) + Math.max(...xs)) / 2 / COLUMNS))];
  });
  for (const hole of rings.filter((r) => area(r) < 0)) {
    // Das kleinste umgebende Teil, die Teile sind nach Größe sortiert
    for (const outer of [...outers].reverse()) {
      const by = [0, COLUMNS, -COLUMNS].find((s) => pointInRing(outer[0]!, hole[0]![0] + s, hole[0]![1]));
      if (by === undefined) continue;
      outer.push(shifted(hole, by));
      break;
    }
  }
  const round = (x: number) => Math.round(x * 1e5) / 1e5;
  const toLonLat = ([x, y]: Point): LonLat => [round((x / COLUMNS - 0.5) * 360), round(unitToGeo(0.5, (y + top) / COLUMNS).latitude)];
  return outers.map((polygon) => polygon.map((r) => r.map(toLonLat)));
}

function pointInRing(ring: Point[], x: number, y: number): boolean {
  let inside = false;
  ring.forEach(([bx, by], i) => {
    const [ax, ay] = ring[(i + ring.length - 1) % ring.length]!;
    if (ay > y !== by > y && x < ax + ((y - ay) / (by - ay)) * (bx - ax)) inside = !inside;
  });
  return inside;
}
