import { limit, smooth, TAU } from './seaWaves';
import plans from './towns.fixture.json';

/**
 * Küste der Vorschau mit Ort und Wald. Die Orte hat der Planer des Plugins gesetzt (`towns.fixture.json`, geschrieben von
 * scripts/test/living-world.cpp). Der Wald folgt denselben Regeln wie `ScatterPlants` in TownPlanner.h, Haine und Modelle sind einfacher.
 */
export interface TownPlan {
  /** Faktor auf die Einwohner. */
  size: number;
  count: number;
  /** Je Haus sieben Zahlen: Ort landeinwärts und am Ufer entlang, Höhe des Bodens, Drehung, Tiefe, Breite, Höhe bis zum Dach. Alles in m. */
  houses: number[];
  /** Je Teil fünf Zahlen: Art, Ort, Höhe, Drehung. */
  things: number[];
  /** Je Boot drei Zahlen: Ort und Drehung. */
  boats: number[];
}
export const PLANS = plans as TownPlan[];
/** Einwohner des Beispielorts bei Größe 1. */
export const PEOPLE = 20000;
/** Die Vorschau kennt sieben Größen und nimmt die nächste. */
export const planFor = (size: number): TownPlan => PLANS.reduce((best, p) => (Math.abs(Math.log(p.size / size)) < Math.abs(Math.log(best.size / size)) ? p : best));
/** Länge am Ufer in m, wie `TownExtent`. */
export const townLength = (people: number) => 2 * limit(9 * Math.max(people, 60) ** 0.38, 70, 2100);
/** Anteil der hellen Fenster, wie `UpdateLights`. */
export const awake = (light: number, hour: number) => Math.min(1, light * (0.62 + (0.1 - 0.62) * smooth(21.5, 25.5, hour < 12 ? hour + 24 : hour)));

export function hash(x: number, y: number, seed: number): number {
  let h = Math.imul(x | 0, 374761393) ^ Math.imul(y | 0, 668265263) ^ Math.imul(seed, 2147483647);
  h = Math.imul(h ^ (h >>> 13), 1274126177);
  h = Math.imul(h ^ (h >>> 16), 1597334677);
  return ((h ^ (h >>> 15)) >>> 0) / 4294967296;
}
/** Weiches Rauschen, 0 bis 1. */
export function noise(x: number, y: number, seed: number): number {
  const [i, j] = [Math.floor(x), Math.floor(y)];
  const ease = (f: number) => f * f * (3 - 2 * f);
  const [u, v] = [ease(x - i), ease(y - j)];
  const at = (a: number, b: number) => hash(i + a, j + b, seed);
  return (at(0, 0) * (1 - u) + at(1, 0) * u) * (1 - v) + (at(0, 1) * (1 - u) + at(1, 1) * u) * v;
}

/** Abstand vom Ufer in m, wie `SampleShore` im Test. */
const shoreOf = (inland: number, along: number) => inland - 90 * Math.sin(along / 600);
/** Bis 400 m wie der Boden, auf dem der Planer gebaut hat, dahinter Hügel. */
export function heightAt(inland: number, along: number): number {
  const d = shoreOf(inland, along);
  if (d < 0) return Math.max(-30, d * 0.08);
  return Math.min(2.6, d * 0.09) + smooth(60, 900, d) * 30 + smooth(400, 2200, d) * 230 * (0.35 + noise(inland / 520, along / 520, 3));
}

/** So weit liegt das Schiff vor dem Ufer, das Land in Richtung Norden. */
export const OFFSHORE = 230;

type Rgb = readonly [number, number, number];

/** Sammelt Dreiecke: Ort, Richtung, Farbe, neun Zahlen je Ecke. Eine Farbe über 2 leuchtet von selbst. */
export class Mesh {
  private data = new Float32Array(1 << 16);
  private used = 0;

