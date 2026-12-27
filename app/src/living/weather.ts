import { limit, smooth, TAU } from './seaWaves';

/**
 * Stand von Sonne und Mond und das Wetter, gerechnet wie `ComputeSky`, `PresetWeather` und `ScaleWeather` in
 * plugin/BcsLivingWorld/Source/BcsLivingWorld/Public/LivingMath.h. `weather.fixture.json` hält beide Seiten zusammen.
 */
export type Vec = [number, number, number];

const RAD = Math.PI / 180;
const wrap = (v: number, size: number) => v - Math.floor(v / size) * size;

/** Richtungen: Norden, oben, Osten. Höhen über dem Horizont in Grad. */
export interface SkyNow {
  sun: Vec;
  moon: Vec;
  sunHeight: number;
  moonHeight: number;
  /** 0 Neumond, 1 Vollmond. */
  moonLight: number;
  /** Stunden nach der Sonne, 12 ist Mittag. */
  solarHour: number;
}

export function computeSky(unixSeconds: number, latitude: number, longitude: number): SkyNow {
  const days = unixSeconds / 86400 + 2440587.5 - 2451545;
  const t = days / 36525;
  const s = (degrees: number) => Math.sin(wrap(degrees, 360) * RAD);
  const tilt = (23.439 - 0.0000004 * days) * RAD;
  const sidereal = wrap(280.46061837 + 360.98564736629 * days + longitude, 360) * RAD;
  const lat = latitude * RAD;
  const local = (right: number, declination: number): Vec => {
    const h = sidereal - right;
    return [
      Math.sin(declination) * Math.cos(lat) - Math.cos(declination) * Math.cos(h) * Math.sin(lat),
      Math.sin(declination) * Math.sin(lat) + Math.cos(declination) * Math.cos(h) * Math.cos(lat),
      -Math.cos(declination) * Math.sin(h),
    ];
  };
  const anomaly = 357.528 + 0.9856003 * days;
  const sunLongitude = wrap(280.46 + 0.9856474 * days + 1.915 * s(anomaly) + 0.02 * s(2 * anomaly), 360) * RAD;
  const sunRight = Math.atan2(Math.cos(tilt) * Math.sin(sunLongitude), Math.cos(sunLongitude));
  const sun = local(sunRight, Math.asin(Math.sin(tilt) * Math.sin(sunLongitude)));

  const moonLongitude = wrap(218.32 + 481267.881 * t + 6.29 * s(135 + 477198.87 * t) - 1.27 * s(259.3 - 413335.36 * t)
    + 0.66 * s(235.7 + 890534.22 * t) + 0.21 * s(269.9 + 954397.74 * t) - 0.19 * s(357.5 + 35999.05 * t) - 0.11 * s(186.5 + 966404.03 * t), 360) * RAD;
  const moonLatitude = (5.13 * s(93.3 + 483202.02 * t) + 0.28 * s(228.2 + 960400.89 * t) - 0.28 * s(318.3 + 6003.15 * t) - 0.17 * s(217.6 - 407332.21 * t)) * RAD;
  const [x, y, z] = [Math.cos(moonLatitude) * Math.cos(moonLongitude), Math.cos(moonLatitude) * Math.sin(moonLongitude), Math.sin(moonLatitude)];
  const moon = local(Math.atan2(Math.cos(tilt) * y - Math.sin(tilt) * z, x), Math.asin(Math.sin(tilt) * y + Math.cos(tilt) * z));
  return {
    sun, moon,
    sunHeight: Math.asin(limit(sun[1], -1, 1)) / RAD,
    moonHeight: Math.asin(limit(moon[1], -1, 1)) / RAD,
    moonLight: (1 - (sun[0] * moon[0] + sun[1] * moon[1] + sun[2] * moon[2])) / 2,
    solarHour: wrap(((sidereal - sunRight) * 24) / TAU + 12, 24),
  };
}

/** Himmel an einem Tag des Jahres 2026 zu einer Uhrzeit nach der Sonne, gerechnet wie `UBcsLivingSky::SetHour`. */
export function skyAtHour(day: number, hour: number, latitude: number): SkyNow {
  const noon = Date.UTC(2026, 0, 1, 12) / 1000 + (Math.floor(day) - 1) * 86400;
  const miss = wrap(hour - computeSky(noon, latitude, 10).solarHour + 36, 24) - 12;
  return computeSky(noon + miss * 3600, latitude, 10);
}

export interface Weather {
  /** 0 blauer Himmel, 1 geschlossen. */
  clouds: number;
  /** 0 flach, 0,5 Haufen, 1 Gewittertürme. */
  kind: number;
  rain: number;
  snow: number;
  fog: number;
  haze: number;
  thunder: number;
  /** m/s. */
  wind: number;
}

const kind = (clouds: number, form: number, haze: number, wind: number, more: Partial<Weather> = {}): Weather => ({ clouds, kind: form, haze, wind, rain: 0, snow: 0, fog: 0, thunder: 0, ...more });

/** Die festen Arten von `PresetWeather`, mit den Namen aus der Konsole. */
export const KINDS = {
  Clear: kind(0.04, 0.5, 0.05, 3.5),
  Fair: kind(0.34, 0.55, 0.1, 6.5),
  Cloudy: kind(0.62, 0.5, 0.15, 9),
  Overcast: kind(0.96, 0.08, 0.25, 8),
  Drizzle: kind(0.95, 0.12, 0.4, 7, { rain: 0.22, fog: 0.12 }),
  Rain: kind(0.98, 0.25, 0.4, 11, { rain: 0.7 }),
  Thunder: kind(0.86, 1, 0.3, 14, { rain: 0.9, thunder: 1 }),
  Storm: kind(1, 0.7, 0.35, 25, { rain: 1, thunder: 0.35 }),
  Fog: kind(0.5, 0.1, 0.4, 1.8, { fog: 1 }),
  Snow: kind(0.97, 0.15, 0.35, 6, { snow: 0.8 }),
  Dust: kind(0.15, 0.3, 1, 13),
};
export type Kind = keyof typeof KINDS;

export interface WeatherScale {
  clouds: number;
  rain: number;
  wind: number;
  fog: number;
  thunder: number;
}

export function scaleWeather(now: Weather, scale: WeatherScale): Weather {
  const clouds = limit(now.clouds + scale.clouds);
  // Ohne Wolken fällt auch kein Regen
  const cover = scale.clouds < 0 ? smooth(0.25, 0.6, clouds) : 1;
  return {
    ...now, clouds,
    rain: limit(now.rain * scale.rain * cover),
    snow: limit(now.snow * scale.rain * cover),
    thunder: limit(now.thunder * scale.thunder * cover),
    fog: limit(now.fog * scale.fog),
    wind: Math.min(now.wind * scale.wind, 45),
  };
}
