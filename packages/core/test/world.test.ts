import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';
import {
  CHART_RANGES_NM, CM_PER_NAUTICAL_MILE, DEFAULT_CELL_SIZE, DEFAULT_WORLD_WIDTH, GRID_STAGE, MAP_HEADER_SIZE, MapPack, TILE_EXTENT, TileState,
  bearing, decodeLandTile, distance, encodeIndex, encodeLandTile, formatLatitude, formatLongitude, geoToUnit, geoToWorld, parseZones, serializeZones,
  shortestOffset, stageForRange, tileAt, tileCorner, tileEdge, tilesInCircle, worldToGeo, wrapEast, zoneId, zonesAt, emptyZones, harbourAccess, kindOf, randomZones, coverZones, isRandomZone, seededRandom, unitToGeo, rollArrangement, withArrangement, withKind, withUse, zoneContains,
  type LandTile, type SeaArea, type RandomZoneOptions, type WorldZone,
} from '../src/index.js';
import { buildPyramid, prepareRing, readGeoJsonLand, type Polygon } from '../src/node.js';
import { ROOT } from './helpers.js';

const W = DEFAULT_WORLD_WIDTH;

describe('Koordinaten (K-1 bis K-7)', () => {
  it('Weltbreite ist der Äquatorumfang, die Zelle eine ganze Zahl (W-3, U-4)', () => {
    expect(W / 100000).toBeCloseTo(40075.264, 3);
    expect(tileEdge(GRID_STAGE)).toBe(DEFAULT_CELL_SIZE);
    expect(Number.isInteger(tileEdge(12))).toBe(true);
  });

  it('hin und zurück weicht überall weniger als 1 cm ab (K-7)', () => {
    let worst = 0;
    for (let n = -W / 2 + 1; n < W / 2; n += W / 997) {
      for (let e = -W / 2; e < W / 2; e += W / 499) {
        const back = geoToWorld(worldToGeo({ north: n, east: e }));
        worst = Math.max(worst, Math.abs(back.north - n), Math.abs(back.east - e));
      }
    }
    expect(worst).toBeLessThan(0.01);
  });

  it('kennt bekannte Orte', () => {
    expect(geoToWorld({ latitude: 0, longitude: 0 })).toEqual({ east: 0, north: expect.closeTo(0, 3) });
    const helgoland = tileAt(geoToWorld({ latitude: 54.18, longitude: 7.89 }), 12);
    // Dieselbe Kachel wie bei Webkarten (z/x/y), mit deren üblicher Formel gerechnet
    const row = Math.floor(((1 - Math.asinh(Math.tan((54.18 * Math.PI) / 180)) / Math.PI) / 2) * 4096);
    expect(helgoland).toEqual({ stage: 12, column: 2137, row });
  });

  it('rechnet über die Naht den kürzeren Weg (K-4)', () => {
    const a = geoToWorld({ latitude: 10, longitude: 179.9 });
    const b = geoToWorld({ latitude: 10, longitude: -179.9 });
    expect(shortestOffset(a, b).east).toBeCloseTo((0.2 / 360) * W, 3);
    expect(shortestOffset(b, a).east).toBeCloseTo((-0.2 / 360) * W, 3);
    expect(bearing(a, b)).toBeCloseTo(90, 9);
    expect(bearing(b, a)).toBeCloseTo(270, 9);
    expect(distance(a, b)).toBeCloseTo((0.2 / 360) * W, 3);
  });

  it('wer die Weltbreite nach Osten fährt, ist wieder am Ausgangspunkt (W-4)', () => {
    expect(wrapEast(12345 + W)).toBeCloseTo(12345, 6);
    expect(wrapEast(W / 2)).toBe(-W / 2);
    expect(tileAt({ north: 0, east: W / 2 + 5 }, 9)).toEqual(tileAt({ north: 0, east: -W / 2 + 5 }, 9));
  });

  it('Kurse sind winkeltreu (W-8)', () => {
    for (const lat of [0, 54, 70]) {
      const a = geoToWorld({ latitude: lat, longitude: 7 });
      const b = geoToWorld({ latitude: lat + 0.0001, longitude: 7 + 0.0001 / Math.cos((lat * Math.PI) / 180) });
      expect(bearing(a, b)).toBeCloseTo(45, 2);
    }
  });

  it('jeder Messbereich hat eine feste Stufe und höchstens 16 Kacheln (R-3)', () => {
    expect(CHART_RANGES_NM.map((r) => stageForRange(r * CM_PER_NAUTICAL_MILE))).toEqual([15, 14, 13, 12, 11, 10, 9]);
    for (const nm of CHART_RANGES_NM) {
      const r = nm * CM_PER_NAUTICAL_MILE;
      const stage = stageForRange(r);
      for (let i = 0; i < 200; i++) {
        const center = { north: ((i * 7919) % 1000) * 1e6 - 5e8, east: W / 2 - ((i * 104729) % 1000) * 1e3 };
        const tiles = tilesInCircle(center, r, stage);
        expect(tiles.length).toBeLessThanOrEqual(16);
        expect(new Set(tiles.map((t) => `${t.column}/${t.row}`)).size).toBe(tiles.length);
      }
    }
  });

  it('Kachel-Ecke und Kachel passen zusammen', () => {
    const t = { stage: 13, column: 4273, row: 2621 };
    const c = tileCorner(t);
    expect(tileAt({ north: c.north - 1, east: c.east + 1 }, 13)).toEqual(t);
  });

  it('zeigt Grad und Minuten (K-6)', () => {
    expect(formatLatitude(54.175)).toBe("54°10.5' N");
    expect(formatLongitude(-7.885)).toBe("007°53.1' W");
    expect(formatLatitude(-0.99999)).toBe("01°00.0' S");
  });
});