  vertex(x: number, y: number, z: number, nx: number, ny: number, nz: number, c: Rgb): void {
    if (this.used + 9 > this.data.length) {
      const more = new Float32Array(this.data.length * 2);
      more.set(this.data);
      this.data = more;
    }
    const { data } = this;
    let i = this.used;
    data[i++] = x; data[i++] = y; data[i++] = z;
    data[i++] = nx; data[i++] = ny; data[i++] = nz;
    data[i++] = c[0]; data[i++] = c[1]; data[i++] = c[2];
    this.used = i;
  }
  /** Ein Dreieck. Seine Richtung zeigt nach oben oder von `from` weg. */
  face(a: Rgb, b: Rgb, c: Rgb, paint: Rgb, from?: Rgb): void {
    const [ux, uy, uz] = [b[0] - a[0], b[1] - a[1], b[2] - a[2]];
    const [vx, vy, vz] = [c[0] - a[0], c[1] - a[1], c[2] - a[2]];
    let [nx, ny, nz] = [uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx];
    const wrong = from ? nx * (a[0] - from[0]) + ny * (a[1] - from[1]) + nz * (a[2] - from[2]) < 0 : ny < 0;
    const l = (Math.hypot(nx, ny, nz) || 1) * (wrong ? -1 : 1);
    nx /= l; ny /= l; nz /= l;
    for (const p of [a, b, c]) this.vertex(p[0], p[1], p[2], nx, ny, nz, paint);
  }
  quad(a: Rgb, b: Rgb, c: Rgb, d: Rgb, paint: Rgb, from?: Rgb): void {
    this.face(a, b, c, paint, from);
    this.face(a, c, d, paint, from);
  }
  /** Quader mit gedrehtem Grundriss. x und z sind die Mitte, `deep` liegt in Richtung der Drehung. */
  box(x: number, y: number, z: number, yaw: number, deep: number, wide: number, high: number, paint: Rgb, roof?: { high: number; paint: Rgb }): void {
    const [c, s] = [Math.cos(yaw), Math.sin(yaw)];
    const at = (u: number, v: number, h: number): Rgb => [x + (u * deep * c - v * wide * s) / 2, y + h, z + (u * deep * s + v * wide * c) / 2];
    const middle: Rgb = [x, y + high / 2, z];
    for (const [a, b] of [[[1, -1], [1, 1]], [[-1, -1], [-1, 1]], [[-1, 1], [1, 1]], [[-1, -1], [1, -1]]] as const) this.quad(at(a[0], a[1], 0), at(b[0], b[1], 0), at(b[0], b[1], high), at(a[0], a[1], high), paint, middle);
    if (!roof) {
      this.quad(at(-1, -1, high), at(1, -1, high), at(1, 1, high), at(-1, 1, high), paint);
      return;
    }
    // Giebeldach, der First läuft über die Breite
    const [front, back] = [at(0, -1, high + roof.high), at(0, 1, high + roof.high)];
    for (const side of [-1.12, 1.12]) this.quad(at(side, -1.04, high - 0.2), at(side, 1.04, high - 0.2), back, front, roof.paint);
    this.face(at(-1, -1, high), at(1, -1, high), front, paint, middle);
    this.face(at(-1, 1, high), at(1, 1, high), back, paint, middle);
  }
  done(): Float32Array<ArrayBuffer> {
    return this.data.slice(0, this.used);
  }
}

/** Vom Land in die Vorschau: Norden ist x, Osten z. */
const north = (inland: number) => inland + OFFSHORE;

