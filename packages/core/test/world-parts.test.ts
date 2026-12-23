import { createHash } from 'node:crypto';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { afterAll, describe, expect, it } from 'vitest';
import { geoToUnit, tileKey, type MapEntry } from '../src/index.js';
import {
  buildParts, buildPyramid, encodeHeightTile, HEIGHTS_VERSION, indexShapefile, joinParts, LAND_VERSION, listParts, makeHeightTile, prepareRing, readIndexed, readShapefile, splitStage,
  unpackHeightTile, weighTiles, type BuiltPart, type Polygon,
} from '../src/node.js';

const dir = mkdtempSync(join(tmpdir(), 'bcs-parts-'));
afterAll(() => rmSync(dir, { recursive: true, force: true }));

/** Zackige Insel, ohne Zufall. */
function island(lon: number, lat: number, size: number, points: number, clockwise = true): number[] {
  const out: number[] = [];
  for (let i = 0; i <= points; i++) {
    const k = i % points;
    const a = ((clockwise ? -k : k) / points) * 2 * Math.PI;
    const r = size * (1 + ((k * 7919) % 13) / 40);
    out.push(lon + Math.cos(a) * r * 1.5, lat + Math.sin(a) * r);
  }
  return out;
}
const FINE = [[island(20, 30, 25, 900), island(20, 30, 4, 60, false)], [island(-60, 10, 6, 300)], [island(7, 54, 0.6, 200)], [island(179, -40, 0.9, 80)]];
const COARSE = [[island(20, 30, 25, 60)], [island(-60, 10, 6, 40)]];
const polygons = (list: number[][][]): Polygon[] => list.map((p) => p.map((r) => prepareRing(r)!));

/** Shapefile mit je einer Fläche pro Satz. */
function shapefile(list: number[][][]): string {
  const records = list.map((rings, n) => {
    const points = rings.reduce((s, r) => s + r.length / 2, 0);
    const b = Buffer.alloc(8 + 44 + rings.length * 4 + points * 16);
    const flat = rings.flat();
    const lon = flat.filter((_, i) => i % 2 === 0), lat = flat.filter((_, i) => i % 2 === 1);
    b.writeInt32BE(n + 1, 0);
    b.writeInt32BE((b.length - 8) / 2, 4);
    b.writeInt32LE(5, 8);
    [Math.min(...lon), Math.min(...lat), Math.max(...lon), Math.max(...lat)].forEach((v, i) => b.writeDoubleLE(v, 12 + i * 8));
    b.writeInt32LE(rings.length, 44);
    b.writeInt32LE(points, 48);
    let first = 0;
    rings.forEach((r, i) => {
      b.writeInt32LE(first, 52 + i * 4);
      first += r.length / 2;
    });
    flat.forEach((v, i) => b.writeDoubleLE(v, 52 + rings.length * 4 + i * 8));
    return b;
  });
  const head = Buffer.alloc(100);
  head.writeInt32BE(9994, 0);
  head.writeInt32LE(5, 32);
  [-180, -90, 180, 90].forEach((v, i) => head.writeDoubleLE(v, 36 + i * 8));
  const file = join(dir, 'land.shp');
  writeFileSync(file, Buffer.concat([head, ...records]));
  return file;
}

const [west, north] = geoToUnit(6, 55);
const [east, south] = geoToUnit(9, 53);
const options = { coarseStage: 6, worldStage: 8, detail: [{ west, east, north, south, stage: 11 }], tolerance: 1 / 1000 };

/** Inhalt ohne die Plätze in der Datei, die hängen von der Reihenfolge ab. */
function store() {
  const blobs: Uint8Array[] = [];
  return {
    write: (b: Uint8Array) => blobs.push(b) - 1,
    content: (entries: MapEntry[]) => [...entries].sort((a, b) => tileKey(a.stage, a.column, a.row) - tileKey(b.stage, b.column, b.row))
      .map((e) => `${e.stage}/${e.column}/${e.row} ${e.own} ${e.children.join('')} ${e.size ? createHash('sha256').update(blobs[e.offset]!).digest('hex').slice(0, 16) : '-'}`),
  };
}

