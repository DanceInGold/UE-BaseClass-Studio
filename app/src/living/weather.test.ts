import { describe, expect, it } from 'vitest';
import { gradingOf, makeAir, mistOf, PLAIN_AIR, sightOf } from './air';
import { AIR, SKY, WEATHER } from './settings';
import { computeSky, KINDS, scaleWeather, skyAtHour, type Kind } from './weather';
import known from './weather.fixture.json';

describe('Vorschau von Himmel, Wetter und Luft', () => {
  it('rechnet Sonne, Mond und Wetter wie das Plugin', () => {
    for (const k of known as { day?: number; latitude?: number; sky?: number[]; kind?: Kind; clouds?: number; weather?: number[] }[]) {
      if (k.sky) {
        const s = computeSky(1767268800 + k.day! * 86400 + k.latitude! * 1000, k.latitude!, 10);
        [s.sunHeight, s.moonHeight, s.moonLight, s.solarHour, s.sun[0], s.sun[2]].forEach((n, i) => expect(n).toBeCloseTo(k.sky![i]!, 3));
      } else {
        const w = scaleWeather(KINDS[k.kind!], { clouds: k.clouds!, rain: 0.5, fog: 0.5, wind: 2, thunder: 3 });
        [w.clouds, w.kind, w.rain, w.snow, w.fog, w.haze, w.thunder, w.wind].forEach((n, i) => expect(n).toBeCloseTo(k.weather![i]!, 3));
      }
    }
  });

  it('trifft die eingestellte Uhrzeit', () => {
    for (const hour of [0, 6, 12, 23.5]) expect(skyAtHour(121, hour, 54).solarHour).toBeCloseTo(hour, 1);
    expect(skyAtHour(172, 12, 54).sunHeight).toBeCloseTo(59.4, 0);
  });

  it('wird mit jedem Wert so anders, wie der Text es sagt', () => {
    const noon = skyAtHour(121, 12, 54);
    const night = skyAtHour(121, 0, 54);
    const light = (nightLight: number) => makeAir(night, KINDS.Clear, { ...PLAIN_AIR, nightLight }).fill[1];
    expect(light(4)).toBeGreaterThan(light(1) * 1.5);
    expect(light(1)).toBeGreaterThan(light(0.3) * 1.3);
    expect(sightOf(noon, KINDS.Rain, 2).haze).toBeCloseTo(sightOf(noon, KINDS.Rain, 1).haze * 2, 6);
    expect(sightOf(noon, KINDS.Fog, 1).fog).toBeCloseTo(0.17, 6);
    expect(sightOf(noon, KINDS.Clear, 1).fog).toBe(Infinity);
    expect(mistOf(noon, KINDS.Clear)).toBeLessThan(0.03);
    expect(mistOf(skyAtHour(121, 5, 54), KINDS.Clear)).toBeGreaterThan(0.5);
    expect(gradingOf(noon, KINDS.Storm).saturation).toBeLessThan(0.6);
    expect(makeAir(noon, KINDS.Storm, { ...PLAIN_AIR, grading: 0 }).saturation).toBe(1);
  });

  it('erklärt jeden Wert mit Bildern oder sagt, warum es keine gibt', () => {
    for (const system of [SKY, WEATHER, AIR]) for (const s of system.settings) if (s.type === 'number') expect(Boolean(s.looks) || Boolean(s.unseen), s.id).toBe(true);
  });
});
