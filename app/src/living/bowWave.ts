/** Höhe des Wasserbands am Bug, gerechnet wie BowWave in LivingBow.h. Längen in m, Tempo in m/s, Winkel je Seite im Bogenmaß. */
import { HALF_LENGTH, HALF_WIDTH, hullWidth } from './shipWater';
import { limit } from './seaWaves';

const G = 9.81;

export function bowCrest(speed: number, draft: number, angle: number): number {
  const lift = (Math.max(speed, 0) ** 2) / G;
  const froude = Math.max(speed, 0) / Math.sqrt(G * Math.max(draft, 0.2));
  const lean = limit(angle, 0.03, 0.75);
  return Math.min(((2.2 * Math.tan(lean)) / Math.cos(lean) / (1 + froude)) * lift, lift / 2);
}

/** Tempo, mit dem die Welle gezeichnet wird, wie BowPace in LivingBow.h: bei 35 kn so groß wie eine echte bei 25 kn, darüber wächst sie nicht mehr. */
export function bowPace(speed: number): number {
  return (limit(speed, 0, 35 * 0.51444) * 25) / 35;
}

/** Dasselbe für das Schiff der Vorschau in ruhigem Wasser, Winkel und Tiefgang wie in BcsLivingBowWave.cpp. */
export function previewCrest(speed: number): number {
  const behind = limit(HALF_LENGTH * 0.2, 0.8, 15);
  const slopes = [0.7, 1, 1.3].map((share) => hullWidth(HALF_LENGTH - behind * share) / (behind * share));
  const angle = limit(Math.atan(slopes.reduce((a, b) => a + b, 0) / slopes.length), 0.08, 0.6);
  return bowCrest(bowPace(speed), HALF_WIDTH * 0.8, angle);
}
