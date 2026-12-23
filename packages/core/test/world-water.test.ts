import { readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import { beforeAll, describe, expect, it } from 'vitest';
import { coastBanks, decodeLandTile, encodeIndex, geoToUnit, MapPack, MAP_HEADER_SIZE, TILE_EXTENT, type MapEntry } from '../src/index.js';
import { buildParts, buildPyramid, joinParts, listParts, prepareRing, prepareWaterways, type BuildOptions, type BuiltPart, type Polygon, type WaterwayFile } from '../src/node.js';
import { ROOT } from './helpers.js';

const FOLDER = join(ROOT, 'world', 'waterways');
const files = readdirSync(FOLDER).map((f) => JSON.parse(readFileSync(join(FOLDER, f), 'utf8')) as WaterwayFile);
const box = (w: number, s: number, e: number, n: number): Polygon => [prepareRing([w, s, w, n, e, n, e, s, w, s])!];
const area = (w: number, s: number, e: number, n: number, stage: number) => {
  const [west, north] = geoToUnit(w, n);
  const [east, south] = geoToUnit(e, s);
  return { west, east, north, south, stage };
};

function pack(options: Omit<BuildOptions, 'write'>): MapPack {
  const blobs: Uint8Array[] = [];
  let at = MAP_HEADER_SIZE;
  const entries = buildPyramid({
    ...options,
    write: (b) => {
      blobs.push(b);
      at += b.length;
      return at - b.length;
    },
  });
  const { header, tail } = encodeIndex(entries, { name: 'Test', sources: [], worldStage: options.worldStage, regions: [] }, at);
  return new MapPack(Buffer.concat([header, ...blobs, tail]));
}
const isLand = (p: MapPack, lat: number, lon: number) => p.isLand(...geoToUnit(lon, lat));

describe('Wasserwege hinter der Küste', () => {
  // Ganz im Land, damit auch die Abkürzung für reines Inland sie nicht verschluckt. 9,84375° ist ein Kachelrand der Stufe 8
  const file: WaterwayFile = {
    format: 'bcs-waterways', version: 1, name: 'Test', source: { name: '', license: '', attribution: '' }, bounds: [9, 50, 11, 51],
    river: [[[[9.6, 50.5], [9.9, 50.5], [9.9, 50.55], [9.6, 50.55]], [[9.7, 50.52], [9.75, 50.52], [9.75, 50.53], [9.7, 50.53]]]],
    quay: [[[[9.89, 50.5], [10, 50.5], [10, 50.55], [9.89, 50.55]]]],
  };
  const land = [box(-20, 30, 40, 65)];
  const base = { coarse: land, fine: land, coarseStage: 7, worldStage: 7, detail: [area(9.5, 50.4, 10.1, 50.6, 12)] };
  const map = pack({ ...base, water: prepareWaterways([file]) });

  it('Fluss und Hafen sind Wasser, Inseln und Umland bleiben', () => {
    expect([[50.51, 9.65], [50.54, 9.84], [50.52, 9.895], [50.52, 9.95]].map(([a, b]) => isLand(map, a!, b!))).toEqual([false, false, false, false]);
    expect([[50.525, 9.72], [50.49, 9.8], [50.56, 9.95], [50.52, 10.01]].map(([a, b]) => isLand(map, a!, b!))).toEqual([true, true, true, true]);
    expect(isLand(pack(base), 50.52, 9.95)).toBe(true);
  });

  it('Küste ist nach Ufern sortiert, an der Kachelgrenze steht keine', () => {
    const kinds = new Set<number>();
    for (const e of map.allEntries().filter((x) => x.stage > 7 && x.size)) {
      const t = map.tile(e)!;
      const banks = coastBanks(t);
      // Hier gibt es kein Meer
      expect(banks.includes(0)).toBe(false);
      expect([...banks].filter((b) => b === 255)).toHaveLength(2);
      banks.forEach((b, i) => {
        if (b === 255) return;
        kinds.add(b);
        const [p, q] = [t.coast[i * 2]! * 2, t.coast[i * 2 + 1]! * 2];
        for (const k of [0, 1]) for (const edge of [0, TILE_EXTENT]) expect(t.points[p + k] === edge && t.points[q + k] === edge).toBe(false);
      });
    }
    expect([...kinds].sort()).toEqual([1, 2]);
  });

  it('Meeresküste ohne Fluss hat keine Trenner, ältere Karten lesen sich gleich', () => {
    const sea = pack({ ...base, fine: [box(9.7, 50.45, 40, 65)] });
    for (const e of sea.allEntries().filter((x) => x.stage > 7 && x.size)) expect(coastBanks(decodeLandTile(sea.blob(e))!).every((b) => b === 0)).toBe(true);
  });

  it('in Teilen gebaut ist es dieselbe Karte', () => {
    const content = (build: (write: BuildOptions['write']) => MapEntry[]) => {
      const blobs: Uint8Array[] = [];
      return build((b) => blobs.push(b) - 1).map((e) => [e.stage, e.column, e.row, e.own, e.children.join(''), e.size ? Buffer.from(blobs[e.offset]!).toString('base64') : ''].join(' ')).sort();
    };
    const options = { ...base, water: prepareWaterways([file]) };
    const whole = content((write) => buildPyramid({ ...options, write }));
    const parts = content((write) => {
      const built: BuiltPart[] = [];
      for (const p of listParts(options).reverse()) buildParts({ ...options, hasFine: true, write }, [p], (b) => built.push(b));
      return joinParts({ ...options, hasFine: true, write }, built);
    });
    expect(parts).toEqual(whole);
  });
});

describe('Hamburg', () => {
  let map: MapPack;
  beforeAll(() => {
    // Nur Land, damit der Test ohne Küstendaten auskommt: Alles Wasser stammt aus world/waterways
    const land = [box(5, 50, 15, 57)];
    map = pack({ coarse: land, fine: land, coarseStage: 7, worldStage: 7, detail: [area(9.2, 53.42, 10.13, 53.9, 15)], water: prepareWaterways(files) });
  });

  const PLACES: [string, number, number][] = [
    ['Landungsbrücken', 53.5445, 9.967], ['Waltershofer Hafen', 53.535, 9.905], ['Köhlbrand', 53.52, 9.939], ['Norderelbe an den Elbbrücken', 53.534, 10.0195], ['Süderelbe bei Harburg', 53.4755, 9.9845],
  ];

  it('Hafen und Alster sind Wasser, die Stadt ist Land', () => {
    for (const [name, lat, lon] of PLACES) expect(isLand(map, lat, lon), name).toBe(false);
    expect(isLand(map, 53.568, 10.006), 'Außenalster').toBe(false);
    for (const [name, lat, lon] of [['Michel', 53.5484, 9.9788], ['Rathaus', 53.5503, 9.9925], ['Finkenwerder', 53.53, 9.87], ['Altona', 53.555, 9.935]] as const) expect(isLand(map, lat, lon), name).toBe(true);
  });

  it('von der Mündung führt ein Weg mit 60 m Wasser ringsum in den Hafen', () => {
    const step = 60 / 40075264 / Math.cos((53.6 * Math.PI) / 180);
    const cell = (lat: number, lon: number) => geoToUnit(lon, lat).map((v) => Math.round(v / step)) as [number, number];
    const known = new Map<number, boolean>();
    const water = (x: number, y: number) => {
      const key = x * 1e7 + y;
      let w = known.get(key);
      if (w === undefined) known.set(key, (w = !map.isLand(x * step, y * step)));
      return w;
    };
    const free = (x: number, y: number) => water(x, y) && water(x + 1, y) && water(x - 1, y) && water(x, y + 1) && water(x, y - 1);
    const queue = [cell(53.835, 9.34)];
    const seen = new Set<string>([queue[0]!.join()]);
    expect(free(...queue[0]!), 'Mündung').toBe(true);
    while (queue.length) {
      const [x, y] = queue.pop()!;
      for (const next of [[x + 1, y], [x - 1, y], [x, y + 1], [x, y - 1]] as [number, number][]) {
        if (seen.has(next.join()) || !free(...next)) continue;
        seen.add(next.join());
        queue.push(next);
      }
    }
    expect(PLACES.filter(([, lat, lon]) => !seen.has(cell(lat, lon).join())).map(([name]) => name)).toEqual([]);
  });
});