const WALLS: Rgb[] = [[0.56, 0.24, 0.17], [0.62, 0.31, 0.21], [0.5, 0.21, 0.16], [0.82, 0.77, 0.67], [0.68, 0.4, 0.27], [0.88, 0.86, 0.8]];
const ROOFS: Rgb[] = [[0.42, 0.17, 0.12], [0.5, 0.21, 0.13], [0.26, 0.25, 0.26], [0.36, 0.15, 0.11]];
const LIT: Rgb = [2.98, 2.72, 2.36];
const PANE: Rgb = [0.13, 0.16, 0.19];
const THINGS: { deep: number; wide: number; high: number; paint: Rgb }[] = [
  { deep: 26, wide: 12, high: 1, paint: [0.55, 0.54, 0.51] },
  { deep: 5, wide: 5, high: 24, paint: [0.82, 0.5, 0.12] },
  { deep: 14, wide: 10, high: 13, paint: [0.52, 0.23, 0.17] },
  { deep: 20, wide: 36, high: 9, paint: [0.63, 0.65, 0.66] },
  { deep: 6, wide: 2.6, high: 0.35, paint: [0.45, 0.36, 0.27] },
  { deep: 12, wide: 10, high: 7, paint: [0.2, 0.38, 0.52] },
];

/** Der Ort mit Häusern, Hafen und Booten. `light` ist der Anteil der hellen Fenster, 0 am Tag. */
export function townMesh(plan: TownPlan, light: number, boats: number): Float32Array<ArrayBuffer> {
  const out = new Mesh();
  const { houses, things } = plan;
  for (let i = 0; i < houses.length; i += 7) {
    const [x, z, low, yaw, deep, wide, high] = houses.slice(i, i + 7) as [number, number, number, number, number, number, number];
    const look = hash(i, 1, 5);
    // Der Umriss kommt aus der Mitte der Teile, die Wände sitzen außen
    out.box(north(x), low - 1, z, yaw, deep, wide, high + 1, WALLS[Math.floor(look * WALLS.length)]!, { high: deep * 0.5, paint: ROOFS[Math.floor(hash(i, 2, 5) * ROOFS.length)]! });
    const [c, s] = [Math.cos(yaw), Math.sin(yaw)];
    for (let floor = 0; floor < Math.round(high / 3.1); floor++) {
      for (let side = 0; side < 3; side++) {
        const across = side ? deep : wide;
        for (let n = 0; n < Math.round(across / 3); n++) {
          const along = (n - (Math.round(across / 3) - 1) / 2) * 3;
          const on = hash(i * 8 + side, floor * 16 + n, 9) < light;
          const at = (v: number, h: number): Rgb => {
            const [u, w] = side ? [along + v, (wide / 2 + 0.08) * (side === 1 ? 1 : -1)] : [deep / 2 + 0.08, along + v];
            return [north(x) + u * c - w * s, low + floor * 3.1 + h, z + u * s + w * c];
          };
          out.quad(at(-0.6, 0.9), at(0.6, 0.9), at(0.6, 2.4), at(-0.6, 2.4), on ? LIT : PANE, [north(x), low, z]);
        }
      }
    }
  }
  for (let i = 0; i < things.length; i += 5) {
    const [kind, x, z, high, yaw] = things.slice(i, i + 5) as [number, number, number, number, number];
    const t = THINGS[kind]!;
    out.box(north(x), high - (kind === 0 ? 4 : 0), z, yaw, t.deep, t.wide, t.high + (kind === 0 ? 3 : 0), t.paint, kind === 2 || kind === 3 ? { high: kind === 2 ? 8 : 3, paint: ROOFS[2]! } : undefined);
    // Ausleger des Krans und Turm der Kirche
    if (kind === 1) out.box(north(x) + Math.cos(yaw) * 9, high + 22, z + Math.sin(yaw) * 9, yaw, 30, 2, 2, t.paint);
    if (kind === 2) out.box(north(x) + Math.cos(yaw) * 9, high, z + Math.sin(yaw) * 9, yaw, 6, 6, 24, t.paint, { high: 16, paint: ROOFS[2]! });
  }
  plan.boats.slice(0, Math.round(boats) * 3).forEach((x, i, all) => {
    if (i % 3) return;
    const [z, yaw] = [all[i + 1]!, all[i + 2]!];
    out.box(north(x), -0.5, z, yaw, 10, 3.4, 1.9, i % 2 ? [0.12, 0.25, 0.42] : [0.68, 0.14, 0.1]);
    out.box(north(x) - Math.cos(yaw) * 2, 1.4, z - Math.sin(yaw) * 2, yaw, 3, 2.4, 2, [0.93, 0.92, 0.88]);
  });
  return out.done();
}

