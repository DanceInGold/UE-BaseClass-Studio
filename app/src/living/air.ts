import { limit, mix, smooth } from './seaWaves';
import type { SkyNow, Vec, Weather } from './weather';

/**
 * Licht, Sicht und Farben eines Augenblicks. Sichtweiten, Schwaden und Farbstimmung rechnen wie `BcsLivingAir.cpp`, die Farben von
 * Himmel und Wolken sind für die Vorschau geschätzt, denn die Atmosphäre und die volumetrischen Wolken von Unreal gibt es hier nicht.
 */
export interface Air {
  sky: SkyNow;
  weather: Weather;
  /** Himmel am Horizont und oben. */
  low: Vec;
  high: Vec;
  /** Schein um die Sonne am Horizont. */
  glow: Vec;
  /** Licht aus einer Richtung, also Sonne oder Mond, und Licht von überall. */
  toLight: Vec;
  direct: Vec;
  fill: Vec;
  /** Helle und dunkle Seite der Wolken. */
  cloudLight: Vec;
  cloudDark: Vec;
  /** 0 Tag, 1 Nacht mit Sternen. */
  night: number;
  gray: number;
  /** Sicht in km durch den weiten Dunst und durch den Nebel, der auf dem Wasser liegt. */
  hazeSight: number;
  fogSight: number;
  /** Menge der Schwaden und ihre Höhe in m. */
  mist: number;
  mistHigh: number;
  /** Farbstimmung: Faktor je Farbe samt Helligkeit, Sättigung, Kontrast. Schon mit der eingestellten Stärke. */
  gain: Vec;
  saturation: number;
  contrast: number;
  /** Eine Küste und Seezeichen zum Abschätzen der Sicht. */
  coast: boolean;
}

export interface AirValues {
  nightLight: number;
  sight: number;
  mist: number;
  grading: number;
  coast: boolean;
}

export const PLAIN_AIR: AirValues = { nightLight: 1, sight: 1, mist: 1, grading: 1, coast: false };

/** Was das Wetter allein an Schwaden bringt, daran hängt auch der Hinweis am Regler. */
export function mistOf(sky: SkyNow, w: Weather): number {
  const calm = 1 - smooth(3, 8, w.wind);
  const morning = smooth(-8, -1, sky.sunHeight) * (1 - smooth(6, 16, sky.sunHeight)) * (sky.solarHour < 12 ? 1 : 0.35);
  return Math.max(0.8 * w.fog, 0.9 * morning * calm, 0.45 * smooth(0.35, 1, w.rain), 0.6 * smooth(15, 24, w.wind));
}

/** Sichtweiten in km. Ohne Nebel ist die zweite unendlich. */
export function sightOf(sky: SkyNow, w: Weather, range: number): { haze: number; fog: number } {
  const haze = range * Math.min(mix(75, 14, w.haze), 60 / (1 + 7 * w.rain), 60 / (1 + 30 * w.snow));
  const morning = sky.sunHeight > -4 && sky.sunHeight < 12 ? 0.045 : 0;
  const amount = Math.max(w.fog, morning * (1 - smooth(4, 9, w.wind)));
  return { haze, fog: amount > 0.01 ? (range * 0.17) / Math.max(amount * amount, 0.0001) : Infinity };
}

/** Farbstimmung an der Atlantikküste. `warm` in Kelvin gegenüber neutralem Licht, `light` in Blendenstufen gegenüber der Kamera ohne Farbstimmung. */
export function gradingOf(sky: SkyNow, w: Weather): { warm: number; saturation: number; contrast: number; light: number } {
  const h = sky.sunHeight;
  const gray = smooth(0.55, 1, w.clouds);
  const rough = smooth(12, 24, w.wind) * gray;
  const night = 1 - smooth(-10, -1, h);
  const golden = smooth(-6, 1, h) * (1 - smooth(4, 16, h)) * (1 - 0.7 * gray);
  const dust = smooth(0.5, 1, w.haze) * (1 - gray);
  const dusk = smooth(-10, -4, h) * (1 - smooth(-1, 3, h));
  return {
    warm: -120 * (1 - 0.6 * night) - 260 * gray - 200 * rough - 520 * night + 160 * golden + 500 * dust + 400 * w.thunder * (1 - night),
    saturation: 0.95 * (1 - 0.2 * gray) * (1 - 0.3 * rough) * (1 - 0.15 * w.thunder) * (1 - 0.2 * night) * (1 - 0.25 * dusk) * (1 - 0.14 * w.fog) * (1 + 0.03 * golden),
    contrast: (1 + 0.05 * rough) * (1 - 0.05 * w.fog),
    light: -1.2 * night - 0.15 * gray - 0.75 * rough - 0.25 * golden - 0.6 * w.fog * night - 0.3 * w.thunder * (1 - night),
  };
}

const blend = (a: Vec, b: Vec, t: number): Vec => [mix(a[0], b[0], t), mix(a[1], b[1], t), mix(a[2], b[2], t)];
const times = (a: Vec, f: number): Vec => [a[0] * f, a[1] * f, a[2] * f];
const plus = (a: Vec, b: Vec): Vec => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];

