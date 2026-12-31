/**
 * Eigene Gebäude-Module: Blender-Plugin (blender/bcs_building_kit), Hausbau im Spiel (HouseLayout.h) und das Einlesen in
 * Unreal (kits.py) müssen dieselben Regeln benutzen. Alles ohne Unreal, mit echtem Blender nur, wenn Python bpy kennt.
 */
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { after, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { STYLE_WALL } from '../living-world/buildings.mjs';
import { KIND } from '../living-world/mesh.mjs';
import { builtinKits } from '../lib/builtin-kits.mjs';
import { addonEntries, blenderPlaces, newestFirst } from '../lib/blender.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const root = join(here, '..', '..');
const addon = join(root, 'blender', 'bcs_building_kit');
const plugin = join(root, 'plugin', 'BcsLivingWorld');
const runtime = join(plugin, 'Source', 'BcsLivingWorld', 'Public');
const python = join(plugin, 'Content', 'Python', 'bcs_living_world');
const rules = JSON.parse(readFileSync(join(addon, 'rules.json'), 'utf8'));
const work = mkdtempSync(join(tmpdir(), 'bcs-kit-'));
after(() => rmSync(work, { recursive: true, force: true }));

const works = (command, ...args) => spawnSync(command, args).status === 0;
const cxx = [process.env.CXX, 'g++', 'clang++'].filter(Boolean).find((c) => works(c, '--version'));
const python3 = ['python3', 'python'].find((c) => works(c, '--version'));
const withBlender = [process.env.BCS_BPY, python3].filter(Boolean).find((c) => works(c, '-c', 'import bpy'));
const lines = (text) => text.trim().split(/\r?\n/);

test('Häuser aus eigenen Modulen: Orte im Spiel halten die Grenzen des Bausatzes ein, Vorschau in Blender baut dasselbe Haus', { skip: cxx ? false : 'kein C++-Compiler' }, (t) => {
  const binary = join(work, process.platform === 'win32' ? 'kit.exe' : 'kit');
  const built = spawnSync(cxx, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-Wno-unknown-warning-option', '-I', runtime, join(here, 'building-kit.cpp'), '-o', binary], { encoding: 'utf8' });
  assert.equal(built.status, 0, built.stderr);
  const towns = spawnSync(binary, { encoding: 'utf8' });
  assert.equal(towns.status, 0, towns.stdout + towns.stderr);
  if (!python3) return t.diagnostic('kein Python, Vergleich mit Blender fällt aus');
  const big = { encoding: 'utf8', maxBuffer: 1 << 26 };
  const game = lines(spawnSync(binary, ['houses'], big).stdout);
  const blender = spawnSync(python3, [join(here, 'building-kit-layout.py'), addon], big);
  assert.equal(blender.status, 0, blender.stderr);
  const preview = lines(blender.stdout);
  assert.equal(preview.length, game.length);
  // -0.000 ist je nach Compiler 0.000
  const plain = (line) => line.replace(/-0\.000/g, '0.000');
  game.forEach((line, i) => assert.equal(plain(preview[i]), plain(line), `Zeile ${i + 1}`));
  // Kaimauern: Auf die letzte Stelle dürfen Winkelfunktionen abweichen
  const [wall, shown] = [spawnSync(binary, ['quays'], big), spawnSync(python3, [join(here, 'building-kit-layout.py'), addon, 'quays'], big)].map(({ stdout }) => lines(stdout).map((line) => line.split(' ')));
  assert.ok(wall.length > 100 && wall.length === shown.length, `${wall.length} und ${shown.length} Teile`);
  wall.forEach((part, i) => part.forEach((value, at) => assert.ok(at ? Math.abs(value - shown[i][at]) < 0.011 : value === shown[i][at], `Teil ${i + 1}: ${part} ${shown[i]}`)));
});

test('Regionen, Gebäudearten und Oberflächen heißen in Blender, im Spiel und beim Einlesen gleich', () => {
  const header = readFileSync(join(runtime, 'BcsBuildingKit.h'), 'utf8');
  const values = (name) => [...header.match(new RegExp(`enum class ${name}[^{]*\\{([^}]*)\\}`))[1].matchAll(/^\s*(\w+) UMETA/gm)].map((m) => m[1]);
  assert.deepEqual(rules.regions.map((r) => r.id), values('EBcsTownStyle'));
  assert.deepEqual(rules.kinds.map((k) => k.id), values('EBcsBuildingKind'));
  for (const surface of rules.surfaces) assert.equal(KIND[surface.id], surface.kind, surface.id);
  const kits = readFileSync(join(python, 'kits.py'), 'utf8');
  for (const { id } of [...rules.regions, ...rules.kinds]) assert.match(kits, new RegExp(`'${id}': '${id.toUpperCase()}'`));
  const format = Number(kits.match(/^FORMAT = (\d+)/m)[1]);
  assert.equal(Number(readFileSync(join(addon, 'export.py'), 'utf8').match(/^FORMAT = (\d+)/m)[1]), format);
  assert.equal(rules.format, format);
  // Ein Haus in der Stadt hat von fern dieselbe Wand wie seine Module
  const far = readFileSync(join(runtime, 'RealHouses.h'), 'utf8').match(/StyleWalls\[\] = \{([^}]*)\}/)[1].split(',').map((v) => Number(v.replace('.f', '')));
  assert.deepEqual(far, rules.regions.map((r) => STYLE_WALL[r.id]));
  // Python darf in Unreal nur setzen, was sich auch bearbeiten lässt
  for (const [, name] of kits.match(/def _kit\([\s\S]*?\n    return kit/)[0].matchAll(/'(\w+)'(?:: |\] = )/g)) {
    if (!name) continue;
    const property = name.split('_').map((w) => w[0].toUpperCase() + w.slice(1)).join('');
    assert.match(header, new RegExp(`UPROPERTY\\(EditAnywhere[^\\n]*\\n\\t[^\\n]* b?${property}\\b`), property);
  }
  // Was kits.py an das Material gibt, kennt M_LW_Module
  const module = readFileSync(join(python, 'materials.py'), 'utf8').match(/def module\(g\):[\s\S]*?\ndef /)[0];
  for (const name of ['Color', 'Roughness', 'Metallic', 'Emission']) assert.match(module, new RegExp(`mixed\\('${name}'`));
  assert.match(module, /sample\('NormalMap'/);
  // Dasselbe für die Materialien aus dem Gebäude-Studio
  const source = readFileSync(join(python, 'materials.py'), 'utf8');
  const painted = source.match(/def painted\(g\):[\s\S]*?\ndef /)[0];
  const paint = readFileSync(join(python, 'paint.py'), 'utf8');
  for (const name of ['Tint', 'Size', 'ColorMap', 'NormalMap', 'OrmMap', 'UseColorMap', 'UseOrmMap']) assert.ok(painted.includes(`'${name}'`), name);
  for (const [, name] of paint.matchAll(/_parameter_value\(made, '(\w+)',/g)) assert.ok(painted.includes(`'${name}'`), name);
  for (const [, name] of paint.matchAll(/^ {4}'\w+': \('(\w+)', /gm)) assert.ok(painted.includes(`'${name}Map'`), name);
  assert.match(source, /\('M_LW_Painted', painted\)/);
});

test('Unreal liest einen Bausatz ein: Module, Materialien, Regeln, einmal je Übergabe und nie während Play', (t) => {
  if (!python3) return t.skip('kein Python');
  const project = join(work, 'project');
  const kit = join(project, 'BuildingKits', 'Probe');
  mkdirSync(join(kit, 'textures'), { recursive: true });
  const modules = ['Door_A', 'Wall_A', 'Window_A'];
  const text = Buffer.from(JSON.stringify({ meshes: modules.map((name) => ({ name, vertices: 0, offset: 0, sections: [] })) }));
  const length = Buffer.alloc(4);
  length.writeUInt32LE(text.length);
  writeFileSync(join(kit, 'modules.bin'), Buffer.concat([Buffer.from('BCSLW001'), length, text]));
  writeFileSync(join(kit, 'textures', 'Putz.png'), 'png');
  writeFileSync(join(kit, 'kit.json'), JSON.stringify({
    format: 1, name: 'Probe', modules, width: 300, height: 340, flat: false, share: 1, wide: [2, 5], deep: [2, 4], floors: [2, 5], regions: ['North'], kinds: ['Warehouse'], towns: ['Hamburg'],
    materials: [{ name: 'M_Putz', color: [1, 0.5, 0.2], roughness: 0.25, metallic: 0, emission: [0, 0, 0], textures: { color: 'Putz.png', normal: 'Putz.png' } }],
  }));
  const { stdout, stderr } = spawnSync(python3, [join(here, 'building-kit-import.py'), python, project], { encoding: 'utf8' });
  assert.match(stdout, /BCS_OK/, stderr);
  // Von fern zeigt ein Haus die Oberfläche, die nah die größte Fläche hat
  for (const { path, content } of builtinKits()) {
    // Eine Kaimauer sieht von fern niemand als Haus
    if (!path.endsWith('.bin') || path.includes('/Quay/')) continue;
    const region = path.split('/')[1];
    writeFileSync(join(work, 'surface.bin'), content);
    const found = spawnSync(python3, [join(here, 'building-kit-import.py'), python, join(work, 'surface.bin'), 'surface'], { encoding: 'utf8' });
    assert.equal(Number(found.stdout.split(' ')[0]), STYLE_WALL[region], `${region} ${found.stdout} ${found.stderr}`);
    assert.ok([KIND.tile, KIND.slate, KIND.glazed, KIND.metal, KIND.flat, KIND.concrete].includes(Number(found.stdout.split(' ')[1])), `${region}: Dach ${found.stdout}`);
  }
});

test('Eigene Texturen: Oberfläche und Region aus den Ordnern, die Liste für das Material findet die richtigen', (t) => {
  if (!python3) return t.skip('kein Python');
  const script = join(here, 'house-textures.py');
  const run = (...more) => spawnSync(python3, [script, python, join(work, 'textures'), ...more], { encoding: 'utf8' });
  const { stdout, stderr } = run();
  assert.match(stdout, /BCS_OK/, stderr);
  const { surfaces, regions, width, listed } = JSON.parse(run('names').stdout);
  // Dieselben Nummern wie im Material, dieselben Regionen wie in Blender (ohne den Stil Modern) in der Reihenfolge des Spiels
  const kinds = new Set(Object.values(KIND));
  for (const [name, kind] of Object.entries(surfaces)) assert.ok(kinds.has(kind), name);
  assert.deepEqual(regions, rules.regions.slice(0, 8).map((r) => r.label));
  const shader = readFileSync(join(python, 'hlsl', 'surface.hlsl'), 'utf8');
  assert.ok(shader.includes(`int3(Pick % ${width}, ${listed} + Pick / ${width}, 0)`) && shader.includes(`int3(Set, ${listed - 1}, 0)`));
  assert.match(readFileSync(join(python, 'hlsl', 'building.hlsl'), 'utf8'), /\n\/\/SURFACE\n/);
});

test('pnpm blender: findet Blender unter Windows und macOS, das Plugin ist vollständig', () => {
  assert.deepEqual(newestFirst(['Blender 4.2', 'Blender 5.1', 'Blender 4.10']), ['Blender 5.1', 'Blender 4.10', 'Blender 4.2']);
  const folder = join(work, 'Programme');
  for (const version of ['Blender 4.2', 'Blender 5.1']) mkdirSync(join(folder, 'Blender Foundation', version), { recursive: true });
  assert.equal(blenderPlaces({ platform: 'win32', env: { ProgramFiles: folder } })[0], join(folder, 'Blender Foundation', 'Blender 5.1', 'blender.exe'));
  mkdirSync(join(work, 'Applications', 'Blender.app'), { recursive: true });
  assert.ok(blenderPlaces({ platform: 'darwin', env: {}, home: work }).includes(join(work, 'Applications', 'Blender.app', 'Contents', 'MacOS', 'Blender')));
  const entries = addonEntries(addon, 'C:\\Unreal\\ShipTest');
  const names = entries.map((e) => e.path);
  for (const file of readdirSync(addon).filter((f) => /\.(py|toml)$/.test(f))) assert.ok(names.includes(file), file);
  // Jede Region bringt ihre eingebauten Teile zum Öffnen mit, mit allem, was ein Haus braucht
  for (const { id } of rules.regions) {
    const kit = JSON.parse(entries.find((e) => e.path === `builtin/${id}/kit.json`).content);
    assert.ok(names.includes(`builtin/${id}/modules.bin`));
    assert.match(kit.name, /^[A-Za-z0-9_]+$/);
    for (const slot of ['Wall', 'Window', 'Door', kit.flat ? 'Flat' : 'Roof3']) assert.ok(kit.modules.includes(`${slot}_A`), `${id} ${slot}`);
  }
  assert.ok(names.includes('rules.json') && !names.some((n) => n.includes('__pycache__')));
  assert.equal(JSON.parse(entries.at(-1).content).project, 'C:\\Unreal\\ShipTest');
  // Blender nimmt ein Plugin nur mit kurzen Texten ohne Punkt am Ende an
  const manifest = readFileSync(join(addon, 'blender_manifest.toml'), 'utf8');
  for (const key of ['tagline', 'files']) {
    const text = manifest.match(new RegExp(`^${key} = "(.*)"$`, 'm'))[1];
    assert.ok(text.length <= 64 && /[\p{L}\d)]$/u.test(text), text);
  }
});

test('In echtem Blender: Beispiel, Prüfung, Übergabe und alle Bausätze des Spiels wieder öffnen', { skip: withBlender ? false : 'Python kennt bpy nicht (BCS_BPY=<python mit bpy>)' }, () => {
  for (const { path, content } of builtinKits()) {
    mkdirSync(dirname(join(work, path)), { recursive: true });
    writeFileSync(join(work, path), content);
  }
  const { stdout, stderr } = spawnSync(withBlender, [join(here, 'building-kit-blender.py'), join(work, 'blender')], { encoding: 'utf8', env: { ...process.env, BCS_BUILTIN: join(work, 'builtin') } });
  assert.match(stdout, /BCS_OK/, stdout + stderr);
});
