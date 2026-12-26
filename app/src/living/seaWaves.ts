/**
 * Die großen Wellen, gerechnet wie `ComputeWaves` in plugin/BcsLivingWorld/Source/BcsLivingWorld/Public/LivingMath.h.
 * `seaWaves.fixture.json` hält beide Seiten zusammen: Der Test der App und der des Plugins vergleichen mit denselben Zahlen.
 */
export const TAU = Math.PI * 2;
export const limit = (v: number, low = 0, high = 1) => Math.min(high, Math.max(low, v));
export const mix = (a: number, b: number, t: number) => a + (b - a) * t;
export const smooth = (from: number, to: number, v: number) => {
  const t = limit((v - from) / (to - from));
  return t * t * (3 - 2 * t);
};

/** Länge und Höhe in cm wie im Plugin, Richtung im Bogenmaß von Norden nach Osten. */
export interface Wave {
  length: number;
  angle: number;
  amplitude: number;
}

const CANDIDATES = 90;
export const SLOTS = 32;
const SHORTEST = 1200;
const LONGEST = 45000;
const GRAVITY_CM = 980;

const MASK = (1n << 64n) - 1n;
function scramble(v: bigint): bigint {
  v ^= v >> 30n;
  v = (v * 0xbf58476d1ce4e5b9n) & MASK;
  v ^= v >> 27n;
  v = (v * 0x94d049bb133111ebn) & MASK;
  return v ^ (v >> 31n);
}
const hash = (x: number, y: number, seed: number) =>
  Number(scramble((BigInt(x) * 0x9e3779b97f4a7c15n + scramble((BigInt(y) + BigInt(seed) * 0x632be59bd9b4e019n) & MASK)) & MASK) >> 11n) / 9007199254740992;

const frequency = (length: number) => Math.sqrt((TAU / length) * GRAVITY_CM);

const FIXED = Array.from({ length: CANDIDATES }, (_, i) => {
  const length = SHORTEST * (LONGEST / SHORTEST) ** ((i + 0.5 + 0.6 * (hash(i, 7, 3) - 0.5)) / CANDIDATES);
  const w = frequency(length);
  return { length, w, angle: (i * 2.399963229728653) % TAU, step: ((w * Math.log(LONGEST / SHORTEST)) / CANDIDATES) * 0.5 };
});

function significantHeight(wind: number, fetchKm: number): number {
  const g = 9.81;
  const u = Math.max(wind, 0.1);
  return Math.min((0.21 * u * u) / g, (0.0016 * Math.sqrt((g * fetchKm * 1000) / (u * u)) * u * u) / g);
}

function peakFrequency(wind: number, fetchKm: number): number {
  const g = 9.81;
  const u = Math.max(wind, 0.5);
  return Math.max((0.877 * g) / u, 22 * Math.cbrt((g * g) / (u * Math.max(fetchKm, 0.05) * 1000)));
}

function energyShare(peak: number, from: number, to: number): number {
  const below = (w: number) => (w <= 0 ? 0 : Math.exp(-1.25 * (peak / w) ** 4));
  return below(to) - below(from);
}

function spread(angle: number, direction: number, power: number): number {
  const c = Math.cos(angle - direction);
  return c <= 0 ? 0 : c ** power;
}

export function computeWaves(wind: number, direction: number, fetchKm: number, swell: number, swellDirection: number, scale: number): Wave[] {
  const height = significantHeight(wind, fetchKm);
  const peak = peakFrequency(wind, fetchKm);
  const windShare = FIXED.map((f) => energyShare(peak, f.w - f.step, f.w + f.step) * spread(f.angle, direction, mix(6, 2.5, smooth(peak, peak * 2.5, f.w))));
  const swellShare = FIXED.map((f) => energyShare(0.56, f.w - f.step, f.w + f.step) * spread(f.angle, swellDirection, 14));
  const windSum = windShare.reduce((a, b) => a + b, 0);
  const swellSum = swellShare.reduce((a, b) => a + b, 0);
  const windEnergy = ((height * height) / 16) * energyShare(peak, frequency(LONGEST), frequency(SHORTEST));
  const swellEnergy = (swell * swell) / 16;
  const all = FIXED.map((f, i) => {
    const energy = (windSum > 0 ? (windEnergy * windShare[i]!) / windSum : 0) + (swellSum > 0 ? (swellEnergy * swellShare[i]!) / swellSum : 0);
    return { length: f.length, angle: f.angle, amplitude: Math.min(Math.sqrt(2 * energy) * 100 * scale, f.length * 0.02), seen: energy / f.length };
  }).sort((a, b) => b.seen - a.seen);
  const least = all[SLOTS]!.seen;
  const kept = all.slice(0, SLOTS).map((w) => ({ length: w.length, angle: w.angle, amplitude: w.amplitude * smooth(least, least * 1.8 + 1e-12, w.seen) }));
  const power = (list: { amplitude: number }[]) => list.reduce((s, w) => s + w.amplitude ** 2, 0);
  const left = power(kept);
  const missing = left > 0 ? Math.min(1.3, Math.sqrt(power(all) / left)) : 1;
  return kept.map((w) => ({ ...w, amplitude: Math.min(w.amplitude * missing, w.length * 0.022) }));
}

/** Mittlere Höhe des höchsten Drittels der Wellen in m. */
export const heightOf = (waves: Wave[]) => (4 * Math.sqrt(waves.reduce((s, w) => s + w.amplitude ** 2 / 2, 0))) / 100;

/** Wellen einer Vorschau in m: Richtung mal Wellenzahl, Höhe, Tempo. */
export interface Sea {
  waves: { x: number; y: number; amplitude: number; speed: number }[];
  wind: number;
  /** Wohin der Wind weht, Bogenmaß von Norden nach Osten. */
  direction: number;
  foam: number;
  height: number;
  /** So weit lehnen sich die Kämme vor, ohne dass sich die Fläche überschlägt. */
  chop: number;
}

export function makeSea(wind: number, direction: number, fetchKm: number, scale: number, foam: number): Sea {
  const raw = computeWaves(wind, direction, fetchKm, 1.1 * smooth(15, 220, fetchKm), 2.2, scale);
  const waves = raw.map((w) => {
    const k = TAU / (w.length / 100);
    return { x: Math.cos(w.angle) * k, y: Math.sin(w.angle) * k, amplitude: w.amplitude / 100, speed: Math.sqrt(9.8 * k) };
  });
  const slope = waves.reduce((s, w) => s + w.amplitude * Math.hypot(w.x, w.y), 0);
  return { waves, wind, direction, foam, height: heightOf(raw), chop: Math.min(1.15, 0.92 / Math.max(slope, 0.05)) };
}

export const levelAt = (sea: Sea, x: number, y: number, time: number) =>
  sea.waves.reduce((s, w) => s + w.amplitude * Math.cos(w.x * x + w.y * y - w.speed * time), 0);

/** Wohin das Schiff der Vorschau fährt: Nordnordost. */
export const COURSE = 0.35;

/** Lage eines 30 m langen Schiffs auf den Wellen: Höhe in m, Steigung längs und quer. */
export function rideOf(sea: Sea, time: number): { height: number; pitch: number; roll: number } {
  const c = Math.cos(COURSE);
  const s = Math.sin(COURSE);
  const at = (ahead: number, right: number) => levelAt(sea, c * ahead - s * right, s * ahead + c * right, time);
  const [bow, stern, right, left] = [at(11, 0), at(-11, 0), at(0, 3), at(0, -3)];
  return { height: (bow + stern + right + left) / 4, pitch: (bow - stern) / 22, roll: ((right - left) / 6) * 0.6 };
}
