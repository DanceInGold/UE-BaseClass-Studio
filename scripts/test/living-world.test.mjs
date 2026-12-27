/**
 * Lebendige Welt (plugin/BcsLivingWorld): die Teile, die ohne Unreal prüfbar sind.
 */
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { after, before, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { allMeshes } from '../living-world/generate.mjs';
import { outdated, systems } from '../living-world/settings.mjs';
import { collect, installNinja, removeNinja, WANTED } from '../living-world/ninja.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const plugin = join(root, 'plugin', 'BcsLivingWorld');
const read = (...parts) => readFileSync(join(plugin, ...parts), 'utf8');
const runtime = join(plugin, 'Source', 'BcsLivingWorld');
const code = ['Private', 'Public'].flatMap((d) => readdirSync(join(runtime, d)).map((f) => read('Source', 'BcsLivingWorld', d, f))).join('\n');
const python = read('Content', 'Python', 'bcs_living_world', 'materials.py');
const work = mkdtempSync(join(tmpdir(), 'bcs-living-'));
let meshes;
before(() => { meshes = allMeshes(); });
after(() => rmSync(work, { recursive: true, force: true }));

test('Modelle sind heil: Zahlen gültig, Dreiecke zeigen auf vorhandene Ecken, Namen eindeutig', () => {
  assert.equal(new Set(meshes.map((m) => m.name)).size, meshes.length);
  for (const { name, mesh } of meshes) {
    assert.ok(mesh.triangleCount > 0, name);
    for (const list of [mesh.positions, mesh.normals, mesh.uv0, mesh.uv1, mesh.uv2]) assert.ok(list.every(Number.isFinite), name);
    assert.ok(mesh.indices.every((i) => i >= 0 && i < mesh.vertexCount), name);
  }
});

test('Jedes Modell hat ein Material, und jedes Material, das der C++-Teil lädt, wird gebaut', () => {
  const made = new Set([...python.matchAll(/\('(M_LW_\w+)', \w+\)/g)].map((m) => m[1]));
  for (const { name, material } of meshes) assert.ok(made.has(`M_LW_${material}`), `${name}: M_LW_${material}`);
  for (const [, name] of code.matchAll(/TEXT\("(M_LW_\w+)"\)/g)) assert.ok(made.has(name), name);
});

test('Jedes Modell, das der C++-Teil mit festem Namen lädt, gibt es', () => {
  const names = new Set(meshes.map((m) => m.name));
  for (const [, name] of code.matchAll(/TEXT\("(SM_LW_\w+)"\)/g)) if (!name.endsWith('_')) assert.ok(names.has(name), name);
});

test('Jeder Wert, den der C++-Teil an ein Material gibt, kommt dort auch an', () => {
  const known = new Set([...python.matchAll(/(?:scalar|vector|texture_parameter)\('(\w+)'/g)].map((m) => m[1]));
  for (const [, name] of code.matchAll(/Set(?:Vector|Scalar|Texture)ParameterValue\(TEXT\("(\w+)"\)/g)) assert.ok(known.has(name), name);
});

test('Shader: Ein struct sieht die Hilfen drumherum nicht und muss sie selbst tragen, sonst baut Unreal das Material nicht', () => {
  const folder = join(plugin, 'Content', 'Python', 'bcs_living_world', 'hlsl');
  for (const file of readdirSync(folder)) {
    for (const [, name, body] of readFileSync(join(folder, file), 'utf8').matchAll(/struct (\w+)\s*\{([\s\S]*?)\n\};/g)) {
      if (name !== 'FLw' && /\bLw\./.test(body)) assert.match(body, /\n\tFLw Lw;/, `${file}: ${name}`);
    }
  }
});

test('Plugin läuft unter Windows und macOS: keine Plattform ausgeschlossen, keine Skripte für nur eine', () => {
  const file = JSON.parse(read('BcsLivingWorld.uplugin'));
  for (const module of file.Modules) assert.ok(!module.PlatformAllowList && !module.PlatformDenyList && !module.WhitelistPlatforms);
  assert.ok(file.CanContainContent);
});

test('Alles zum Testen fehlt in der fertigen Version, und eine Log-Funktion gibt es', () => {
  assert.match(code, /void LogLivingWorldState\(\)|void Log\w+\(/);
  assert.match(read('Source', 'BcsLivingWorld', 'Private', 'LivingDebug.cpp'), /#if !UE_BUILD_SHIPPING/);
  const own = systems().map((s) => s.console);
  for (const [, name] of code.matchAll(/TEXT\("(bcs\.[\w.]+)"\)/g)) assert.ok(['bcs.LivingWorld', ...own].includes(name.replace(/\.\w+$/, '')), name);
});

test('Jedes System: eigener Schalter, eigene Befehle, Debug und Log', () => {
  for (const s of systems()) {
    const body = read('Source', 'BcsLivingWorld', 'Private', `${s.component}.cpp`);
    for (const command of ['Enable', 'List', 'Debug']) assert.ok(body.includes(`TEXT("${s.console}.${command}")`), `${s.console}.${command}`);
    assert.match(body, /#if !UE_BUILD_SHIPPING/);
    assert.match(read('Source', 'BcsLivingWorld', 'Public', `${s.component}.h`), /public UBcsLivingSystem/);
  }
  assert.match(read('Source', 'BcsLivingWorld', 'Public', 'BcsLivingSystem.h'), /UFUNCTION\(BlueprintCallable[^\n]*\n\tvoid LogSystem\(\) const;/);
});

test('Werte der Systeme: höchstens vier wichtige, jeder sagt, was er verändert und was nicht', () => {
  for (const s of systems()) {
    assert.ok(s.settings.filter((v) => v.group === 'important').length <= 4, s.id);
    for (const v of s.settings) {
      const at = `${s.id}.${v.id}`;
      assert.ok(v.text && v.changes.length && v.same.length, at);
      assert.ok((v.hints ?? []).length <= 1, `${at}: LivingSettingTexts.h kennt nur einen Hinweis`);
      if (v.type !== 'number') continue;
      assert.ok(v.min <= v.default && v.default <= v.max, at);
      // Was die App nicht zeichnen kann, sagt stattdessen, warum
      if (v.unseen) continue;
      assert.equal(v.looks?.length, 3, `${at}: drei Bilder`);
      for (const look of v.looks) assert.ok(look.value >= v.min && look.value <= v.max, at);
    }
  }
});

test('Beschreibung der Werte: Unreal, F10 und Anleitung sind auf dem Stand (sonst pnpm living-world:settings)', () => {
  assert.deepEqual(outdated().map(([file]) => file), []);
});

test('Umgezogene Werte: Was früher am Actor stand, geht beim Laden an die neue Stelle und danach nie wieder', () => {
  const header = read('Source', 'BcsLivingWorld', 'Public', 'BcsLivingWorldActor.h');
  const body = read('Source', 'BcsLivingWorld', 'Private', 'BcsLivingWorldActor.cpp');
  const load = body.slice(body.indexOf('::PostLoad()'), body.indexOf('::BeginPlay()'));
  const old = [...header.matchAll(/UPROPERTY\(\)\n\t\w+ (\w+_DEPRECATED) = /g)].map((m) => m[1]);
  assert.ok(old.length >= 13);
  // Der Umzug leert den alten Platz
  assert.match(load, /New = Old;\s+Old = Usual;/);
  for (const name of old) {
    assert.match(load, new RegExp(`Move(?:Km)?\\(${name}, Fresh->${name}, \\w+->[\\w.]+\\);`), name);
  }
});

test('Installation kopiert nur das Plugin und behält, was der Editor schon gebaut hat', () => {
  const project = join(work, 'Test');
  mkdirSync(join(project, 'Source'), { recursive: true });
  writeFileSync(join(project, 'Test.uproject'), '{ "EngineAssociation": "5.8" }');
  writeFileSync(join(project, 'Source', 'TestEditor.Target.cs'), '');
  const run = () => spawnSync(process.execPath, [join(root, 'scripts', 'living-world.mjs'), project, '--copy-only'], { encoding: 'utf8', env: { ...process.env, BCS_OUT: join(work, 'out') } });
  const first = run();
  assert.equal(first.status, 0, first.stderr);
  const target = join(project, 'Plugins', 'BcsLivingWorld');
  for (const file of ['BcsLivingWorld.uplugin', 'Resources/models.bin', 'Resources/textures.bin', 'Content/Python/init_unreal.py']) assert.ok(existsSync(join(target, file)), file);
  mkdirSync(join(target, 'Content', 'Generated'), { recursive: true });
  writeFileSync(join(target, 'Content', 'Generated', 'built.json'), '{}');
  const second = run();
  assert.equal(second.status, 0, second.stderr);
  assert.ok(existsSync(join(target, 'Content', 'Generated', 'built.json')));
  assert.deepEqual(readdirSync(project).sort(), ['Plugins', 'Saved', 'Source', 'Test.uproject']);
});

test('FluidNinja LIVE: nur die nötigen Dateien kommen mit, und nur die gehen wieder weg', () => {
  const content = join(work, 'Ninja', 'Content');
  const put = (file, text) => { mkdirSync(dirname(join(content, file)), { recursive: true }); writeFileSync(join(content, file), text); };
  put('FluidNinjaLive/NinjaLive.uasset', 'x\0/Game/FluidNinjaLive/Core/NinjaA\0/Game/FluidNinjaLive/Levels/Sea\0/Script/Engine');
  put('FluidNinjaLive/Core/NinjaA.uasset', '\0/Game/FluidNinjaLive/Core/NinjaB\0/Game/FluidNinjaLive/NinjaLive\0');
  put('FluidNinjaLive/Core/NinjaB.uasset', 'b');
  put('FluidNinjaLive/Core/NinjaB.ubulk', 'bulk');
  put('FluidNinjaLive/Core/Unused.uasset', 'c');
  put('FluidNinjaLive/Levels/Sea.umap', 'd');
  const list = collect(content).map((f) => f.split('\\').join('/'));
  assert.deepEqual(list, ['FluidNinjaLive/Core/NinjaA.uasset', 'FluidNinjaLive/Core/NinjaB.uasset', 'FluidNinjaLive/Core/NinjaB.ubulk', 'FluidNinjaLive/NinjaLive.uasset']);

  const game = join(work, 'Game');
  mkdirSync(join(game, 'Content', 'Own'), { recursive: true });
  assert.equal(installNinja(game).state, 'copied');
  assert.equal(installNinja(game).count, 4);
  // Im Spiel geändert: bleibt beim nächsten Mal so
  const changed = join(game, 'Content', 'FluidNinjaLive', 'Core', 'NinjaA.uasset');
  const original = readFileSync(changed);
  writeFileSync(changed, 'im Spiel geändert');
  installNinja(game);
  installNinja(game);
  assert.equal(readFileSync(changed, 'utf8'), 'im Spiel geändert');
  writeFileSync(changed, original);
  // Liegt FluidNinja mehrfach daneben: neuere Engine, dann der höhere Name. Zwei Fassungen werden nie gemischt
  writeFileSync(join(work, 'Ninja', 'Ninja.uproject'), '{"EngineAssociation":"5.6"}');
  for (const [name, engine] of [['Ninja2', '5.8'], ['Ninja10', '5.8'], ['Ninja99', '5.4']]) {
    mkdirSync(join(work, name, 'Content', 'FluidNinjaLive'), { recursive: true });
    writeFileSync(join(work, name, `${name}.uproject`), JSON.stringify({ EngineAssociation: engine }));
    writeFileSync(join(work, name, 'Content', 'FluidNinjaLive', 'NinjaLive.uasset'), name);
  }
  assert.equal(installNinja(game).count, 1);
  assert.equal(readFileSync(join(game, 'Content', 'FluidNinjaLive', 'NinjaLive.uasset'), 'utf8'), 'Ninja10');
  assert.ok(!existsSync(changed));
  assert.equal(installNinja(game, join(work, 'Ninja')).count, 4);
  assert.ok(existsSync(join(game, 'Content', 'FluidNinjaLive', 'Core', 'NinjaB.ubulk')));
  writeFileSync(join(game, 'Content', 'FluidNinjaLive', 'Core', 'Mine.uasset'), 'mine');
  assert.equal(removeNinja(game), 4);
  assert.deepEqual(readdirSync(join(game, 'Content', 'FluidNinjaLive', 'Core')), ['Mine.uasset']);
  // Ein Ordner, den nicht wir angelegt haben, bleibt, wie er ist
  assert.equal(installNinja(game).state, 'own');
  assert.equal(removeNinja(game), 0);
});

test('FluidNinja LIVE: was der C++-Teil lädt, wird auch kopiert, und nichts davon liegt im Repo', () => {
  for (const [, name] of code.matchAll(/Ninja(?:Asset|Class)\(TEXT\("[\w/]*?(\w+)"\)/g)) assert.ok(WANTED.includes(name), name);
  const tracked = spawnSync('git', ['ls-files'], { cwd: root, encoding: 'utf8' }).stdout.split('\n');
  assert.deepEqual(tracked.filter((f) => /\.(uasset|umap)$/i.test(f) && /ninja/i.test(f)), []);
});

const cxx = [process.env.CXX, 'g++', 'clang++'].filter(Boolean).find((c) => spawnSync(c, ['--version']).status === 0);
test('Sonne, Wetter, Wellen und Städte rechnen richtig (C++ ohne Unreal)', { skip: cxx ? false : 'kein C++-Compiler' }, () => {
  const binary = join(work, process.platform === 'win32' ? 'living.exe' : 'living');
  const built = spawnSync(cxx, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-Wno-unknown-warning-option', '-I', join(runtime, 'Public'), join(root, 'scripts', 'test', 'living-world.cpp'), '-o', binary], { encoding: 'utf8' });
  assert.equal(built.status, 0, built.stderr);
  const result = spawnSync(binary, { encoding: 'utf8' });
  assert.equal(result.status, 0, result.stdout + result.stderr);

  // Dieselben Zahlen prüft app/src/living/seaWaves.test.ts, shipWater.test.ts und weather.test.ts gegen die Rechnung der App
  for (const [name, file] of [['seas', 'seaWaves'], ['ships', 'shipWater'], ['weathers', 'weather']]) {
    const now = JSON.parse(spawnSync(binary, [name], { encoding: 'utf8' }).stdout);
    const known = JSON.parse(readFileSync(join(root, 'app', 'src', 'living', `${file}.fixture.json`), 'utf8'));
    assert.equal(now.length, known.length);
    now.forEach((row, i) => { for (const key in row) [row[key]].flat().forEach((n, k) => assert.ok(typeof n === 'string' ? n === known[i][key] : Math.abs(n - [known[i][key]].flat()[k]) < 1e-3, `${JSON.stringify(row)} statt ${JSON.stringify(known[i])}`)); });
  }
  // Orte: Ein Haus kann je nach Compiler gerade noch passen oder nicht, darum nur ungefähr
  const towns = JSON.parse(spawnSync(binary, ['towns'], { encoding: 'utf8' }).stdout);
  const shown = JSON.parse(readFileSync(join(root, 'app', 'src', 'living', 'towns.fixture.json'), 'utf8'));
  assert.deepEqual(towns.map((p) => p.size), shown.map((p) => p.size));
  towns.forEach((p, i) => assert.ok(Math.abs(p.count / shown[i].count - 1) < 0.1, `Größe ${p.size}: ${p.count} statt ${shown[i].count} Häuser`));
});

test('Fehler beim Übersetzen der Materialien werden im Log des Editors gefunden', (t) => {
  const python3 = ['python3', 'python'].find((c) => spawnSync(c, ['--version']).status === 0);
  if (!python3) return t.skip('kein Python');
  const log = [
    '[2026.12.25-23.19.58:001][  0]LogMaterial: Warning: Failed to compile Material /BcsLivingWorld/Generated/Materials/M_LW_Cloud.M_LW_Cloud for platform PCD3D_SM6',
    '\t(Node Abs) Missing Abs input',
    '[2026.12.25-23.19.59:001][  0]LogPython: BCS Living World: compiles M_LW_Cloud',
    '[2026.12.25-23.20.01:123][  0]LogMaterial: Warning: [AssetLog] C:\\Spiel\\M_LW_Ocean.uasset: Failed to compile Material for platform PCD3D_SM6, Default Material will be used in game.',
    "\t/Engine/Generated/Material.ush(3120,5-22):  error X3004: undeclared identifier 'Foo'",
    '[2026.12.25-23.20.02:123][  1]LogTemp: something else',
    '[2026.12.25-23.20.03:123][  2]LogMaterial: Warning: Failed to compile Material /Game/M_Other.M_Other for platform PCD3D_SM6',
  ].join('\n');
  const folder = join(root, 'plugin', 'BcsLivingWorld', 'Content', 'Python', 'bcs_living_world');
  const code = 'import sys, json; sys.dont_write_bytecode = True; sys.path.insert(0, sys.argv[1]); import watch; print(json.dumps(watch.failures(sys.argv[2])))';
  const { stdout, stderr } = spawnSync(python3, ['-c', code, folder, log], { encoding: 'utf8' });
  assert.deepEqual(JSON.parse(stdout || 'null'), { M_LW_Ocean: ["/Engine/Generated/Material.ush(3120,5-22):  error X3004: undeclared identifier 'Foo'"] }, stderr);
});