/** Himmel ohne Wolken bei verschiedenen Höhen der Sonne: am Horizont, oben, wie hell es insgesamt ist. */
const DAY: { height: number; low: Vec; high: Vec; bright: number }[] = [
  { height: -18, low: [0.035, 0.05, 0.085], high: [0.01, 0.017, 0.04], bright: 0.04 },
  { height: -8, low: [0.17, 0.25, 0.4], high: [0.03, 0.07, 0.17], bright: 0.16 },
  { height: -2, low: [0.5, 0.48, 0.52], high: [0.1, 0.18, 0.34], bright: 0.42 },
  { height: 5, low: [0.78, 0.74, 0.68], high: [0.19, 0.37, 0.58], bright: 0.76 },
  { height: 18, low: [0.74, 0.85, 0.9], high: [0.2, 0.44, 0.66], bright: 1 },
];

function daylight(height: number) {
  const at = DAY.findIndex((d) => d.height >= height);
  if (at <= 0) return at === 0 ? DAY[0]! : DAY.at(-1)!;
  const [a, b] = [DAY[at - 1]!, DAY[at]!];
  const t = (height - a.height) / (b.height - a.height);
  return { height, low: blend(a.low, b.low, t), high: blend(a.high, b.high, t), bright: mix(a.bright, b.bright, t) };
}

export function makeAir(sky: SkyNow, weather: Weather, values: AirValues = PLAIN_AIR): Air {
  const h = sky.sunHeight;
  const day = daylight(h);
  const gray = smooth(0.55, 1, weather.clouds);
  const heavy = Math.max(weather.thunder, 0.6 * weather.rain);
  const golden = smooth(-9, 0, h) * (1 - smooth(6, 20, h)) * (1 - gray);
  const cover = day.bright * (1 - 0.35 * heavy);
  let low = blend(day.low, times([0.6, 0.65, 0.67], cover), gray);
  const high = blend(blend(day.high, low, weather.haze * 0.35), times([0.36, 0.41, 0.45], cover), gray);
  low = blend(low, times([0.78, 0.68, 0.52], day.bright), smooth(0.5, 1, weather.haze) * (1 - gray));

  // Nachts leuchtet der Mond, und ohne Mond ein Rest von schräg oben. In Unreal ist das Verhältnis zur Sonne viel kleiner, dafür öffnet dort die Kamera die Blende
  const late = 1 - smooth(-12, -5, h);
  const moonlight = 0.011 * sky.moonLight ** 1.6 * smooth(-1, 8, sky.moonHeight);
  const least = 0.0055 * (1 - smooth(-14, -5, h));
  const moon = 0.44 * (Math.max(moonlight, least) / 0.0055) ** 0.6 * values.nightLight ** 0.6 * late;
  const sunny = smooth(-2, 8, h) * (1 - 0.94 * gray);
  const byMoon = moon > sunny * 0.5;
  const direct = byMoon ? times([0.62, 0.78, 1], moon) : times(blend([1, 0.62, 0.32], [1, 0.97, 0.9], smooth(0, 16, h)), 0.52 * sunny);
  const fill = plus(times(blend([1, 1, 1], [0.92, 0.98, 1.06], gray), 0.62 * mix(day.bright, cover, gray)), times([0.6, 0.76, 1], moon * 0.55));

  const sight = sightOf(sky, weather, values.sight);
  const grade = gradingOf(sky, weather);
  const strong = values.grading;
  const light = 2 ** (grade.light * 0.5 * strong);
  const warm = (grade.warm * strong) / 1000;
  return {
    sky, weather,
    low: plus(low, times([0.07, 0.1, 0.16], moon)),
    high: plus(high, times([0.035, 0.055, 0.11], moon)),
    glow: times([1, 0.5, 0.18], golden * 0.85),
    toLight: byMoon ? (moonlight > least ? sky.moon : [0.35, 0.82, 0.45]) : sky.sun,
    direct, fill,
    cloudLight: plus(times(blend(blend([1, 0.99, 0.97], [1, 0.7, 0.5], golden), [0.68, 0.72, 0.75], gray), mix(day.bright, cover, gray)), times([0.5, 0.6, 0.8], moon * 0.35)),
    cloudDark: plus(times(blend(blend([0.62, 0.68, 0.75], [0.5, 0.42, 0.48], golden), [0.4, 0.45, 0.49], gray), mix(day.bright, cover, gray)), times([0.4, 0.5, 0.75], moon * 0.15)),
    night: 1 - smooth(-15, -5, h),
    gray,
    hazeSight: sight.haze,
    fogSight: sight.fog,
    mist: values.mist * mistOf(sky, weather),
    mistHigh: mix(4.2, 9, Math.max(weather.fog, smooth(10, 24, weather.wind))),
    gain: [limit(1 + 0.16 * warm, 0.5, 1.5) * light, light, limit(1 - 0.24 * warm, 0.5, 1.5) * light],
    saturation: mix(1, grade.saturation, strong),
    contrast: mix(1, grade.contrast, strong),
    coast: values.coast,
  };
}
