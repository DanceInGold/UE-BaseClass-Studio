/** Dieselben Häuser wie in Blender (layout.py), und damit wie im Spiel: das vergleicht scripts/test/building-kit.test.mjs. */
import { spawnSync } from 'node:child_process';
import { readdirSync, readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { expect, test } from 'vitest';
import { addOverhangs, cleanName, freeName, ownFloor, parseKit, parseModules, removeModules } from '../src/kitFile.ts';
import { sampleHouse, streetParts } from '../src/kits.ts';
import { buildHouse, findMissing, hash01, pickKit, RowSteps, sizeHouse } from '../src/layout.ts';
import { buildQuay, layoutQuay, sampleShore } from '../src/quay.ts';
import { pickModule } from '../src/layout.ts';
import { buildStructures } from '../src/structure.ts';
import { RULES } from '../src/rules.ts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const python = ['python3', 'python'].find((command) => spawnSync(command, ['--version']).status === 0);

function kit(flat) {
  const slots = ['Wall', 'Window', 'Door', 'Corner', 'Foot', 'Top', ...(flat ? ['Shop', 'Flat', 'Edge'] : ['Roof2', 'Roof3', 'Roof4', 'RoofEnd2', 'RoofEnd4'])];
  return { width: flat ? 400 : 300, height: flat ? 360 : 340, flat, share: 1, wide: [2, 5], deep: [2, flat ? 6 : 4], floors: [2, 5], type: 'house', regions: [], kinds: [], modules: ['Window_B', ...slots.map((slot) => `${slot}_A`)], verge: 1, step: 0, step_houses: 5 };
}

test.skipIf(!python)('baut dieselben Häuser wie Blender', () => {
  const { stdout, stderr } = spawnSync(python, [join(root, 'scripts', 'test', 'building-kit-layout.py'), join(root, 'blender', 'bcs_building_kit')], { encoding: 'utf8', maxBuffer: 1 << 26 });
  expect(stderr).toBe('');
  const wanted = stdout.trim().split(/\r?\n/).filter((line) => !line.startsWith('slot '));
  const plain = (line) => line.replace(/-0\.000/g, '0.000');
  const lines = [];
  // Eigenes Erdgeschoss, eigenes oberstes Geschoss und ein weiter Überstand
  const floors = { ...kit(false), verge: 1.5 };
  floors.modules = [...floors.modules, ...['WindowB', 'GroundWindow', 'GroundCorner', 'TopWall', 'TopWindowB', 'RoofEndOpen2', 'RoofEndOpen4'].map((slot) => `${slot}_A`)];
  for (const [name, one] of [['Giebel', kit(false)], ['Flach', kit(true)], ['Geschosse', floors]]) {
    for (let seed = 0; seed < 40; seed++) {
      const house = { ...sizeHouse(one, hash01(seed, 0, 7), hash01(seed, 1, 7), 1 + (seed % 7), seed % 3 === 0, seed * 37), freeRight: seed % 2 === 0, freeLeft: seed % 3 === 0, lowRight: seed % 5 === 0, lowLeft: seed % 7 === 0 };
      lines.push(`house ${name} ${house.wide} ${house.deep} ${house.floors}`);
      for (const part of buildHouse(one, house)) lines.push(`${part.module} ${part.x.toFixed(3)} ${part.y.toFixed(3)} ${part.z.toFixed(3)} ${part.yaw / 90} ${(part.along ?? 1).toFixed(2)}`);
    }
  }
  const steps = new RowSteps();
  for (let index = 0; index < 40; index++) lines.push(`step ${steps.next(index < 20 ? 120 : -250, 4, index % 11 !== 7).toFixed(1)}`);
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

const readBuiltin = (name) => {
  const folder = join(root, 'kit-app', 'public', 'builtin', name);
  const file = readFileSync(join(folder, 'modules.bin'));
  return { text: parseKit(readFileSync(join(folder, 'kit.json'), 'utf8')), modules: file.buffer.slice(file.byteOffset, file.byteOffset + file.length) };
};

test('Module löschen und Geschosse eigens gestalten, ohne die anderen anzufassen', () => {
  const kit = readBuiltin('North');
  kit.text.paint = [{ module: 'Wall_A', slot: 'BCS_Surface:0', material: 'Putz' }, { module: '', slot: 'BCS_Surface:5', material: 'Glas' }];
  const before = parseModules(kit.modules);
  const less = removeModules(kit, ['Corner_A', 'Wall_A']);
  expect(less.text.modules).toEqual(kit.text.modules.filter((name) => name !== 'Corner_A' && name !== 'Wall_A'));
  expect(less.text.paint).toEqual([kit.text.paint[1]]);
  expect(parseModules(less.modules)).toEqual(before.filter((mesh) => less.text.modules.includes(mesh.name)));
  // Ohne Hausecke steht dort nichts, ohne Wand baut das Spiel nichts
  expect(buildHouse(removeModules(kit, ['Corner_A']).text, sampleHouse(kit.text)).some((part) => part.module.includes('Corner'))).toBe(false);
  expect(findMissing(less.text)).toEqual(['Wand']);

  const top = ownFloor(kit, 'top');
  const added = top.text.modules.slice(kit.text.modules.length);
  expect(added.sort()).toEqual(['TopCorner_A', 'TopWall_A', 'TopWindowB_A', 'TopWindow_A']);
  expect(top.text.paint).toContainEqual({ module: 'TopWall_A', slot: 'BCS_Surface:0', material: 'Putz' });
  const meshes = new Map(parseModules(top.modules).map((mesh) => [mesh.name, mesh]));
  expect({ ...meshes.get('TopWall_A'), name: 'Wall_A' }).toEqual(before.find((mesh) => mesh.name === 'Wall_A'));
  expect(ownFloor(top, 'top').text.modules).toEqual(top.text.modules);
  const house = { ...sampleHouse(kit.text), floors: 3 };
  const at = (floor) => new Set(buildHouse(top.text, house).filter((part) => part.z === floor * kit.text.height && /Wall|Window/.test(part.module)).map((part) => part.module.startsWith('Top')));
  expect([at(0), at(1), at(2)]).toEqual([new Set([false]), new Set([false]), new Set([true])]);
});

test('Giebel mit Überstand: eingebaute bekommen ihr Gegenstück, andere werden verlängert', () => {
  const full = readBuiltin('Nordic');
  const open = full.text.modules.filter((name) => name.startsWith('RoofEndOpen'));
  const old = removeModules(full, open);
  const again = addOverhangs(old, [readBuiltin('North').modules, full.modules]);
  expect(again.short).toEqual([]);
  expect([...again.text.modules].sort()).toEqual([...full.text.modules].sort());
  const reach = (files, name) => Math.max(...parseModules(files.modules).find((mesh) => mesh.name === name).corners.filter((_, index) => index % 12 === 1));
  expect(reach(again, 'RoofEndOpen2_A')).toBeCloseTo(reach(full, 'RoofEndOpen2_A'), 3);
  const longer = addOverhangs(old, []);
  expect(reach(old, 'RoofEnd2_A')).toBeLessThan(45);
  expect(reach(longer, 'RoofEndOpen2_A')).toBeCloseTo(50, 2);
  expect(reach(longer, 'RoofEnd2_A')).toBe(reach(old, 'RoofEnd2_A'));
});

test('Straße: beide Giebel eines Hauses gleich, versetzte Häuser immer in dieselbe Richtung', () => {
  const { text } = readBuiltin('Nordic');
  const at = (step) => streetParts({ ...text, step, step_houses: 40 }, 'Nordic', 'Home', 24, 3).parts.filter((part) => part.module.startsWith('Door')).map((part) => part.x);
  const line = at(0);
  expect(new Set(line.map((x) => x.toFixed(2))).size).toBe(1);
  const moves = at(30).slice(1).map((x, index) => x - at(30)[index]);
  const ends = streetParts(text, 'Nordic', 'Home', 24, 3).parts.filter((part) => part.module.startsWith('RoofEnd'));
  const joined = moves.filter((move) => Math.abs(move - 30) < 0.01).length;
  expect(joined).toBeGreaterThan(8);
  // Je Haus zwei Giebel hintereinander: immer dieselbe Art, und eine freie Seite genügt für den Überstand
  const pairs = ends.filter((_, index) => index % 2 === 0).map((end, index) => [end, ends[index * 2 + 1]]);
  expect(pairs.length).toBe(24);
  for (const [right, left] of pairs) expect(right.module.startsWith('RoofEndOpen')).toBe(left.module.startsWith('RoofEndOpen'));
  const open = pairs.filter(([right]) => right.module.startsWith('RoofEndOpen'));
  expect(open.length).toBeGreaterThan(24 - joined);
  // Am gleich hohen Nachbarhaus endet das Dach vor dem nächsten
  const tight = open.flat().filter((part) => part.along === 0.2).length;
  expect(tight).toBeGreaterThan(0);
  expect(open.every((pair) => pair.some((part) => part.along !== 0.2))).toBe(true);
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
