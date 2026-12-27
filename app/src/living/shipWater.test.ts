import { describe, expect, it } from 'vitest';
import known from './shipWater.fixture.json';
import { SHIP_WATER } from './settings';
import { bowPush, hullFoam, knots, makeWake, trailFoam, trailLasts, type FoamMaker } from './shipWater';

const numbers = (f: FoamMaker) => [f.wideBow * 100, f.wideStern * 100, f.strength, f.share, f.loss, f.spread * 100, f.tear];

describe('Vorschau des Schiffs im Wasser', () => {
  it('rechnet Bugwelle und Schaum wie das Plugin', () => {
    for (const k of known) {
      const speed = k.speed / 100;
      expect(bowPush(speed, 4, 15, k.turn) * 100).toBeCloseTo(k.push, 3);
      numbers(hullFoam(speed, 4, k.rough)).forEach((n, i) => expect(n).toBeCloseTo(k.hull[i]!, 3));
      numbers(trailFoam(speed, 4, 80, k.rough)).forEach((n, i) => expect(n).toBeCloseTo(k.trail[i]!, 3));
    }
  });

  it('macht im Stand keine Wellen und mit mehr Fahrt höhere, auf beiden Seiten gleich', () => {
    expect(makeWake(0).high).toBe(0);
    const slow = makeWake(knots(10), 88, 14);
    const fast = makeWake(knots(20), 88, 14);
    expect(slow.high).toBeGreaterThan(0.02);
    expect(fast.high).toBeGreaterThan(slow.high * 1.5);
    expect(fast.high).toBeLessThan(2);
    for (let r = 0; r < 44; r++) for (let c = 0; c < 88; c++) expect(fast.height[r * 88 + c]).toBeCloseTo(fast.height[(87 - r) * 88 + c]!, 4);
  });

  it('zeigt die Spur etwa so lange wie eingestellt', () => {
    for (const time of [20, 80, 200]) expect(trailLasts(trailFoam(8, 4, time, 0)) / time).toBeGreaterThan(0.7);
    for (const time of [20, 80, 200]) expect(trailLasts(trailFoam(8, 4, time, 0)) / time).toBeLessThan(1.5);
  });

  it('erklärt jeden Wert mit Bildern oder sagt, warum es keine gibt', () => {
    for (const s of SHIP_WATER.settings) if (s.type === 'number') expect(Boolean(s.looks) || Boolean(s.unseen), s.id).toBe(true);
  });
});
