import { describe, expect, it } from 'vitest';
import { bowCrest, bowPace, previewCrest } from './bowWave';
import { knots } from './shipWater';

describe('Bugwelle', () => {
  // Dieselben Zahlen prüft scripts/test/living-world.cpp
  it('ist bei 9,4 m Tiefgang und 10 Grad je Seite so hoch wie im Plugin', () => {
    const angle = (10 * Math.PI) / 180;
    expect(bowCrest(0, 9.4, angle)).toBe(0);
    expect(Math.abs(bowCrest(7.72, 9.4, angle) - 1.3)).toBeLessThan(0.2);
    expect(Math.abs(bowCrest(15.43, 9.4, angle) - 3.7)).toBeLessThan(0.4);
  });

  it('ist bei 35 kn so groß wie eine echte bei 25 kn und wächst danach nicht mehr', () => {
    expect(bowPace(knots(35))).toBeCloseTo(knots(25), 1);
    expect(previewCrest(knots(50))).toBeCloseTo(previewCrest(knots(35)), 2);
    expect(previewCrest(knots(25))).toBeLessThan(previewCrest(knots(35)));
  });

  it('steigt nie höher, als das Tempo das Wasser trägt', () => {
    for (const kn of [5, 10, 20, 30]) expect(previewCrest(knots(kn))).toBeLessThanOrEqual(knots(kn) ** 2 / 19.62 + 1e-9);
  });
});
