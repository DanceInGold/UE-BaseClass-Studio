import { describe, expect, it } from 'vitest';
import known from './seaWaves.fixture.json';
import { activeHints, defaultsOf, SEA } from './settings';
import { computeWaves, heightOf, makeSea, smooth } from './seaWaves';

const setting = (id: string) => SEA.settings.find((s) => s.id === id)!;

describe('Vorschau des Meers', () => {
  it('rechnet dieselben Wellen wie das Plugin', () => {
    for (const k of known) {
      const waves = computeWaves(k.wind, 1.309, k.fetch, 1.1 * smooth(15, 220, k.fetch), 2.2, k.scale);
      expect(heightOf(waves)).toBeCloseTo(k.height, 3);
      expect(waves[0]!.length).toBeCloseTo(k.length, 3);
      expect(waves[0]!.amplitude).toBeCloseTo(k.amplitude, 3);
    }
  });

  it('wird mit Wind und Wellenhöhe rauer und ohne Wellenhöhe glatt', () => {
    expect(makeSea(25, 1, 300, 1, 0).height).toBeGreaterThan(makeSea(8, 1, 300, 1, 0).height);
    expect(makeSea(8, 1, 300, 2, 0).height).toBeGreaterThan(makeSea(8, 1, 300, 1, 0).height);
    expect(makeSea(25, 1, 300, 0, 0).height).toBe(0);
  });

  it('sagt nur dann, dass ein Wert nicht wirkt, wenn es stimmt', () => {
    const values = defaultsOf(SEA);
    expect(activeHints(setting('FoamAmount'), values, { Wind: 3 })).toHaveLength(1);
    expect(activeHints(setting('FoamAmount'), values, { Wind: 9 })).toHaveLength(0);
    expect(activeHints(setting('OwnWindSpeed'), values, {})).toHaveLength(1);
    expect(activeHints(setting('OwnWindSpeed'), { ...values, bWindFromWeather: false }, {})).toHaveLength(0);
  });
});
