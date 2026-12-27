/**
 * Was das Schiff mit dem Wasser macht, gerechnet wie im Plugin: Bugwelle und Schaum nach LivingMath.h, das Wellenfeld nach wake.hlsl.
 * `shipWater.fixture.json` hält beide Seiten zusammen: Der Test der App und der des Plugins vergleichen mit denselben Zahlen.
 */
import { limit, mix, smooth, type Sea } from './seaWaves';

/** Schiff der Vorschau: 30 m lang, 8 m breit. */
export const HALF_LENGTH = 15;
export const HALF_WIDTH = 4;
const KNOT = 0.5144;
export const knots = (kn: number) => kn * KNOT;

/** So hoch drückt der Bug das Wasser in m. Tempo in m/s, Drehung in Bogenmaß pro Sekunde. */
export function bowPush(speed: number, halfWidth: number, halfLength: number, turn: number): number {
  const v = speed * 100;
  const straight = Math.min(170 * (Math.max(v, 0) / 1543) ** 1.2 * smooth(60, 300, v), halfWidth * 25, 200);
  return straight / (1 + (0.7 * Math.abs(turn) * halfLength * 100) / Math.max(v, 100)) / 100;
}

/** 0 bei ruhigem Meer bis 1 im Sturm: wie stark das Meer Schaum zerreißt. */
export const tearing = (waves: number, wind: number, rain: number) =>
  limit(0.65 * smooth(0.2, 4.5, waves) + 0.35 * smooth(4, 20, wind) + 0.1 * limit(rain));

/** Neuer Schaum und wie er altert, Längen in m. */
export interface FoamMaker {
  wideBow: number;
  wideStern: number;
  strength: number;
  share: number;
  loss: number;
  spread: number;
  tear: number;
}

export function hullFoam(speed: number, halfWidth: number, rough: number): FoamMaker {
  const fast = smooth(1.5, 14, speed);
  return { wideBow: halfWidth * mix(0.08, 0.2, fast), wideStern: halfWidth * mix(0.35, 1.2, fast), strength: smooth(1.2, 6, speed), share: 0.15, loss: 0.06, spread: 0.05 * speed, tear: mix(0.1, 0.35, rough) };
}

export function trailFoam(speed: number, halfWidth: number, time: number, rough: number): FoamMaker {
  return { wideBow: halfWidth * 0.3, wideStern: halfWidth * 0.3, strength: smooth(1.2, 7, speed), share: mix(0.05, 0.09, rough), loss: (0.45 / Math.max(time, 1)) * mix(1, 1.5, rough), spread: 0.06 * speed, tear: mix(0.6, 1, rough) };
}

/** Halbe Breite des Rumpfs am Wasser, x zum Bug. */
export const hullWidth = (x: number) => (Math.abs(x) > HALF_LENGTH ? 0 : HALF_WIDTH * (x < 5 ? 1 : Math.sqrt(Math.max(0, 1 - ((x - 5) / 10) ** 2))));

/** Wellenfeld um das Schiff bei gerader Fahrt: Höhe in m, Zeile quer, Spalte längs zum Bug hin. */
export interface Wake {
  size: number;
  /** Kante einer Zelle in m. */
  cell: number;
  /** So viele Zellen liegt das Schiff hinter dem Anfang des Felds. */
  ship: number;
  height: Float32Array;
  high: number;
  deep: number;
}

const SIDE = 220;