const square = (w: number, s: number, e: number, n: number) => prepareRing([w, s, e, s, e, n, w, n, w, s])!;

function build(coarse: Polygon[], fine: Polygon[] = [], extra: Partial<Parameters<typeof buildPyramid>[0]> = {}): MapPack {
  const parts: Uint8Array[] = [];
  let at = MAP_HEADER_SIZE;
  const entries = buildPyramid({
    coarse, fine, coarseStage: 3, worldStage: 6, detail: [], ...extra,
    write: (b) => {
      parts.push(b);
      at += b.length;
      return at - b.length;
    },
  });
  const { header, tail } = encodeIndex(entries, { name: 'Test', sources: [], worldStage: 6, regions: [] }, at);
  return new MapPack(new Uint8Array(Buffer.concat([header, ...parts, tail])));
}
const land = (m: MapPack, lon: number, lat: number, stage?: number) => m.isLand(...geoToUnit(lon, lat), stage);
const area = (t: LandTile) => {
  let sum = 0;
  for (let i = 0; i < t.triangles.length; i += 3) {
    const [a, b, c] = [t.triangles[i]! * 2, t.triangles[i + 1]! * 2, t.triangles[i + 2]! * 2];
    const p = t.points;
    const cross = (p[b]! - p[a]!) * (p[c + 1]! - p[a + 1]!) - (p[b + 1]! - p[a + 1]!) * (p[c]! - p[a]!);
    expect(cross).toBeLessThan(0);
    sum -= cross / 2;
  }
  return sum;
};

