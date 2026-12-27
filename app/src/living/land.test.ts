import { describe, expect, it } from 'vitest';
import { animalMesh, podSize, visits } from './animals';
import { awake, landMesh, PEOPLE, PLANS, planFor, townLength, townMesh, type Woods } from './land';
import { makeSea } from './seaWaves';
import { ANIMALS, defaultsOf, FORESTS, TOWNS } from './settings';

const WOODS: Woods = { density: 1, amount: 1, size: 1, grass: 0, autumn: 0 };
const here = (birds: number, dolphins: number, whale = false) => animalMesh({ birds, dolphins, whale }, makeSea(8, 1, 30, 1, 0.1), 12).length;

describe('Orte der Vorschau', () => {
  it('mehr Einwohner, mehr Häuser und längeres Ufer', () => {
    PLANS.slice(1).forEach((p, i) => expect(p.count).toBeGreaterThan(PLANS[i]!.count));
    for (const p of PLANS) {
      expect(p.houses.length).toBe(p.count * 7);
      // Kein Haus steht weit außerhalb der Länge, die die App nennt
      for (let i = 0; i < p.houses.length; i += 7) expect(Math.abs(p.houses[i + 1]!)).toBeLessThan(townLength(PEOPLE * p.size) * 0.6);
    }
  });
  it('nimmt für jeden Wert die nächste Größe', () => {
    expect(planFor(0.3).size).toBe(0.3);
    expect(planFor(1.1).size).toBe(1);
    expect(planFor(3).size).toBe(3);
  });
  it('Fenster gehen spät am Abend aus, nie mehr als alle leuchten', () => {
    expect(awake(1, 20)).toBeCloseTo(0.62);
    expect(awake(1, 2)).toBeCloseTo(0.1);
    expect(awake(1.5, 20)).toBeLessThanOrEqual(1);
    expect(awake(0, 20)).toBe(0);
  });
  it('ohne Boote bleibt der Ort, nur kleiner', () => {
    expect(townMesh(PLANS[3]!, 0, 0).length).toBeLessThan(townMesh(PLANS[3]!, 0, 60).length);
  });
});

describe('Wald der Vorschau', () => {
  it('Dichte und Waldanteil ändern die Zahl der Bäume, die Größe nicht', () => {
    const usual = landMesh(undefined, WOODS).length;
    expect(landMesh(undefined, { ...WOODS, amount: 0 }).length).toBeLessThan(usual);
    expect(landMesh(undefined, { ...WOODS, amount: 2 }).length).toBeGreaterThan(usual);
    expect(landMesh(undefined, { ...WOODS, density: 2 }).length).toBeGreaterThan(usual);
    expect(landMesh(undefined, { ...WOODS, size: 1.5 }).length).toBe(usual);
  });
});

describe('Tiere der Vorschau', () => {
  it('Schwarm und Familie wachsen mit ihrem Wert', () => {
    expect(here(0, 1)).toBeLessThan(here(1, 1));
    expect(here(1, 1)).toBeLessThan(here(3, 1));
    expect(podSize(0.4)).toBeLessThan(podSize(2));
    expect(here(0, 1, true)).toBeGreaterThan(0);
  });
  it('öfter heißt mehr Besuche, und der Anteil der Wale stimmt an den Enden', () => {
    expect(visits(0.2, 0.35).length).toBeLessThan(visits(1, 0.35).length);
    expect(visits(1, 0.35).length).toBeLessThan(visits(5, 0.35).length);
    expect(visits(1, 0).some((v) => v.kind === 'whale')).toBe(false);
    expect(visits(1, 1).some((v) => v.kind === 'dolphins')).toBe(false);
  });
});

it('Standardwerte sind die aus den Beschreibungen', () => {
  expect(defaultsOf(TOWNS).TownRange).toBe(9);
  expect(defaultsOf(FORESTS).ForestRange).toBe(10);
  expect(defaultsOf(ANIMALS).bAnimalsVisit).toBe(true);
});
