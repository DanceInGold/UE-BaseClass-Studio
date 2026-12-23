/**
 * Befahrbares Wasser hinter der Küste, etwa die Elbe bis Hamburg. OpenStreetMap zählt Flüsse nur bis zur Mündung zur Küste, weiter
 * oben sind sie in den Küstendaten Land. Die Dateien in world/waterways (aus scripts/world-water.mjs) ziehen wir davon ab.
 * Nur für Node, wie die ganze Pipeline.
 */
import { Clipper64, ClipType, FillRule, PolyTree64, type Path64, type PolyPath64 } from 'clipper2-ts';
import { clipPolygons, prepareRing, weighRing, type Box, type Polygon } from './tiler.js';

/** Hochzählen, sobald dieselben Rohdaten hier andere Kacheln ergeben, wie `LAND_VERSION`. Betrifft nur Teile mit Wasserwegen. */
export const WATER_VERSION = 1;

/** Wasserflächen in Weltanteilen, getrennt nach ihrem Ufer. */
export interface Waterways {
  /** Natürliches Ufer. */
  river: Polygon[];
  /** Kaimauern: Hafenbecken und Kanäle. */
  quay: Polygon[];
  box: Box;
}

export interface WaterwayFile {
  format: 'bcs-waterways';
  version: 1;
  name: string;
  source: { name: string; license: string; attribution: string; date?: string };
  bounds: [number, number, number, number];
  river: [number, number][][][];
  quay: [number, number][][][];
}

export function prepareWaterways(files: WaterwayFile[]): Waterways {
  const out: Waterways = { river: [], quay: [], box: { west: Infinity, east: -Infinity, north: Infinity, south: -Infinity } };
  for (const file of files) {
    if (file.format !== 'bcs-waterways' || file.version !== 1) throw new Error(`Wasserwege „${file.name}“: unbekanntes Format.`);
    for (const kind of ['river', 'quay'] as const) {
      for (const rings of file[kind]) {
        const polygon = rings.map((r) => prepareRing(r.flat())).filter((r) => r !== null);
        out[kind].push(polygon);
        const outer = polygon[0]!;
        for (let i = 0; i < outer.length; i += 3) {
          out.box.west = Math.min(out.box.west, outer[i]!);
          out.box.east = Math.max(out.box.east, outer[i]!);
          out.box.north = Math.min(out.box.north, outer[i + 1]!);
          out.box.south = Math.max(out.box.south, outer[i + 1]!);
        }
      }
    }
  }
  return out;
}

export const touchesWater = (water: Waterways | undefined, box: Box): water is Waterways =>
  !!water && water.box.west < box.east && water.box.east > box.west && water.box.north < box.south && water.box.south > box.north;

/** So viele Schritte hat eine Kachel beim Verschneiden. An der ersten feinen Stufe (8) sind das 2 mm. */
const STEPS = 2 ** 26;

/** Zieht das Wasser vom Land einer Kachel ab. `land` muss schon auf `box` beschnitten sein. */
export function subtractWater(land: Polygon[], water: Waterways, box: Box): Polygon[] {
  const holes = clipPolygons([...water.river, ...water.quay], box);
  if (!holes.length || !land.length) return land;
  const size = box.east - box.west;
  const paths = (list: Polygon[]) => list.flatMap((p) => p.map((r) => {
    const path: Path64 = [];
    for (let i = 0; i < r.length; i += 3) path.push({ x: Math.round(((r[i]! - box.west) / size) * STEPS), y: Math.round(((r[i + 1]! - box.north) / size) * STEPS) });
    return path;
  }));
  // Einzeln abziehen: Wasserflächen dürfen sich überlappen, ihre Inseln sind trotzdem Löcher
  let rest = paths(land);
  let tree = new PolyTree64();
  for (const hole of holes) {
    const c = new Clipper64();
    c.addSubject(rest);
    c.addClip(paths([hole]));
    tree = new PolyTree64();
    c.execute(ClipType.Difference, FillRule.EvenOdd, tree);
    rest = [];
    eachPath(tree, (p) => rest.push(p));
  }
  const ring = (path: Path64) => {
    const r = new Float64Array(path.length * 3);
    path.forEach((p, i) => {
      // Am Rand genau die Zahl der Kachel, sonst passt der Nachbar nicht
      r[i * 3] = p.x === 0 ? box.west : p.x === STEPS ? box.east : box.west + (p.x / STEPS) * size;
      r[i * 3 + 1] = p.y === 0 ? box.north : p.y === STEPS ? box.south : box.north + (p.y / STEPS) * size;
    });
    weighRing(r);
    // Punkte auf dem Rand bleiben in jeder Stufe, wie beim Beschneiden
    path.forEach((p, i) => {
      if (p.x === 0 || p.x === STEPS || p.y === 0 || p.y === STEPS) r[i * 3 + 2] = Infinity;
    });
    return r;
  };
  const out: Polygon[] = [];
  const collect = (node: PolyPath64 | PolyTree64) => {
    for (let i = 0; i < node.count; i++) {
      const outer = node.child(i);
      const polygon: Polygon = [ring(outer.poly!)];
      for (let k = 0; k < outer.count; k++) {
        polygon.push(ring(outer.child(k).poly!));
        collect(outer.child(k));
      }
      out.push(polygon);
    }
  };
  collect(tree);
  return out;
}

function eachPath(node: PolyPath64 | PolyTree64, visit: (path: Path64) => void): void {
  for (let i = 0; i < node.count; i++) {
    visit(node.child(i).poly!);
    eachPath(node.child(i), visit);
  }
}

/** Welche Art Ufer ein Ort im Wasser hat: 0 Meer, 1 Fluss, 2 Kai. */
export type BankAt = (u: number, v: number) => 0 | 1 | 2;

/** Für eine Kachel und etwas Rand ringsum. */
export function banksOf(water: Waterways, box: Box): BankAt | undefined {
  const pad = (box.east - box.west) / 50;
  const wide = { west: box.west - pad, east: box.east + pad, north: box.north - pad, south: box.south + pad };
  const river = clipPolygons(water.river, wide);
  const quay = clipPolygons(water.quay, wide);
  if (!river.length && !quay.length) return undefined;
  return (u, v) => (quay.some((p) => inside(p, u, v)) ? 2 : river.some((p) => inside(p, u, v)) ? 1 : 0);
}

function inside(polygon: Polygon, x: number, y: number): boolean {
  let found = false;
  for (const r of polygon) {
    for (let i = 0, j = r.length - 3; i < r.length; j = i, i += 3) {
      const ay = r[i + 1]!, by = r[j + 1]!;
      if (ay > y !== by > y && x < ((r[j]! - r[i]!) * (y - ay)) / (by - ay) + r[i]!) found = !found;
    }
  }
  return found;
}
