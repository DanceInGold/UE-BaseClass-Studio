import { readFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { describe, expect, it } from 'vitest';
import { geoToUnit, isCoverZone, isRandomZone, MapPack, randomZones, zoneContains, type SeaArea } from '@bcs/core';
import { regionInView, keepZone, isEditable, appendPoint, areasAt, clampView, copiesInView, crossesItself, fitView, nauticalMiles, tilesInView, toScreen, toUnit, unitBounds, zoomAt } from './worldMap';

const world = (name: string) => fileURLToPath(new URL(`../../world/${name}`, import.meta.url));
const size = { width: 800, height: 600 };
const areas = JSON.parse(readFileSync(world('sea-areas.json'), 'utf8')) as SeaArea[];

describe('Ausschnitt der Weltkarte', () => {
  it('rechnet hin und zurück', () => {
    const view = { u: 0.52, v: 0.31, world: 5000 };
    const [x, y] = toScreen(view, size, 0.5, 0.3);
    const [u, v] = toUnit(view, size, x, y);
    expect(u).toBeCloseTo(0.5, 12);
    expect(v).toBeCloseTo(0.3, 12);
  });

  it('lässt den Punkt unter dem Mauszeiger beim Vergrößern stehen', () => {
    const view = { u: 0.52, v: 0.31, world: 5000 };
    const before = toUnit(view, size, 100, 80);
    const after = toUnit(zoomAt(view, size, 100, 80, 2), size, 100, 80);
    expect(after[0]).toBeCloseTo(before[0], 12);
    expect(after[1]).toBeCloseTo(before[1], 12);
  });

  it('zeigt nie über den Nord- und Südrand hinaus und läuft nach Osten um', () => {
    const v = clampView({ u: 1.25, v: -3, world: 10 }, size);
    expect(v.world).toBe(800);
    expect(v.u).toBeCloseTo(0.25);
    expect(toUnit(v, size, 0, 0)[1]).toBeCloseTo(0);
  });

  it('nimmt an der Naht Kacheln von beiden Seiten', () => {
    const tiles = tilesInView({ u: 0, v: 0.5, world: 4096 }, size, 6);
    expect(tiles[0]!.stage).toBe(3);
    expect([...new Set(tiles.map((t) => t.wrapped))].sort()).toEqual([0, 7]);
    expect(tiles.length).toBeLessThanOrEqual(16);
    // Eine Fläche knapp östlich von 180° erscheint rechts der Mitte, obwohl sie am linken Rand der Welt liegt.
    expect(copiesInView({ u: 0.98, v: 0.5, world: 4096 }, size, 0.01, 0.02)).toEqual([1]);
  });

  it('zeigt eine Fläche ganz', () => {
    const northSea = areas.find((a) => a.id === 'north-sea')!;
    const b = unitBounds(northSea.polygons);
    const view = fitView(b, size);
    for (const [u, v] of [[b.west, b.north], [b.east, b.south]] as const) {
      const [x, y] = toScreen(view, size, u, v);
      expect(x).toBeGreaterThanOrEqual(0);
      expect(x).toBeLessThanOrEqual(size.width);
      expect(y).toBeGreaterThanOrEqual(0);
      expect(y).toBeLessThanOrEqual(size.height);
    }
  });
});

describe('Zonen zeichnen', () => {
  it('führt eine Zone über 180° auf dem kürzeren Weg weiter', () => {
    let points = appendPoint([], ...geoToUnit(179, -17));
    points = appendPoint(points, ...geoToUnit(-179, -17));
    points = appendPoint(points, ...geoToUnit(-179, -19));
    expect(points.map((p) => p[0])).toEqual([179, 181, 181]);
    points = appendPoint(points, ...geoToUnit(179, -19));
    expect(zoneContains([[points]], -179.5, -18)).toBe(true);
    expect(zoneContains([[points]], 0, -18)).toBe(false);
  });

  it('erkennt gekreuzte Seiten', () => {
    expect(crossesItself([[0, 0], [1, 0], [1, 1], [0, 1]])).toBe(false);
    expect(crossesItself([[0, 0], [1, 1], [1, 0], [0, 1]])).toBe(true);
  });

  it('misst echte Seemeilen', () => {
    // Eine Minute Breite ist eine Seemeile, eine Minute Länge bei 60° nur eine halbe.
    expect(nauticalMiles([8, 54], [8, 55])).toBeCloseTo(60, 1);
    expect(nauticalMiles([8, 60], [9, 60])).toBeCloseTo(30, 1);
  });
});

describe('Mitgelieferte Karte', () => {
  it('findet die Seegebiete an einer Stelle, das kleinste zuerst', () => {
    expect(areasAt(areas, [4, 56]).map((a) => a.nameDe)).toContain('Nordsee');
    expect(areasAt(areas, [-30, 40]).map((a) => a.nameDe)).toContain('Nordatlantik');
  });

  it('kennt Land und Wasser', () => {
    const pack = new MapPack(readFileSync(world('world-base.bcsmap')));
    expect(pack.isLand(...geoToUnit(10, 51))).toBe(true);
    expect(pack.isLand(...geoToUnit(4, 56))).toBe(false);
  });
});

describe('Zufallszonen in der App', () => {
  const pack = new MapPack(new Uint8Array(readFileSync(world('world-base.bcsmap'))));

  it('verteilt auf der echten Karte in der Nordsee, Mitte immer auf See', () => {
    const view = fitView(unitBounds(areas.find((a) => a.id === 'north-sea')!.polygons), size);
    const region = regionInView(view, size);
    const zones = randomZones([], { counts: { enemy: 3, friendly: 3, neutral: 3 }, region, radius: [0.04, 0.08], seed: 1, isLand: (u, v) => pack.isLand(u, v), nameOf: (s, n) => `${s} ${n}` });
    expect(zones).toHaveLength(9);
    for (const z of zones) {
      const b = unitBounds(z.polygons);
      expect(b.west).toBeGreaterThanOrEqual(region.west - 1e-6);
      expect(b.south).toBeLessThanOrEqual(region.south + 1e-6);
      expect(isEditable(z)).toBe(true);
      expect(keepZone(z).source).toBeUndefined();
    }
  });

  it('eine geänderte Zone der ganzen Karte bleibt stehen und endet weiter an der Küste', () => {
    const zone = { id: 'a', name: 'A', side: 'enemy' as const, source: 'random:cover', polygons: [[[[0, 0], [1, 0], [1, 1]]]] as [number, number][][][] };
    expect([isRandomZone(zone), isCoverZone(zone)]).toEqual([true, true]);
    expect([isRandomZone(keepZone(zone)), isCoverZone(keepZone(zone))]).toEqual([false, true]);
  });
});