/** Lässt das Schiff `seconds` lang geradeaus fahren. Danach ändert sich das Bild um das Schiff kaum noch. */
export function makeWake(speed: number, size = 176, seconds = 26): Wake {
  const cell = SIDE / size;
  const ship = size * 0.74;
  const empty: Wake = { size, cell, ship, height: new Float32Array(size * size), high: 0, deep: 0 };
  const push = bowPush(speed, HALF_WIDTH, HALF_LENGTH, 0);
  if (push < 0.001) return empty;
  const step = 1 / 45;
  const waves = Math.min(limit(speed * 0.334, 1.5, 8) / cell, 0.8 / step);
  const beat = Math.min(step * 60, 1);
  let height = new Float32Array(size * size);
  let rate = new Float32Array(size * size);
  let nextHeight = new Float32Array(size * size);
  let nextRate = new Float32Array(size * size);
  // Wie viel Wasser der Rumpf an einer Stelle verdrängt, vom Schiff aus gesehen
  const under = (x: number, y: number) => {
    const across = Math.abs(y) - hullWidth(limit(x, -HALF_LENGTH, HALF_LENGTH));
    const along = Math.abs(x) - HALF_LENGTH;
    return limit(0.5 - Math.max(across, along) / (cell * 2.5)) * mix(0.1, 1, smooth(-1, 0.8, x / HALF_LENGTH));
  };
  let rest = 0;
  for (let i = 0; i < seconds / step; i++) {
    const before = rest;
    rest += (speed * step) / cell;
    // Das Feld rückt in ganzen Zellen nach, der Rest steckt in der Lage des Schiffs
    const shift = rest >= 1 ? 1 : 0;
    const from = before - shift;
    rest -= shift;
    for (let r = 5; r < size - 5; r++) {
      const y = (r + 0.5 - size / 2) * cell;
      const near = Math.abs(y) < HALF_WIDTH + cell * 3;
      const rim = Math.min(r, size - 1 - r) / 24;
      for (let c = 5; c < size - 6; c++) {
        const at = r * size + c + shift;
        const h = height[at]!;
        const v = rate[at]!;
        const close = height[at - 1]! + height[at + 1]! + height[at - size]! + height[at + size]! - 4 * h;
        const wide = height[at - 5]! + height[at + 5]! + height[at - 5 * size]! + height[at + 5 * size]! - 4 * h;
        const calm = rate[at - 1]! + rate[at + 1]! + rate[at - size]! + rate[at + size]! - 4 * v;
        const fast = (v + step * waves * waves * (0.4 * close + (0.6 * wide) / 25) + 0.02 * beat * calm) * (1 - 0.1 * step);
        const x = (c + 0.5 - ship) * cell;
        const taken = near && Math.abs(x) < HALF_LENGTH + cell * 4 ? (under(x - rest * cell, y) - under(x - from * cell, y)) * push : 0;
        const edge = 1 - 0.1 * beat * (1 - limit(Math.min(rim, c / 24, (size - 1 - c) / 24)));
        nextRate[r * size + c] = fast * edge;
        nextHeight[r * size + c] = ((h + taken) * (1 - 0.02 * step) + step * fast) * edge;
      }
    }
    [height, nextHeight] = [nextHeight, height];
    [rate, nextRate] = [nextRate, rate];
  }
  let high = 0;
  let deep = 0;
  for (let r = 0; r < size; r++) {
    for (let c = 0; c < size; c++) {
      const x = (c + 0.5 - ship) * cell;
      const y = (r + 0.5 - size / 2) * cell;
      if (Math.abs(x) < HALF_LENGTH && Math.abs(y) < hullWidth(x)) continue;
      high = Math.max(high, height[r * size + c]!);
      deep = Math.min(deep, height[r * size + c]!);
    }
  }
  return { size, cell, ship, height, high, deep };
}

const kept = new Map<number, Wake>();
/** Dasselbe Tempo wird nur einmal gerechnet. */
export function wakeOf(speed: number): Wake {
  let wake = kept.get(speed);
  if (!wake) kept.set(speed, (wake = makeWake(speed)));
  return wake;
}

/** Höhe des Wassers in m neben dem Rumpf und in gerader Linie davor und dahinter, `x` zum Bug, mit den eingestellten Kämmen und Tälern. */
export function besideHull(water: ShipWater, x: number): number {
  const { size, cell, ship, height } = water.wake;
  const at = limit(x / cell + ship - 0.5, 0, size - 2);
  const row = Math.floor((HALF_WIDTH + 0.7) / cell + size / 2);
  const c = Math.floor(at);
  const h = mix(height[row * size + c]!, height[row * size + c + 1]!, at - c);
  return h * (h > 0 ? water.rise : water.depth);
}

/** Dasselbe Meer, vom fahrenden Schiff aus gesehen: Die Wellen kommen schneller entgegen. */
export const underway = (sea: Sea, speed: number, course: number): Sea => ({
  ...sea,
  waves: sea.waves.map((w) => ({ ...w, speed: w.speed - (w.x * Math.cos(course) + w.y * Math.sin(course)) * speed })),
});

/** Alles, was die Vorschau für das Schiff im Wasser zeichnet. */
export interface ShipWater {
  speed: number;
  wake: Wake;
  rise: number;
  depth: number;
  hull: FoamMaker;
  hullAmount: number;
  trail: FoamMaker;
  trailAmount: number;
  rough: number;
}

export function makeShipWater(speed: number, rough: number, v: { rise: number; depth: number; hullAmount: number; trailAmount: number; trailTime: number; tearing: number }): ShipWater {
  const torn = limit(rough * v.tearing);
  return { speed, wake: wakeOf(speed), rise: v.rise, depth: v.depth, hull: hullFoam(speed, HALF_WIDTH, torn), hullAmount: v.hullAmount, trail: trailFoam(speed, HALF_WIDTH, v.trailTime, torn), trailAmount: v.trailAmount, rough: torn };
}

/** So viele Sekunden ist die Spur zu sehen, wie im Test des Plugins: bis noch ein Viertel ihrer Dichte übrig ist. */
export function trailLasts(maker: FoamMaker): number {
  let dense = 1;
  let time = 0;
  while (dense > 0.25 && time < 2000) {
    dense = Math.min(dense, mix(0.55, dense, Math.exp(-maker.share * 0.1))) - maker.loss * 0.1;
    time += 0.1;
  }
  return time;
}
