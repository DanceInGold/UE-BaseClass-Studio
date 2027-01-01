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
import { buildings, STYLE_WALL } from '../living-world/buildings.mjs';
import { harbor } from '../living-world/harbor.mjs';
import { KIND } from '../living-world/mesh.mjs';
import { builtinKits } from '../lib/builtin-kits.mjs';
import { knownHouses } from '../lib/known-houses.mjs';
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
  // Das Muster läuft über die Module durch, im Spiel wie in der Vorschau. Was sich bewegt, hat keine Region
  assert.match(painted, /'World', g\.repeating\(/);
  assert.match(painted, /'Data', g\.data\(3, True\)/);
  const place = readFileSync(join(python, 'hlsl', 'painted_uv.hlsl'), 'utf8');
  const shown = readFileSync(join(here, '..', '..', 'kit-app', 'src', 'painted.ts'), 'utf8');
  assert.match(place, /Info\.x > 0\.5 && Data\.z >= 1\.0/);
  for (const [text, limit] of [[place, /abs\(N\.z\) > ([\d.]+)/], [shown, /abs\(pN\.z\) > ([\d.]+)/]]) assert.equal(text.match(limit)[1], '0.97');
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
    const region = path.split('/')[1];
    // Kaimauer, Kräne oder Wahrzeichen sieht von fern niemand als Haus
    if (!path.endsWith('.bin') || !(region in STYLE_WALL)) continue;
    writeFileSync(join(work, 'surface.bin'), content);
    const found = spawnSync(python3, [join(here, 'building-kit-import.py'), python, join(work, 'surface.bin'), 'surface'], { encoding: 'utf8' });
    assert.equal(Number(found.stdout.split(' ')[0]), STYLE_WALL[region], `${region} ${found.stdout} ${found.stderr}`);
    assert.ok([KIND.tile, KIND.slate, KIND.glazed, KIND.metal, KIND.flat, KIND.concrete].includes(Number(found.stdout.split(' ')[1])), `${region}: Dach ${found.stdout}`);
  }
});

test('Jedes Bauwerk, das das Spiel aufstellt, lässt sich im Gebäude-Studio öffnen und ersetzen', () => {
  const slots = rules.slots.filter((slot) => slot.type === 'structure');
  const slotOf = (model) => model.replace(/^SM_LW_/, '').replace(/^Containers_.*/, 'Containers').replace(/^Landmark_/, 'Landmark');
  const shapes = new Map();
  for (const { name, mesh } of [...buildings(), ...harbor()]) if (slots.some(({ id }) => id === slotOf(name))) shapes.set(name, mesh.bounds());
  // Die Größen in rules.json sind die der eingebauten Modelle
  // Neues ersetzt nichts Eingebautes und hat deshalb auch kein Vorbild
  const replaced = slots.filter(({ extra }) => !extra);
  assert.deepEqual(slots.filter(({ extra }) => extra).map(({ id }) => id), ['HarbourExtra']);
  for (const { id, low, high } of replaced) {
    const own = [...shapes].filter(([name]) => slotOf(name) === id).map(([, box]) => box);
    assert.ok(own.length, id);
    const wide = [0, 1, 2].map((axis) => [Math.min(...own.map((box) => box.lo[axis])), Math.max(...own.map((box) => box.hi[axis]))]);
    wide.forEach(([from, to], axis) => assert.ok(Math.abs(from - low[axis]) < 2 && Math.abs(to - high[axis]) < 2, `${id}: ${wide}`));
  }
  // Alles aus harbor.mjs und jedes Wahrzeichen und Hochhaus hat einen Platz. Das Windrad stellt das Spiel nirgends auf
  const known = new Set(replaced.map(({ id }) => id));
  for (const { name } of [...harbor(), ...buildings().filter(({ name }) => /^SM_LW_(Landmark|Tower)/.test(name))]) assert.ok(known.has(slotOf(name)) || name.includes('Turbine'), `${name} fehlt im Gebäude-Studio`);
  const planner = readFileSync(join(runtime, 'TownPlanner.h'), 'utf8');
  assert.ok(!planner.includes('Turbine'), 'Das Windrad steht jetzt im Spiel und braucht einen Platz im Gebäude-Studio');
  const kits = builtinKits().filter(({ path }) => path.endsWith('.json')).map(({ content }) => JSON.parse(content));
  const shown = new Set(kits.filter((kit) => kit.type === 'structure').flatMap((kit) => kit.modules.map((module) => module.split('_')[0])));
  assert.deepEqual([...known].filter((id) => !shown.has(id)), []);
});

test('Bekannte echte Gebäude: Lage, Vorlage und Rohbau stimmen mit der Karte überein', () => {
  const cities = join(plugin, 'Resources', 'cities');
  const list = JSON.parse(readFileSync(join(cities, 'hamburg.json'), 'utf8'));
  const files = knownHouses(list, readFileSync(join(cities, 'hamburg.bcscity')));
  assert.equal(files.length, list.houses.length * 3);
  for (const [id, latitude, longitude, name] of list.houses) {
    const read = (file) => files.find(({ path }) => path === `Houses/${id}/${file}`).content;
    const [house, template] = [JSON.parse(read('house.json')), JSON.parse(read('template.json'))];
    assert.deepEqual([house.building, house.name, template.name, house.yaw], [id, name, name, template.yaw]);
    assert.ok(Math.abs(template.latitude - latitude) < 2e-6 && Math.abs(template.longitude - longitude) < 2e-6, name);
    assert.ok(template.walls.length > 3 && template.roof.length > 1, name);
    for (const index of [...template.walls.flatMap((wall) => wall.top), ...template.roof.flat()]) assert.ok(index < template.points.length, name);
    assert.ok(read('modules.bin').length > 1000, name);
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
  const cities = join(plugin, 'Resources', 'cities');
  const houses = knownHouses(JSON.parse(readFileSync(join(cities, 'hamburg.json'), 'utf8')), readFileSync(join(cities, 'hamburg.bcscity')));
  writeFileSync(join(work, 'template.json'), houses.find(({ path }) => path.endsWith('/template.json')).content);
  const { stdout, stderr } = spawnSync(withBlender, [join(here, 'building-kit-blender.py'), join(work, 'blender')], { encoding: 'utf8', env: { ...process.env, BCS_BUILTIN: join(work, 'builtin'), BCS_TEMPLATE: join(work, 'template.json') } });
  assert.match(stdout, /BCS_OK/, stdout + stderr);
});
