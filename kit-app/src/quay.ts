/** Kaimauern: Mauerstücke entlang der Uferlinie, Pflaster dahinter. Dieselben Regeln wie im Spiel (QuayLayout.h) und in Blender (layout.py). */
import { hash01, pickModule, type KitRules, type Part } from './layout.js';

export type Point = [number, number];
const DEPTH = 1600;
/** Schmaleres Land als das Doppelte ist ganz gepflastert. */
const REACH = 3000;
/** So breit ist ein Streifen Pflaster, wo das Land entlang eines Moduls schmaler wird. */
const STRIP = 100;
/** Schärfere Knicke bekommen eine Mauerecke, alles andere geht die Mauer in kleinen Schritten mit. */
const CORNER = 0.4363;

export interface QuayPiece {
  slot: string;
  x: number;
  y: number;
  z: number;
  /** Bogenmaß. */
  yaw: number;
  along: number;
  depth: number;
  pick: number;
}

const way = (a: Point, b: Point) => Math.hypot(b[0] - a[0], b[1] - a[1]);
function turn(before: Point, here: Point, after: Point): number {
  const [inX, inY, outX, outY] = [here[0] - before[0], here[1] - before[1], after[0] - here[0], after[1] - here[1]];
  return Math.atan2(inX * outY - inY * outX, inX * outX + inY * outY);
}
function bend(points: Point[], index: number, closed: boolean): number {
  const last = points.length - 1;
  if (index > 0 && index < last) return turn(points[index - 1]!, points[index]!, points[index + 1]!);
  return closed ? turn(points[last - 1]!, points[0]!, points[1]!) : 0;
}

/** Wo hinter dem Pflaster wieder Wasser kommt, deckt die andere Seite ihre Hälfte ab. */
const deckDepth = (low: number, high: number) => (low < REACH * 2 ? Math.max(low * 0.5 + 10, Math.min(high < REACH * 2 ? high * 0.5 + 10 : DEPTH, low + 30)) : DEPTH);

