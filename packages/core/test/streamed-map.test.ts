import { readFileSync } from 'node:fs';
import { describe, expect, it } from 'vitest';
import { landProbe, MapPack, StreamedMap, type ByteRange, type MapFile } from '../src/index.js';

const bytes = new Uint8Array(readFileSync(new URL('../../../world/world-base.bcsmap', import.meta.url)));
const whole = new MapPack(bytes);

function counted(): { file: MapFile; reads: ByteRange[][] } {
  const reads: ByteRange[][] = [];
  return { reads, file: { size: bytes.length, read: async (ranges) => { reads.push(ranges); return ranges.map(({ at, length }) => bytes.slice(at, at + length)); } } };
}
const settled = async (map: StreamedMap) => {
  while (map.pending) await new Promise((done) => setTimeout(done, 1));
};

describe('Karte stückweise lesen', () => {
  it('findet dieselben Kacheln wie das ganze Paket und lädt dafür nur einen Teil', async () => {
    const { file, reads } = counted();
    const map = await StreamedMap.open(file);
    expect(map.info).toEqual(whole.info);
    for (let stage = 0; stage <= whole.maxStage; stage++) {
      const n = 2 ** stage;
      for (let i = 0; i < n * n; i += Math.max(1, Math.floor(n / 9))) expect(map.lookup(stage, i % n, Math.floor(i / n))).toEqual(whole.lookup(stage, i % n, Math.floor(i / n)));
    }
    expect(reads.flat().reduce((sum, r) => sum + r.length, 0)).toBeLessThan(bytes.length / 20);
  });

  it('holt gewünschte Kacheln zusammen und jede nur einmal', async () => {
    const { file, reads } = counted();
    const map = await StreamedMap.open(file);
    const wanted = whole.allEntries().filter((e) => e.size && e.stage === 3).map((e) => map.lookup(e.stage, e.column, e.row).entry!);
    const before = reads.length;
    for (const e of [...wanted, ...wanted]) expect(map.tile(e)).toBeUndefined();
    await settled(map);
    expect(reads.length - before).toBeLessThanOrEqual(Math.ceil(wanted.length / 48) + 3);
    for (const e of wanted) expect(map.tile(e)).toEqual(whole.tile(e));
    expect(map.pending).toBe(0);
  });

  it('übersteht eine verlorene Verbindung und fragt später neu', async () => {
    const { file } = counted();
    let broken = false;
    const map = await StreamedMap.open({ ...file, read: (r) => (broken ? Promise.reject(new Error('weg')) : file.read(r)) });
    const entry = map.lookup(0, 0, 0).entry!;
    broken = true;
    map.tile(entry);
    await settled(map);
    expect(map.tile(entry)).toBeUndefined();
    await settled(map);
    broken = false;
    map.tile(entry);
    await settled(map);
    expect(map.tile(entry)).toEqual(whole.tile(entry));
  });

  it('nennt Dateien, die keine Karte oder abgeschnitten sind', async () => {
    const of = (b: Uint8Array): MapFile => ({ size: b.length, read: async (ranges) => ranges.map(({ at, length }) => b.slice(at, at + length)) });
    await expect(StreamedMap.open(of(new Uint8Array(10)))).rejects.toThrow(/Keine Kartendatei/);
    await expect(StreamedMap.open(of(bytes.slice(0, bytes.length - 5)))).rejects.toThrow(/unvollständig/);
  });

  it('weiß im Raster dasselbe über Land und Wasser wie die Dreiecke', () => {
    const probe = landProbe(whole);
    let wrong = 0;
    for (let i = 0; i < 4000; i++) {
      const [u, v] = [(i * 0.61803398875) % 1, 0.15 + ((i * 0.7548776662) % 1) * 0.7];
      if (probe(u, v, 1e-6) !== whole.isLand(u, v)) wrong++;
    }
    // Nur Stellen genau an der Küste dürfen um eine halbe Zelle abweichen
    expect(wrong).toBeLessThan(20);
  });
});
