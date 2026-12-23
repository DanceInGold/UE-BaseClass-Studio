import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { deflateSync } from 'node:zlib';
import { describe, expect, it } from 'vitest';
import { HEIGHT_BORDER, HEIGHT_CELLS, HEIGHT_SAMPLES, MAP_HEADER_SIZE, MapPack, encodeIndex, geoToWorld, tileAt, tileKey, type MapEntry } from '../src/index.js';
import {
  COARSE_HEIGHTS, SOURCE_SIZE, decodeHeightTile, decodeTerrarium, encodeHeightTile, heightSourceTiles, heightTilesFor, makeHeightTile, unpackHeightTile, type HeightSource,
} from '../src/node.js';
import { ROOT } from './helpers.js';

const N = HEIGHT_SAMPLES;

/** PNG mit 8 Bit RGB, jede Zeile mit einem anderen Filter, so wie die Quelle sie mischt. Der Test braucht keine Prüfsummen. */
function png(width: number, height: number, pixel: (x: number, y: number) => [number, number, number]): Uint8Array {
  const stride = width * 3;
  const raw = Buffer.alloc((stride + 1) * height);
  const at = (x: number, y: number) => (x < 0 || y < 0 ? 0 : pixel(Math.floor(x / 3), y)[x % 3]!);
  const paeth = (a: number, b: number, c: number) => {
    const p = a + b - c;
    const [pa, pb, pc] = [Math.abs(p - a), Math.abs(p - b), Math.abs(p - c)];
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
  };
  for (let y = 0; y < height; y++) {
    const filter = y % 5;
    raw[y * (stride + 1)] = filter;
    for (let x = 0; x < stride; x++) {
      const [a, b, c] = [at(x - 3, y), at(x, y - 1), x < 3 ? 0 : at(x - 3, y - 1)];
      const guess = [0, a, b, (a + b) >> 1, paeth(a, b, c)][filter]!;
      raw[y * (stride + 1) + 1 + x] = (at(x, y) - guess) & 0xff;
    }
  }
  const chunk = (type: string, data: Buffer) => {
    const out = Buffer.alloc(data.length + 12);
    out.writeUInt32BE(data.length, 0);
    out.write(type, 4, 'latin1');
    data.copy(out, 8);
    return out;
  };
  const head = Buffer.alloc(13);
  head.writeUInt32BE(width, 0);
  head.writeUInt32BE(height, 4);
  head.set([8, 2, 0, 0, 0], 8);
  const packed = deflateSync(raw);
  // Bilddaten in zwei Stücken, das ist erlaubt und kommt vor
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]), chunk('IHDR', head),
    chunk('IDAT', packed.subarray(0, 20)), chunk('IDAT', packed.subarray(20)), chunk('IEND', Buffer.alloc(0)),
  ]);
}

/** Erfundene Welt: Höhe als Funktion der Weltanteile. */
const world = (f: (u: number, v: number) => number): HeightSource => (zoom, column, row) => {
  const out = new Float32Array(SOURCE_SIZE * SOURCE_SIZE);
  const n = 2 ** zoom * SOURCE_SIZE;
  for (let y = 0; y < SOURCE_SIZE; y++) for (let x = 0; x < SOURCE_SIZE; x++) out[y * SOURCE_SIZE + x] = f((column * SOURCE_SIZE + x + 0.5) / n, (row * SOURCE_SIZE + y + 0.5) / n);
  return out;
};
const hills = world((u, v) => 300 + 250 * Math.sin(u * 2 * Math.PI * 40) * Math.cos(v * 2 * Math.PI * 30) + 20 * Math.sin(u * 2 * Math.PI * 900));