describe('Kachelpyramide (D-1 bis D-11)', () => {
  it('ganz Land und ganz Wasser stehen nur im Verzeichnis (D-4)', () => {
    const m = build([[square(-100, -60, 100, 60)]], [], { coarseStage: 6 });
    const inner = tileAt(geoToWorld({ latitude: 10, longitude: 10 }), 6);
    expect(m.lookup(6, inner.column, inner.row)).toEqual({ entry: null, land: true });
    expect(m.lookup(6, 0, 32)).toEqual({ entry: null, land: false });
    expect(land(m, 99.9, 10)).toBe(true);
    expect(land(m, 100.1, 10)).toBe(false);
  });

  it('Löcher bleiben Wasser, Dreiecke sind gleich orientiert, Land liegt links der Küste', () => {
    const m = build([[square(-50, -40, 50, 40), square(-10, -10, 10, 10)]], [], { coarseStage: 6 });
    expect(land(m, 0, 0)).toBe(false);
    expect(land(m, 20, 0)).toBe(true);
    const root0 = m.tile(m.lookup(0, 0, 0).entry!)!;
    expect(area(root0)).toBeGreaterThan(0);
    for (let i = 0; i < root0.coast.length; i += 2) {
      const [a, b] = [root0.coast[i]! * 2, root0.coast[i + 1]! * 2];
      const p = root0.points;
      // links der Laufrichtung, y zeigt nach Süden
      const dx = p[b]! - p[a]!, dy = p[b + 1]! - p[a + 1]!;
      const len = Math.hypot(dx, dy);
      const x = (p[a]! + p[b]!) / 2 + (dy / len) * 50, y = (p[a + 1]! + p[b + 1]!) / 2 - (dx / len) * 50;
      expect(m.isLand(x / TILE_EXTENT, y / TILE_EXTENT, 0)).toBe(true);
    }
  });

  it('feine Quelle ergänzt Inseln, die der groben fehlen, und Reviere enden mit der gröberen Kachel (D-3, N-5)', () => {
    const island = square(5, 50, 5.5, 50.3);
    const [west, north] = geoToUnit(0, 56);
    const [east, south] = geoToUnit(10, 45);
    const m = build([[square(20, 45, 40, 60)]], [[island], [square(20, 45, 40, 60)]], { worldStage: 3, detail: [{ west, east, north, south, stage: 9 }] });
    expect(land(m, 5.2, 50.1)).toBe(true);
    expect(land(m, 5.2, 50.1, 3)).toBe(false);
    expect(land(m, 5.7, 50.1)).toBe(false);
    expect(land(m, 30, 50)).toBe(true);
    // Außerhalb des Reviers gilt die gröbere Kachel weiter
    const t = tileAt(geoToWorld({ latitude: 59.9, longitude: 39.9 }), 9);
    expect(m.lookup(9, t.column, t.row).entry?.stage).toBe(3);
  });

  it('Nachbarkacheln haben am gemeinsamen Rand dieselben Punkte', () => {
    const ring: number[] = [];
    for (let i = 0; i < 400; i++) ring.push(Math.cos((i / 400) * 2 * Math.PI) * (30 + (i % 7)), Math.sin((i / 400) * 2 * Math.PI) * (30 + (i % 5)));
    const m = build([[prepareRing(ring)!]], [], { coarseStage: 6 });
    let checked = 0;
    for (const e of m.allEntries().filter((x) => x.stage === 5 && x.size)) {
      const right = m.lookup(5, e.column + 1, e.row).entry;
      if (!right || right.stage !== 5) continue;
      const edge = (t: LandTile, x: number) => [...new Set([...t.points].filter((_, i, l) => i % 2 === 1 && l[i - 1] === x))].filter((y) => y > 0 && y < TILE_EXTENT).sort((a, b) => a - b);
      expect(edge(m.tile(e)!, TILE_EXTENT)).toEqual(edge(m.tile(right)!, 0));
      checked++;
    }
    expect(checked).toBeGreaterThan(3);
  });

  it('liest geschriebene Kacheln unverändert und überspringt unbekannte Ebenen (D-12)', () => {
    const t: LandTile = { points: Uint16Array.of(0, 65535, 65535, 65535, 65535, 0), triangles: Uint16Array.of(0, 1, 2), coast: Uint16Array.of(2, 0) };
    const blob = encodeLandTile(t);
    expect(decodeLandTile(blob)).toEqual(t);
    const other = new Uint8Array(12);
    new DataView(other.buffer).setUint32(0, 77, true);
    new DataView(other.buffer).setUint32(4, 4, true);
    expect(decodeLandTile(new Uint8Array(Buffer.concat([other, blob])))).toEqual(t);
    expect(decodeLandTile(blob.subarray(0, 25))).toBeNull();
  });
});

