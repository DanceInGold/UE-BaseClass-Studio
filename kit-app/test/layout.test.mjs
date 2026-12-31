/** Dieselben Häuser wie in Blender (layout.py), und damit wie im Spiel: das vergleicht scripts/test/building-kit.test.mjs. */
import { spawnSync } from 'node:child_process';
import { readdirSync, readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { expect, test } from 'vitest';
import { cleanName, freeName, parseKit, parseModules } from '../src/kitFile.ts';
import { sampleHouse, streetParts } from '../src/kits.ts';
import { buildHouse, findMissing, hash01, pickKit, sizeHouse } from '../src/layout.ts';
import { buildQuay, layoutQuay, sampleShore } from '../src/quay.ts';
import { pickModule } from '../src/layout.ts';
import { buildStructures } from '../src/structure.ts';
import { RULES } from '../src/rules.ts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const python = ['python3', 'python'].find((command) => spawnSync(command, ['--version']).status === 0);

function kit(flat) {
  const slots = ['Wall', 'Window', 'Door', 'Corner', 'Foot', 'Top', ...(flat ? ['Shop', 'Flat', 'Edge'] : ['Roof2', 'Roof3', 'Roof4', 'RoofEnd2', 'RoofEnd4'])];
  return { width: flat ? 400 : 300, height: flat ? 360 : 340, flat, share: 1, wide: [2, 5], deep: [2, flat ? 6 : 4], floors: [2, 5], type: 'house', regions: [], kinds: [], modules: ['Window_B', ...slots.map((slot) => `${slot}_A`)] };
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

test.skipIf(!python)('baut dieselben Kaimauern wie Blender', () => {
  const { stdout } = spawnSync(python, [join(root, 'scripts', 'test', 'building-kit-layout.py'), join(root, 'blender', 'bcs_building_kit'), 'quays'], { encoding: 'utf8', maxBuffer: 1 << 26 });
  const wanted = stdout.trim().split(/\r?\n/).map((line) => line.split(' '));
  const quay = { ...kit(true), type: 'quay', width: 800, height: 320, modules: RULES.slots.filter((slot) => slot.type === 'quay').flatMap(({ id }) => [`${id}_A`, `${id}_B`]) };
  const steps = Array.from({ length: 41 }, (_, index) => index);
  const ring = steps.map((index) => (-(index % 40) * 6.283185307179586) / 40).map((angle) => [Math.cos(angle) * 9000, Math.sin(angle) * 5000]);
  const wave = steps.map((index) => [index * 731, Math.sin(index * 0.9) * 1500]);
  const room = (place, into) => Math.abs(place[0]) * 0.5 + Math.abs(into[1]) * 700;
  const found = [layoutQuay(quay, sampleShore(800, 7), 0), layoutQuay(quay, ring, 11, room, true), layoutQuay(quay, wave, 22, room, false, [true, true])].flat();
  expect(found.length).toBe(wanted.length);
  found.forEach((part, index) => {
    const [name, ...numbers] = wanted[index];
    expect(pickModule(quay, part.slot, part.pick)).toBe(name);
    [part.x, part.y, part.z, part.yaw, part.along, part.depth].forEach((value, at) => { if (Math.abs(value - numbers[at]) > 0.011) expect([index, at, value]).toBe(numbers[at]); });
  });
});

test.skipIf(!python)('stellt Bauwerke auf wie Blender', () => {
  const { stdout, stderr } = spawnSync(python, [join(root, 'scripts', 'test', 'building-kit-layout.py'), join(root, 'blender', 'bcs_building_kit'), 'structures'], { encoding: 'utf8', maxBuffer: 1 << 26 });
  expect(stderr).toBe('');
  const all = RULES.slots.filter((slot) => slot.type === 'structure').map(({ id }) => id);
  const found = [all, ['Quay', 'Silo', 'Containers', 'TowerGlass'], ['CraneSmall', 'TowerFlatsTop'], ['HarbourExtra']].flatMap((slots, number) => {
    const one = { ...kit(false), type: 'structure', modules: slots.flatMap((slot) => [`${slot}_A`, `${slot}_B`]) };
    return [[1, 1], [4, 3], [13, 9]].flatMap(([wide, floors]) => buildStructures(one, wide, floors, number * 5 + wide));
  });
  expect(found.map((part) => `${part.module} ${part.x.toFixed(2)} ${part.y.toFixed(2)} ${part.z.toFixed(2)} ${part.yaw / 90}`)).toEqual(stdout.trim().replace(/-0\.00/g, '0.00').split(/\r?\n/));
});

test('bekannte echte Gebäude lassen sich ansehen', () => {
  const folder = join(root, 'kit-app', 'public', 'builtin', 'Houses');
  const names = readdirSync(folder);
  expect(names.length).toBeGreaterThan(10);
  for (const name of names) {
    const text = JSON.parse(readFileSync(join(folder, name, 'house.json'), 'utf8'));
    const file = readFileSync(join(folder, name, 'modules.bin'));
    expect(parseModules(file.buffer.slice(file.byteOffset, file.byteOffset + file.length)).map((mesh) => mesh.name)).toEqual(text.modules);
    expect(text.source).toContain('Datenlizenz');
  }
});

test('alle eingebauten Bausätze lassen sich lesen und ergeben etwas zum Ansehen', () => {
  const folder = join(root, 'kit-app', 'public', 'builtin');
  const names = readdirSync(folder, { withFileTypes: true }).filter((entry) => entry.isDirectory() && entry.name !== 'Houses').map((entry) => entry.name);
  expect(names).toEqual(expect.arrayContaining(RULES.regions.map((region) => region.id)));
  for (const name of names) {
    const text = parseKit(readFileSync(join(folder, name, 'kit.json'), 'utf8'));
    const file = readFileSync(join(folder, name, 'modules.bin'));
    const meshes = parseModules(file.buffer.slice(file.byteOffset, file.byteOffset + file.length));
    expect(meshes.map((mesh) => mesh.name).sort()).toEqual([...text.modules].sort());
    for (const mesh of meshes) expect(Math.max(...mesh.indices)).toBeLessThan(mesh.corners.length / 12);
    expect(findMissing(text), name).toEqual([]);
    if (text.type === 'structure') {
      expect(new Set(buildStructures(text, 13, 3, 1).map((part) => part.module)), name).toEqual(new Set(text.modules));
      continue;
    }
    if (text.type === 'quay') {
      expect(new Set(buildQuay(text, sampleShore(text.width, 9), 1).map((part) => part.module)).size).toBe(text.modules.length);
      continue;
    }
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