export interface Woods {
  density: number;
  amount: number;
  size: number;
  /** Gras bis so viele m vom Schiff. */
  grass: number;
  /** 0 Sommer, 1 voller Herbst. */
  autumn: number;
}

const mix = (a: Rgb, b: Rgb, t: number): Rgb => [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t];

/** Boden, Bäume und Gras. Auf den Feldern der Häuser wächst nichts. */
export function landMesh(plan: TownPlan | undefined, woods: Woods): Float32Array<ArrayBuffer> {
  const out = new Mesh();
  const taken = new Set<string>();
  const cell = (x: number, z: number) => `${Math.floor(x / 9)},${Math.floor(z / 9)}`;
  if (plan) {
    for (let i = 0; i < plan.houses.length; i += 7) for (const dx of [-9, 0, 9]) for (const dz of [-9, 0, 9]) taken.add(cell(plan.houses[i]! + dx, plan.houses[i + 1]! + dz));
    for (let i = 0; i < plan.things.length; i += 5) for (const dx of [-18, -9, 0, 9, 18]) for (const dz of [-18, -9, 0, 9, 18]) taken.add(cell(plan.things[i + 1]! + dx, plan.things[i + 2]! + dz));
  }
  // Boden: Reihen landeinwärts, nach hinten breiter und gröber
  const rows = [-50, -25, -8, 0, 8, 16, 26, 40, 60, 90, 130, 180, 240, 320, 420, 540, 680, 840, 1020, 1220, 1450, 1700, 2000, 2400];
  const columns = 110;
  const point = (r: number, c: number) => {
    const d = rows[r]!;
    const along = ((c / columns) * 2 - 1) * (d + 90 + OFFSHORE) * 1.6;
    const inland = d + 90 * Math.sin(along / 600);
    const y = heightAt(inland, along);
    const slope = [heightAt(inland + 6, along) - heightAt(inland - 6, along), heightAt(inland, along + 6) - heightAt(inland, along - 6)] as const;
    const l = Math.hypot(slope[0], 12, slope[1]);
    const patch = noise(inland / 45, along / 45, 8);
    const meadow = mix([0.3, 0.36, 0.17], [0.42, 0.43, 0.24], patch);
    const paint = mix([0.66, 0.6, 0.46], meadow, smooth(9, 26, d));
    return { p: [north(inland), y, along] as const, n: [-slope[0] / l, 12 / l, -slope[1] / l] as const, paint };
  };
  for (let r = 0; r + 1 < rows.length; r++) {
    for (let c = 0; c < columns; c++) {
      const corners = [point(r, c), point(r + 1, c), point(r + 1, c + 1), point(r, c + 1)];
      for (const i of [0, 1, 2, 0, 2, 3]) {
        const { p, n, paint } = corners[i]!;
        out.vertex(...p, ...n, paint);
      }
    }
  }
  // Pflanzen: ein Raster, in jedem Feld entscheidet eine feste Zufallszahl. Nah einzelne Bäume, dahinter größere Kronen
  const root = 1 / Math.sqrt(woods.density);
  const plant = (from: number, to: number, step: number, wide: number, seed: number, grow: (x: number, z: number, y: number, r: number, look: number) => void, chance: (d: number, x: number, z: number) => number) => {
    const reach = (to + 90 + OFFSHORE) * 1.1;
    for (let i = Math.floor((from - 90) / step); i * step < to + 90; i++) {
      for (let j = Math.floor(-reach / step); j * step < reach; j++) {
        const x = (i + 0.08 + 0.84 * hash(i, j, seed)) * step;
        const z = (j + 0.08 + 0.84 * hash(i, j, seed + 1)) * step;
        const d = shoreOf(x, z);
        if (d < from || d >= to || Math.abs(z) > (x + OFFSHORE) * 1.05 + wide || taken.has(cell(x, z))) continue;
        if (hash(i, j, seed + 2) < chance(d, x, z)) grow(x, z, heightAt(x, z), hash(i, j, seed + 3), hash(i, j, seed + 4));
      }
    }
  };
  const wooded = (d: number, x: number, z: number) => {
    const grove = noise(x / 210, z / 210, 77) * 0.7 + noise(x / 90, z / 90, 78) * 0.3;
    const closed = smooth(0.2, 0.55, 0.12 + 0.3 * smooth(120, 700, d) + (grove - 0.5) * 0.9 + Math.max(0, woods.amount - 1) * 0.4) * 0.8;
    return Math.max(closed, 0.1 * smooth(0.35, 0.7, grove)) * smooth(9, 40, d) * limit(woods.amount);
  };
  const tree = (scale: number) => (x: number, z: number, y: number, r: number, look: number) => {
    const high = (7 + 6 * r) * woods.size * scale ** 0.6;
    const wide = (look < 0.3 ? 2.1 : 3.4) * woods.size * scale;
    const [X, turn] = [north(x), look * TAU];
    const corner = (k: number, h: number, w: number): Rgb => [X + Math.cos(turn + (k * TAU) / 5) * w, y + h, z + Math.sin(turn + (k * TAU) / 5) * w];
    // Nadelbäume bleiben grün
    const conifer = look < 0.3;
    const green: Rgb = conifer ? [0.1, 0.2, 0.12] : mix([0.17, 0.29, 0.1], [0.27, 0.36, 0.13], r);
    const paint = conifer ? green : mix(green, r < 0.4 ? [0.62, 0.27, 0.07] : r < 0.8 ? [0.66, 0.43, 0.1] : [0.5, 0.15, 0.07], woods.autumn);
    const middle: Rgb = [X, y + high * 0.5, z];
    const top: Rgb = [X, y + high, z];
    for (let k = 0; k < 5; k++) {
      if (conifer) out.face(corner(k, high * 0.12, wide), corner(k + 1, high * 0.12, wide), top, paint, middle);
      else {
        out.face(corner(k, high * 0.55, wide), corner(k + 1, high * 0.55, wide), top, paint, middle);
        out.face(corner(k, high * 0.55, wide), corner(k + 1, high * 0.55, wide), [X, y + high * 0.12, z], mix(paint, [0.05, 0.07, 0.04], 0.35), middle);
      }
    }
  };
  plant(0, 330, 7.2 * root, 40, 11, tree(1), wooded);
  plant(330, 900, 13 * root, 60, 21, tree(1.7), wooded);
  plant(900, 2000, 30 * root, 90, 31, tree(3.6), wooded);
  if (woods.grass > OFFSHORE) {
    plant(4, Math.min(420, woods.grass), 3.6 * root, 0, 13, (x, z, y, r, look) => {
      if (Math.hypot(x + OFFSHORE, z) > woods.grass) return;
      const [X, h, a] = [north(x), 0.8 + r, look * TAU];
      const paint = mix([0.36, 0.45, 0.16], [0.56, 0.55, 0.26], r);
      for (const turn of [a, a + 1.6]) out.face([X - Math.cos(turn), y, z - Math.sin(turn)], [X + Math.cos(turn), y, z + Math.sin(turn)], [X, y + h, z], paint);
    }, (d) => 0.62 * smooth(4, 16, d));
  }
  return out.done();
}

const kept = new Map<string, Float32Array<ArrayBuffer>>();
/** Baut dasselbe nicht noch einmal, solange nur Licht oder Wetter wechseln. */
export function remembered(key: string, make: () => Float32Array<ArrayBuffer>): Float32Array<ArrayBuffer> {
  const known = kept.get(key) ?? make();
  kept.delete(key);
  kept.set(key, known);
  if (kept.size > 10) kept.delete(kept.keys().next().value!);
  return known;
}