describe('mitgelieferte Grundkarte und Seegebiete', () => {
  const m = new MapPack(new Uint8Array(readFileSync(join(ROOT, 'world', 'world-base.bcsmap'))));
  const areas = JSON.parse(readFileSync(join(ROOT, 'world', 'sea-areas.json'), 'utf8')) as SeaArea[];

  it('Land und Wasser stimmen an bekannten Orten', () => {
    const at = (list: [number, number][]) => list.map(([lat, lon]) => land(m, lon, lat));
    expect(at([[52.5, 13.4], [20, 10], [-82, 0], [66, 179.99], [66, -179.99], [40, -100]])).toEqual([true, true, true, true, true, true]);
    expect(at([[56, 3], [0, -150], [0, 180], [0, -180], [40, -40], [42, 51]])).toEqual([false, false, false, false, false, false]);
  });

  it('am Weltursprung ist Meer: die erfundene Null Island aus Natural Earth fehlt', () => {
    for (const lat of [-0.004, 0, 0.004]) for (const lon of [-0.004, 0, 0.004]) expect(land(m, lon, lat)).toBe(false);
    const dir = mkdtempSync(join(tmpdir(), 'bcs-land-'));
    try {
      const square = (at: number) => [[[at, at], [at + 1, at], [at + 1, at + 1], [at, at + 1], [at, at]]];
      const feature = (featurecla: string, at: number) => ({ type: 'Feature', properties: { featurecla }, geometry: { type: 'Polygon', coordinates: square(at) } });
      writeFileSync(join(dir, 'land.geojson'), JSON.stringify({ type: 'FeatureCollection', features: [feature('Null island', 0), feature('Land', 5)] }));
      expect(readGeoJsonLand(join(dir, 'land.geojson'))).toHaveLength(1);
    } finally {
      rmSync(dir, { recursive: true });
    }
  });

  it('jede Kachel ist lesbar, Zweige sind vollständig', () => {
    for (const e of m.allEntries()) {
      if (e.size) expect(m.tile(e)).not.toBeNull();
      e.children.forEach((s, c) => {
        if (s === TileState.Entry) expect(m.lookup(e.stage + 1, e.column * 2 + (c & 1), e.row * 2 + (c >> 1))).toBeTruthy();
      });
    }
  });

  it('die Nordsee ist ein Seegebiet', () => {
    const zones: WorldZone[] = areas.map((a) => ({ id: a.id, name: a.nameDe, side: 'neutral', polygons: a.polygons }));
    expect(zonesAt(zones, 3, 56).map((z) => z.name)).toContain('Nordsee');
    expect(new Set(areas.map((a) => a.id)).size).toBe(areas.length);
  });
});

describe('Zonen', () => {
  const zone: WorldZone = { id: 'a', name: 'Naht', side: 'enemy', polygons: [[[[175, -5], [185, -5], [185, 5], [175, 5]]]] };

  it('gelten über die Naht hinweg', () => {
    expect(zonesAt([zone], 179, 0)).toHaveLength(1);
    expect(zonesAt([zone], -176, 0)).toHaveLength(1);
    expect(zonesAt([zone], -174, 0)).toHaveLength(0);
  });

  it('die kleinste kommt zuerst', () => {
    const small: WorldZone = { id: 'b', name: 'Klein', side: 'friendly', polygons: [[[[178, -1], [180, -1], [180, 1], [178, 1]]]] };
    expect(zonesAt([zone, small], 179, 0).map((z) => z.id)).toEqual(['b', 'a']);
  });

  it('überstehen Schreiben und Lesen, Fehler sind verständlich', () => {
    const file = { ...emptyZones(), zones: [zone] };
    expect(parseZones(serializeZones(file))).toEqual(file);
    expect(parseZones(serializeZones(emptyZones()))).toEqual(emptyZones());
    expect(() => parseZones('{}')).toThrow(/keine Zonendatei/);
    expect(() => parseZones(JSON.stringify({ ...file, zones: [{ ...zone, side: 'x' }] }))).toThrow(/Seite/);
    expect(() => parseZones(JSON.stringify({ ...file, zones: [zone, zone] }))).toThrow(/doppelt/);
  });

  it('ids sind lesbar und eindeutig', () => {
    expect(zoneId('Östliche Nordsee', [])).toBe('oestliche-nordsee');
    expect(zoneId('Nordsee', ['nordsee'])).toBe('nordsee-2');
  });
});