/** Entlang der Punkte liegt das Wasser bei (dy, -dx). `room`: wie viel Land hinter einem Platz am Ufer liegt, in cm. `ends`: an welchem Ende eine Mauer ins Land zurückläuft. */
export function layoutQuay(kit: KitRules, points: Point[], seed: number, room?: (place: Point, into: Point) => number, closed = false, ends = [false, false]): QuayPiece[] {
  const out: QuayPiece[] = [];
  const last = points.length - 1;
  if (last < 1) return out;
  const nodes: Point[] = [points[0]!];
  for (let start = 0; start < last; ) {
    let end = start + 1;
    let length = way(points[start]!, points[end]!);
    while (end < last && Math.abs(bend(points, end, closed)) <= CORNER) {
      length += way(points[end]!, points[end + 1]!);
      end++;
    }
    const count = Math.max(1, Math.floor(length / kit.width + 0.5));
    let [at, passed] = [start, 0];
    for (let index = 1; index < count; index++) {
      const wanted = (length * index) / count;
      let here = way(points[at]!, points[at + 1]!);
      while (at + 1 < end && passed + here < wanted) {
        passed += here;
        at++;
        here = way(points[at]!, points[at + 1]!);
      }
      const [a, b] = [points[at]!, points[at + 1]!];
      const part = Math.min(Math.max((wanted - passed) / Math.max(here, 1e-6), 0), 1);
      nodes.push([a[0] + (b[0] - a[0]) * part, a[1] + (b[1] - a[1]) * part]);
    }
    nodes.push(points[end]!);
    start = end;
  }
  const put = (slot: string, x: number, y: number, z: number, yaw: number, along: number, depth: number) => out.push({ slot, x, y, z, yaw, along, depth, pick: hash01(out.length, seed, 23) });
  for (let index = 0; index + 1 < nodes.length; index++) {
    const [a, b] = [nodes[index]!, nodes[index + 1]!];
    const length = way(a, b);
    if (length < 1) continue;
    const [tx, ty] = [(b[0] - a[0]) / length, (b[1] - a[1]) / length];
    const [yaw, x, y, along] = [Math.atan2(-tx, ty), (a[0] + b[0]) * 0.5, (a[1] + b[1]) * 0.5, length / kit.width];
    const [before, after] = [bend(nodes, index, closed), bend(nodes, index + 1, closed)];
    const other = along > 0.75 && along < 1.3 && hash01(index, seed, 5) < 0.2;
    put(other ? 'QuayWallB' : 'QuayWall', x, y, kit.height, yaw, along, 1);
    if (along > 0.6 && index % 3 === 1) put('QuayTop', x, y, kit.height, yaw, 1, 1);
    if (Math.abs(before) > CORNER) put('QuayCorner', a[0], a[1], kit.height, yaw - before * 0.5, 1, 1);
    const into: Point = [-ty, tx];
    const strips = Math.max(1, Math.ceil(length / STRIP));
    const free = Array.from({ length: strips + 1 }, (_, number) => {
      const place = length * Math.min(Math.max(number / strips, 0.01), 0.99);
      const here = room ? Math.min(REACH * 2, room([a[0] + tx * place, a[1] + ty * place], into)) : REACH * 2;
      const fromA = before > 1.5708 ? place * Math.tan(3.14159265 - before) : 1000;
      const fromB = after > 1.5708 ? (length - place) * Math.tan(3.14159265 - after) : 1000;
      return Math.min(here, ...[fromA, fromB].filter((near) => near < 150));
    });
    const depths = Array.from({ length: strips }, (_, number) => deckDepth(Math.min(free[number]!, free[number + 1]!), Math.max(free[number]!, free[number + 1]!)));
    for (let first = 0; first < strips; ) {
      let [least, deep, next] = [depths[first]!, depths[first]!, first + 1];
      for (; next < strips && Math.max(deep, depths[next]!) <= Math.min(least, depths[next]!) * 1.1; next++) [least, deep] = [Math.min(least, depths[next]!), Math.max(deep, depths[next]!)];
      const [wide, middle] = [(length * (next - first)) / strips, ((length * (next + first)) / strips) * 0.5];
      const rows = Math.max(1, Math.ceil(deep / kit.width - 0.25));
      const row = deep / rows;
      for (let number = 0; number < rows; number++) {
        const [far, back] = [(number + 1) * row, number * row];
        const left = before < 0 && first === 0 ? far * Math.tan(Math.min(-before, 1.5708) * 0.5) : 0;
        const right = after < 0 && next === strips ? far * Math.tan(Math.min(-after, 1.5708) * 0.5) : 0;
        const shift = middle + (right - left) * 0.5;
        put('QuayDeck', a[0] + tx * shift + into[0] * back, a[1] + ty * shift + into[1] * back, kit.height - 1 - (index % 4), yaw, (wide + left + right) / kit.width, row / kit.width);
      }
      first = next;
    }
    const close = (at: Point, side: number, deep: number) => {
      const walls = Math.max(1, Math.floor(deep / kit.width + 0.5));
      for (let number = 0; number < walls; number++) {
        const back = ((number + 0.5) * deep) / walls;
        put('QuayWall', at[0] + into[0] * back, at[1] + into[1] * back, kit.height, Math.atan2(ty * side, tx * side), deep / walls / kit.width, 1);
      }
      put('QuayCorner', at[0], at[1], kit.height, Math.atan2(ty * side - tx, tx * side + ty), 1, 1);
    };
    if (ends[0] && index === 0) close(a, -1, depths[0]!);
    if (ends[1] && index + 2 === nodes.length) close(b, 1, depths.at(-1)!);
  }
  return out;
}

/** Eine Bucht, eine Landspitze und dazwischen eine Mauer aus so vielen Modulen. Vorn ist +X. */
export function sampleShore(width: number, wide: number): Point[] {
  const [half, side] = [wide * width * 0.5, width * 3];
  return [[-side, -half - side], [-side, -half], [0, -half], [0, half], [-side, half]];
}

export function buildQuay(kit: KitRules, points: Point[], seed: number): Part[] {
  return layoutQuay(kit, points, seed).flatMap(({ slot, x, y, z, yaw, along, depth, pick }) => {
    const module = pickModule(kit, slot, pick);
    return module ? [{ module, x, y, z, yaw: (yaw * 180) / Math.PI, along, depth }] : [];
  });
}
