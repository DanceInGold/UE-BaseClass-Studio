/** Dieselben Häuser wie in Blender (layout.py), und damit wie im Spiel: das vergleicht scripts/test/building-kit.test.mjs. */
import { spawnSync } from 'node:child_process';
import { readdirSync, readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { expect, test } from 'vitest';
import { cleanName, freeName, parseKit, parseModules } from '../src/kitFile.ts';
import { sampleHouse, streetParts } from '../src/kits.ts';
import { buildHouse, findMissing, hash01, pickKit, sizeHouse } from '../src/layout.ts';
import { RULES } from '../src/rules.ts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const python = ['python3', 'python'].find((command) => spawnSync(command, ['--version']).status === 0);

function kit(flat) {
  const slots = ['Wall', 'Window', 'Door', 'Corner', 'Foot', 'Top', ...(flat ? ['Shop', 'Flat', 'Edge'] : ['Roof2', 'Roof3', 'Roof4', 'RoofEnd2', 'RoofEnd4'])];
  return { width: flat ? 400 : 300, height: flat ? 360 : 340, flat, share: 1, wide: [2, 5], deep: [2, flat ? 6 : 4], floors: [2, 5], regions: [], kinds: [], modules: ['Window_B', ...slots.map((slot) => `${slot}_A`)] };
}

test.skipIf(!python)('baut dieselben Häuser wie Blender', () => {
  const { stdout, stderr } = spawnSync(python, [join(root, 'scripts', 'test', 'building-kit-layout.py'), join(root, 'blender', 'bcs_building_kit')], { encoding: 'utf8', maxBuffer: 1 << 26 });
  expect(stderr).toBe('');
  const wanted = stdout.trim().split(/\r?\n/).filter((line) => !line.startsWith('slot '));
  const plain = (line) => line.replace(/-0\.000/g, '0.000');
  const lines = [];
  for (const [name, one] of [['Giebel', kit(false)], ['Flach', kit(true)]]) {
    for (let seed = 0; seed < 40; seed++) {
      const house = sizeHouse(one, hash01(seed, 0, 7), hash01(seed, 1, 7), 1 + (seed % 7), seed % 3 === 0, seed * 37);
      lines.push(`house ${name} ${house.wide} ${house.deep} ${house.floors}`);
      for (const part of buildHouse(one, house)) lines.push(`${part.module} ${part.x.toFixed(3)} ${part.y.toFixed(3)} ${part.z.toFixed(3)} ${part.yaw / 90}`);
    }
  }
  const choice = [{ ...kit(false), share: 0.3, kinds: ['Warehouse'] }, { ...kit(true), share: 0.9, regions: ['Modern', 'North'] }];
  RULES.regions.forEach((region, style) => RULES.kinds.forEach((kind, number) => {
    for (let index = 0; index < 20; index++) lines.push(`pick ${style} ${number} ${index} ${pickKit(choice, region.id, kind.id, index / 20)}`);
  }));
  expect(lines.length).toBe(wanted.length);
  lines.forEach((line, index) => { if (plain(line) !== plain(wanted[index])) expect(`${index}: ${plain(line)}`).toBe(`${index}: ${plain(wanted[index])}`); });
});

test('alle eingebauten Bausätze lassen sich lesen und ergeben ein Haus und eine Straße', () => {
  const folder = join(root, 'kit-app', 'public', 'builtin');
  const names = readdirSync(folder, { withFileTypes: true }).filter((entry) => entry.isDirectory()).map((entry) => entry.name);
  expect(names).toEqual(expect.arrayContaining(RULES.regions.map((region) => region.id)));
  for (const name of names) {
    const text = parseKit(readFileSync(join(folder, name, 'kit.json'), 'utf8'));
    const file = readFileSync(join(folder, name, 'modules.bin'));
    const meshes = parseModules(file.buffer.slice(file.byteOffset, file.byteOffset + file.length));
    expect(meshes.map((mesh) => mesh.name).sort()).toEqual([...text.modules].sort());
    for (const mesh of meshes) expect(Math.max(...mesh.indices)).toBeLessThan(mesh.corners.length / 12);
    expect(findMissing(text), name).toEqual([]);
    expect(buildHouse(text, sampleHouse(text)).length, name).toBeGreaterThan(20);
    expect(streetParts(text, text.regions[0] ?? 'North', text.kinds[0] ?? 'Home', 5, 1).houses, name).toBe(5);
  }
});

test('Namen wie in Blender, und keiner doppelt', () => {
  expect(cleanName('Größe & Höhe')).toBe('Groesse_Hoehe');
  expect(cleanName('Houses')).toBe('Houses_Bausatz');
  expect(freeName('Speicher', ['speicher', 'Speicher_2'])).toBe('Speicher_3');
  expect(freeName('Speicher_2', ['Speicher_2'])).toBe('Speicher_3');
});

test('eine beschädigte Datei wird gemeldet', () => {
  expect(() => parseModules(new ArrayBuffer(20))).toThrow('beschädigt');
});