describe('Zufallszonen', () => {
  const options: RandomZoneOptions = {
    counts: { enemy: 4, friendly: 4, neutral: 4 }, region: { west: 0, east: 1, north: 0, south: 1 }, radius: [0.02, 0.05], seed: 7,
    isLand: () => false, nameOf: (side, n) => `${side} ${n}`,
  };
  const ringOf = (z: WorldZone) => z.polygons[0]![0]!;

  it('verteilt je Seite die gewünschte Zahl, gleicher Startwert gibt dasselbe', () => {
    const zones = randomZones([], options);
    for (const side of ['enemy', 'friendly', 'neutral']) expect(zones.filter((z) => z.side === side)).toHaveLength(4);
    expect(randomZones([], options)).toEqual(zones);
    expect(randomZones([], { ...options, seed: 8 })).not.toEqual(zones);
    expect(parseZones(serializeZones({ ...emptyZones(), zones })).zones).toEqual(zones);
  });

  it('überschneidet sich nicht, auch nicht mit eigenen Zonen und über die Naht hinweg', () => {
    const own: WorldZone = { id: 'enemy-1', name: 'enemy 1', side: 'friendly', polygons: [[[[-60, -40], [60, -40], [60, 40], [-60, 40]]]] };
    for (let seed = 0; seed < 20; seed++) {
      const zones = randomZones([own], { ...options, seed, region: { west: 0.5, east: 1.5, north: 0.2, south: 0.8 } });
      expect(zones.length).toBeGreaterThan(6);
      const all = [own, ...zones];
      expect(new Set(all.map((z) => z.id)).size).toBe(all.length);
      for (const a of all) for (const b of all) if (a !== b) for (const [lon, lat] of ringOf(a)) expect(zoneContains(b.polygons, lon, lat)).toBe(false);
    }
  });

  it('bleibt auf See, im Ausschnitt und weg vom Packeis', () => {
    const isLand = (u: number) => u < 0.5;
    const zones = randomZones([], { ...options, isLand });
    expect(zones).toHaveLength(12);
    for (const z of zones) {
      expect(ringOf(z).filter(([lon]) => lon >= 0).length).toBeGreaterThan(0);
      for (const [, lat] of ringOf(z)) expect(Math.abs(lat)).toBeLessThanOrEqual(75.01);
    }
    expect(randomZones([], { ...options, isLand: () => true })).toEqual([]);
  });

  it('gibt bei wenig Platz weniger zurück statt zu hängen', () => {
    const zones = randomZones([], { ...options, counts: { enemy: 50, friendly: 50, neutral: 50 }, radius: [0.2, 0.3] });
    expect(zones.length).toBeGreaterThan(3);
    expect(zones.length).toBeLessThan(150);
  });
});

describe('Zufallszonen über die ganze Karte', () => {
  // Zwei Kontinente mit einem kleinen See, dazwischen Meer rund um die Erde
  const isLand = (u: number, v: number) => (Math.abs(u - 0.3) < 0.08 && Math.abs(v - 0.45) < 0.2 && Math.hypot(u - 0.3, v - 0.45) > 0.004) || (Math.abs(u - 0.75) < 0.1 && Math.abs(v - 0.5) < 0.15);
  const options = { counts: { enemy: 4, friendly: 4, neutral: 4 }, seed: 3, isLand, nameOf: (side: string, n: number) => `${side} ${n}` };
  /** Wie viele Zonen an vielen Stellen auf See liegen. */
  const hits = (zones: WorldZone[]) => {
    const random = seededRandom(99);
    const out: { count: number; at: [number, number] }[] = [];
    while (out.length < 3000) {
      const [u, v] = [random(), 0.13 + random() * 0.74];
      if (isLand(u, v) || Math.hypot(u - 0.3, v - 0.45) < 0.01) continue;
      const g = unitToGeo(u, v);
      out.push({ count: zones.filter((z) => zoneContains(z.polygons, g.longitude, g.latitude)).length, at: [u, v] });
    }
    return out;
  };

  it('jede Stelle auf See liegt in genau einer Zone', () => {
    for (const counts of [options.counts, { enemy: 1, friendly: 0, neutral: 0 }, { enemy: 1, friendly: 1, neutral: 1 }, { enemy: 20, friendly: 5, neutral: 30 }]) {
      const zones = coverZones([], { ...options, counts });
      for (const side of ['enemy', 'friendly', 'neutral'] as const) expect(zones.filter((z) => z.side === side)).toHaveLength(counts[side]);
      expect(hits(zones).filter((h) => h.count !== 1)).toEqual([]);
      expect(zones.every(isRandomZone)).toBe(true);
      expect(parseZones(serializeZones({ ...emptyZones(), zones })).zones).toEqual(zones);
    }
  });

  it('gleicher Startwert gibt dasselbe, weit im Land liegt nichts', () => {
    const zones = coverZones([], options);
    expect(coverZones([], options)).toEqual(zones);
    expect(coverZones([], { ...options, seed: 4 })).not.toEqual(zones);
    const inland = unitToGeo(0.75, 0.5);
    expect(zonesAt(zones, inland.longitude, inland.latitude)).toEqual([]);
    expect(coverZones([], { ...options, isLand: () => true })).toEqual([]);
    expect(coverZones([], { ...options, counts: { enemy: 0, friendly: 0, neutral: 0 } })).toEqual([]);
  });

  it('lässt geänderte Zonen stehen und schließt ohne Lücke an sie an', () => {
    const first = coverZones([], options);
    const kept: WorldZone[] = [first[2]!, first[7]!].map((z) => ({ ...z, name: `Meine ${z.id}`, source: 'cover' }));
    const next = coverZones(kept, { ...options, seed: 11 });
    expect(new Set([...kept, ...next].map((z) => z.id)).size).toBe(kept.length + next.length);
    const all = hits([...kept, ...next]);
    expect(all.filter((h) => h.count === 0)).toEqual([]);
    // Nur an der Grenze liegt ein schmaler Streifen doppelt
    expect(all.filter((h) => h.count > 1).length).toBeLessThan(60);
  });
});