describe('Höhen des Geländes', () => {
  it('liest das PNG der Quelle mit allen Filtern', () => {
    const metres = (x: number, y: number) => -300 + x * 37 + y * 19 + (x % 4) / 4;
    const heights = decodeTerrarium(png(SOURCE_SIZE, SOURCE_SIZE, (x, y) => {
      const v = metres(x, y) + 32768;
      return [Math.floor(v / 256), Math.floor(v) % 256, Math.round((v % 1) * 256)];
    }));
    expect(heights).toHaveLength(SOURCE_SIZE ** 2);
    expect(heights.every((h, i) => Math.abs(h - metres(i % SOURCE_SIZE, Math.floor(i / SOURCE_SIZE))) < 0.01)).toBe(true);
    expect(() => decodeTerrarium(new Uint8Array(40))).toThrow('PNG');
  });

  it('Nachbarkacheln haben am Rand dieselben Werte, auch über 180 Grad', () => {
    for (const [stage, extra] of [[6, 1], [10, 1]] as const) {
      const last = 2 ** stage - 1;
      const row = 2 ** (stage - 1) - 3;
      for (const [a, b] of [[5, 6], [last, 0]] as const) {
        const left = makeHeightTile(hills, stage, a, row, extra)!;
        const right = makeHeightTile(hills, stage, b, row, extra)!;
        for (let y = 0; y < N; y++) {
          for (let x = 0; x <= HEIGHT_BORDER * 2; x++) {
            for (const key of ['height', 'relief', 'cliff'] as const) expect(right[key][y * N + x]).toBeCloseTo(left[key][y * N + x + HEIGHT_CELLS]!, 3);
          }
        }
      }
    }
  });

  it('packen und lesen: nahe am Meer genau, oben gröber', () => {
    const t = makeHeightTile(hills, 8, 100, 90, 1)!;
    const back = decodeHeightTile(encodeHeightTile(t))!;
    t.height.forEach((h, i) => expect(Math.abs(back.height[i]! - h)).toBeLessThan(0.01 + Math.sqrt(Math.max(h, 0)) / 14));
    const blob = encodeHeightTile(t, COARSE_HEIGHTS);
    expect(blob.length).toBeLessThan(encodeHeightTile(t).length);
    expect(new DataView(blob.buffer).getUint32(4, true)).toBe(blob.length - 8);
    expect(unpackHeightTile(blob)!.precision).toEqual(COARSE_HEIGHTS);
    expect(unpackHeightTile(blob.subarray(0, 12))).toBeNull();
    expect(unpackHeightTile(new Uint8Array(40))).toBeNull();
  });

  it('unterscheidet Strand und Steilküste, das Meer zählt nicht mit', () => {
    // Küste bei u = 0,5: links Meer, rechts steigt das Land. Eine Kachel der Stufe 10 ist rund 39 km breit
    const metres = 40_075_264;
    const coast = (rise: (d: number) => number) => makeHeightTile(world((u) => (u < 0.5 ? -30 : rise((u - 0.5) * metres))), 10, 512, 512, 1)!;
    const beach = coast((d) => 1 + d * 0.002);
    const cliff = coast((d) => Math.min(120, 20 + d));
    const at = (t: Float32Array) => t[(HEIGHT_BORDER + 20) * N + HEIGHT_BORDER]!;
    expect(at(beach.cliff)).toBeLessThan(0.2);
    expect(at(cliff.cliff)).toBeGreaterThan(0.6);
    // Ohne die 30 m tiefen Nachbarn: das Land bis ans Wasser behält seine Höhe
    expect(at(beach.height)).toBeGreaterThan(0);
    expect(at(cliff.height)).toBeGreaterThan(60);
    expect(makeHeightTile(() => null, 10, 512, 512, 1)).toBeNull();
  });

  it('lädt nur Kacheln der Quelle, die es gibt', () => {
    const tiles = heightSourceTiles(6, 0, 0, 1);
    expect(tiles.every((t) => t.zoom === 5 && t.row >= 0 && t.column >= 0 && t.column < 32)).toBe(true);
    // Der Rand der Kachel reicht über 180 Grad
    expect(tiles.map((t) => t.column)).toContain(31);
  });

  it('nimmt nur Kacheln mit Land in der Nähe, tief im Land keine feinen', () => {
    const land = (_: number, c: number, r: number) => ({ entry: null, land: c >= 4 && c <= 12 && r >= 2 && r <= 12 });
    const box = { west: 0, east: 1, north: 0, south: 1 };
    const all = heightTilesFor((s, c, r) => land(s, c, r), 4, box);
    expect(all).toContainEqual({ column: 3, row: 5 });
    expect(all).not.toContainEqual({ column: 1, row: 5 });
    expect(all).toContainEqual({ column: 8, row: 7 });
    const coast = heightTilesFor((s, c, r) => land(s, c, r), 4, box, 4);
    expect(coast).toContainEqual({ column: 4, row: 7 });
    expect(coast).not.toContainEqual({ column: 8, row: 7 });
  });

  it('Verzeichnis: mit und ohne Höhen lesbar', () => {
    const info = { worldWidth: 4e9, land: 'l', sources: [{ id: 'l', name: 'Land', license: 'frei', attribution: '', url: '' }], regions: [] } as unknown as Parameters<typeof encodeIndex>[1];
    const root: MapEntry = { stage: 0, column: 0, row: 0, offset: 0, size: 0, children: [2, 2, 2, 2], own: 2 };
    const height: MapEntry = { stage: 3, column: 5, row: 2, offset: MAP_HEADER_SIZE, size: 32, children: [0, 0, 0, 0], own: 0 };
    const pack = (heights?: MapEntry[]) => {
      const { header, tail } = encodeIndex([root], info, MAP_HEADER_SIZE + 32, heights);
      return new MapPack(new Uint8Array(Buffer.concat([header, Buffer.alloc(32, 7), tail])));
    };
    expect(pack().heights).toEqual([]);
    const m = pack([height]);
    expect(m.entryCount).toBe(1);
    expect(m.heights).toMatchObject([{ stage: 3, column: 5, row: 2, size: 32 }]);
    expect(m.blob(m.heights[0]!)).toEqual(new Uint8Array(32).fill(7));
  });
});

describe('Höhen der mitgelieferten Grundkarte', () => {
  const m = new MapPack(new Uint8Array(readFileSync(join(ROOT, 'world', 'world-base.bcsmap'))));
  const tiles = new Map(m.heights.map((e) => [tileKey(e.stage, e.column, e.row), e]));

  it('Berge und flaches Land stimmen an bekannten Orten', () => {
    const highest = (latitude: number, longitude: number) => {
      const t = tileAt(geoToWorld({ latitude, longitude }), 6);
      const e = tiles.get(tileKey(6, t.column, t.row));
      return e?.size ? Math.max(...decodeHeightTile(m.blob(e))!.height) : 0;
    };
    expect(highest(28, 86.9)).toBeGreaterThan(5000);
    expect(highest(46, 7.7)).toBeGreaterThan(2000);
    expect(highest(30, -82)).toBeLessThan(150);
    expect(highest(0, -140)).toBe(0);
  });

  it('jede Kachel ist lesbar', () => {
    expect(m.heights.length).toBeGreaterThan(2000);
    for (const e of m.heights) if (e.size) expect(decodeHeightTile(m.blob(e))).not.toBeNull();
  });
});