const whole = store();
const wholeContent = whole.content(buildPyramid({ ...options, coarse: polygons(COARSE), fine: polygons(FINE), write: whole.write }));

describe('Karte in Teilen bauen', () => {
  it('Teile für sich, je nur mit den eigenen Flächen, ergeben genau dieselbe Karte', () => {
    const file = shapefile(FINE);
    const index = indexShapefile(file);
    const settings = { ...options, hasFine: true };
    const s = store();
    const built: BuiltPart[] = [];
    const parts = listParts(options);
    const n = 2 ** splitStage(options);
    expect(new Set(parts.map((p) => p.row * n + p.column)).size).toBe(n * n);
    // Rückwärts und in ungleichen Stücken, wie Threads sie liefern
    for (let to = parts.length; to > 0; to -= 190) {
      const group = parts.slice(Math.max(0, to - 190), to);
      const lon = group.flatMap((p) => [p.column, p.column + 1]).map((c) => (c / n) * 360 - 180);
      const fine = readIndexed(file, index, [[Math.min(...lon), -90, Math.max(...lon), 90]]);
      buildParts({ ...settings, coarse: polygons(COARSE), fine, write: s.write }, group, (p) => built.push(p));
    }
    expect(s.content(joinParts({ ...settings, coarse: polygons(COARSE), write: s.write }, built))).toEqual(wholeContent);
    expect(() => joinParts({ ...settings, coarse: [], write: s.write }, built.slice(1))).toThrow(/fehlt/);
  });

  it('Verzeichnis des Shapefiles: gleiche Flächen, Auswahl nach Gebiet, Arbeit liegt an der Küste', () => {
    const file = shapefile(FINE);
    const index = indexShapefile(file);
    expect(readIndexed(file, index)).toEqual(polygons(FINE));
    expect(readShapefile(file, [[6, 53, 8, 55]])).toHaveLength(2);
    const weights = weighTiles(file, index, 3);
    const at = (lon: number, lat: number) => {
      const [u, v] = geoToUnit(lon, lat);
      return weights[Math.floor(v * 8) * 8 + Math.floor(u * 8)]!;
    };
    expect(at(-60, 10)).toBeGreaterThan(0);
    expect(at(-150, 10)).toBe(0);
  });
});

/**
 * `setup` nimmt fertige Teile wieder, solange die Versionen gleich bleiben. Schlägt einer dieser Tests fehl, ergibt derselbe
 * Rohstoff eine andere Karte: LAND_VERSION (tiler.ts) oder HEIGHTS_VERSION (heights.ts) hochzählen und hier Version und
 * Prüfsumme eintragen. Sonst behalten alle Nutzer ihre alten Kacheln.
 */
describe('Version der Kartenrechnung', () => {
  const sum = (data: string | Uint8Array) => createHash('sha256').update(data).digest('hex').slice(0, 16);

  it('Küsten', () => {
    expect({ version: LAND_VERSION, sum: sum(wholeContent.join('\n')) }).toEqual({ version: 1, sum: '6ab9eb8fee9386d4' });
  });

  it('Höhen', () => {
    // Hügel mit Meer im Westen, aus ganzen Zahlen
    const source = (_zoom: number, column: number, row: number) => Float32Array.from({ length: 256 * 256 }, (_, i) => {
      const x = (column % 4) * 256 + (i % 256), y = (row % 4) * 256 + (i >> 8);
      return Math.max(0, x - 300 + ((x * 31 + y * 17) % 97) + (((x >> 4) * (y >> 4)) % 23) * 9);
    });
    const tile = makeHeightTile(source, 12, 2137, 1310, 1)!;
    expect(tile).not.toBeNull();
    // Entpackt, damit eine andere zlib-Fassung nicht zählt
    expect({ version: HEIGHTS_VERSION, sum: sum(unpackHeightTile(encodeHeightTile(tile))!.planes) }).toEqual({ version: 1, sum: '51246972d7fd3023' });
  });
});