describe('Zonen mit Typ', () => {
  const ring: [number, number][] = [[-1, -1], [1, -1], [1, 1], [-1, 1]];
  const plain: WorldZone = { id: 'a', name: 'A', side: 'enemy', polygons: [[ring]] };
  const read = (zone: object) => parseZones(JSON.stringify({ ...emptyZones(), zones: [zone] })).zones[0]!;

  it('alte Dateien gelten als Gebiet, jede Art übersteht Schreiben und Lesen', () => {
    expect(kindOf(read(plain))).toBe('territory');
    for (const kind of ['weather', 'spawn', 'build'] as const) {
      const zone = withKind(plain, kind);
      expect(zone.hidden).toBe(true);
      expect(parseZones(serializeZones({ ...emptyZones(), zones: [zone] })).zones).toEqual([zone]);
    }
    expect(withKind(withKind(plain, 'spawn'), 'territory')).toEqual(plain);
  });

  it('nennt falsche Werte beim Namen', () => {
    expect(() => read({ ...plain, kind: 'x' })).toThrow(/Art „x“/);
    expect(() => read({ ...plain, kind: 'weather', weather: 'Hail' })).toThrow(/Wetter „Hail“/);
    expect(() => read({ ...plain, kind: 'build' })).toThrow(/Nutzung/);
    expect(() => read({ ...plain, kind: 'spawn', content: '' })).toThrow(/keinen Inhalt/);
    expect(() => read({ ...plain, kind: 'spawn', content: 'ships', level: 9 })).toThrow(/1 bis 5/);
  });

  it('Kräne und Hallen lassen sich neu würfeln, die Nummer bleibt gespeichert', () => {
    const zone = withUse(withKind(plain, 'build'), 'Dock');
    expect('arrangement' in zone).toBe(false);
    const rolled = rollArrangement(zone, () => 0.5);
    expect(rolled.arrangement).toBe(500000);
    expect(parseZones(serializeZones({ ...emptyZones(), zones: [rolled] })).zones).toEqual([rolled]);
    // Nie zweimal dieselbe Nummer, auch am Rand nicht
    expect(rollArrangement(rolled, () => 0.5).arrangement).toBe(500001);
    expect(rollArrangement(withArrangement(zone, 1), () => 0).arrangement).toBe(2);
    expect(rollArrangement(withArrangement(zone, 999999), () => 0.9999999).arrangement).toBe(999998);
    expect(rollArrangement(zone, () => 0.9999999).arrangement).toBe(999998);
    // Hafenstadt behält sie, eine Kaimauer hat keine, und 0 steht nicht in der Datei
    expect(withUse(rolled, 'Harbour').arrangement).toBe(500000);
    expect('arrangement' in withUse(rolled, 'Quay')).toBe(false);
    expect(withArrangement(rolled, 0)).toEqual(zone);
    expect(withArrangement(rolled, NaN)).toEqual(zone);
    expect(() => read({ ...zone, arrangement: -1 })).toThrow(/Anordnung/);
    expect(() => read({ ...zone, arrangement: 1.5 })).toThrow(/Anordnung/);
  });

  it('Hafenzonen brauchen Ufer und Wasser bis ins offene Meer', () => {
    const zone = withKind(plain, 'build');
    expect(read({ ...zone, use: 'Quay' }).use).toBe('Quay');
    expect(harbourAccess(zone, () => false)).toBe('noShore');
    expect(harbourAccess(zone, () => true)).toBe('noShore');
    expect(harbourAccess(zone, (u) => u > 0.5)).toBe('ok');
    // Ein See mitten im Land
    expect(harbourAccess(zone, (u, v) => Math.hypot(u - 0.5, v - 0.5) > 0.001)).toBe('enclosed');
  });
});
