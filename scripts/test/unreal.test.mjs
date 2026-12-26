// Tests für pnpm unreal und scripts/lib/unreal.mjs. Laufen mit pnpm test, ohne Unreal.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { blockedByLiveCoding, editorTarget, findEngine, findProjectFile, parseInstallIni, parseLauncherInstalled, parseRegQuery, readProject, UnrealSetupError } from '../lib/unreal.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const script = join(root, 'scripts', 'unreal.mjs');

function tmp() {
  const dir = mkdtempSync(join(tmpdir(), 'bcs-unreal-'));
  return { dir, done: () => rmSync(dir, { recursive: true, force: true }) };
}

function put(path, content = '') {
  mkdirSync(dirname(path), { recursive: true });
  writeFileSync(path, content);
}

/** Eine Engine, deren Build-Skript nur eine Compiler-Meldung ausgibt und mit Exit 6 endet. */
function fakeEngine(dir) {
  if (process.platform === 'win32') {
    put(join(dir, 'Engine', 'Build', 'BatchFiles', 'Build.bat'), '@echo off\r\necho Building %~1 %~2 %~3\r\necho C:\\P\\Source\\Ship\\Systems\\BcsTurretBase.cpp(12): error C2065: \'Foo\': undeclared identifier\r\nexit /b 6\r\n');
  } else {
    const sub = process.platform === 'darwin' ? 'Mac' : 'Linux';
    put(join(dir, 'Engine', 'Build', 'BatchFiles', sub, 'Build.sh'), 'echo "Building $1 $2 $3"\necho "/P/Source/Ship/Systems/BcsTurretBase.cpp:12:3: error: use of undeclared identifier \'Foo\'"\nexit 6\n');
  }
  return dir;
}

test('Launcher-Liste, Install.ini und Registry lesen', () => {
  const launcher = parseLauncherInstalled('\uFEFF{"InstallationList":[{"InstallLocation":"D:\\\\Epic\\\\UE_5.8","AppName":"UE_5.8"},{"InstallLocation":"x","AppName":"Fortnite"}]}');
  assert.deepEqual([...launcher], [['5.8', 'D:\\Epic\\UE_5.8']]);
  assert.equal(parseLauncherInstalled('kaputt').size, 0);

  const ini = parseInstallIni('[Other]\nA=B\n[Installations]\n{abc-123}=/Users/me/UnrealEngine\r\n');
  assert.deepEqual([...ini], [['{ABC-123}', '/Users/me/UnrealEngine']]);

  const reg = parseRegQuery('\r\nHKEY_CURRENT_USER\\Software\\Epic Games\\Unreal Engine\\Builds\r\n    {AB-12}    REG_SZ    D:/Source/UnrealEngine\r\n');
  assert.deepEqual([...reg], [['{AB-12}', 'D:/Source/UnrealEngine']]);
});

test('Projekt lesen: Name, EngineAssociation, Editor-Target', () => {
  const t = tmp();
  try {
    const dir = join(t.dir, 'Ship');
    put(join(dir, 'Ship.uproject'), '\uFEFF{"EngineAssociation":"5.8"}');
    assert.equal(findProjectFile(dir), join(dir, 'Ship.uproject'));
    assert.deepEqual(readProject(join(dir, 'Ship.uproject')), { file: join(dir, 'Ship.uproject'), dir, name: 'Ship', engineAssociation: '5.8', editorTarget: undefined });

    // Mit Source-Ordner: das Target aus der Datei, auch wenn es anders heißt als das Projekt.
    put(join(dir, 'Source', 'Ship.Target.cs'));
    assert.equal(editorTarget(dir, 'Ship'), 'ShipEditor');
    put(join(dir, 'Source', 'ShipDevEditor.Target.cs'));
    assert.equal(editorTarget(dir, 'Ship'), 'ShipDevEditor');
    put(join(dir, 'Source', 'ShipEditor.Target.cs'));
    assert.equal(editorTarget(dir, 'Ship'), 'ShipEditor');

    put(join(t.dir, 'Zwei', 'A.uproject'), '{}');
    put(join(t.dir, 'Zwei', 'B.uproject'), '{}');
    assert.throws(() => findProjectFile(join(t.dir, 'Zwei')), UnrealSetupError);
  } finally {
    t.done();
  }
});

test('Engine: --engine gewinnt, sonst verständlicher Fehler', () => {
  const t = tmp();
  try {
    const engine = findEngine(fakeEngine(join(t.dir, 'UE')), 'pnpm unreal build', { association: '5.8' });
    assert.equal(engine.engineDir, join(t.dir, 'UE'));
    assert.match(engine.editor, /UnrealEditor/);
    assert.throws(() => findEngine(join(t.dir, 'fehlt'), 'pnpm unreal build', { association: '{GUID}' }), /--engine/);
  } finally {
    t.done();
  }
});

test('pnpm unreal build: ruft das Build-Skript, fasst Fehler zusammen, Exit 1', () => {
  const t = tmp();
  try {
    const project = join(t.dir, 'Ship', 'Ship.uproject');
    put(project, '{"EngineAssociation":"5.8"}');
    put(join(t.dir, 'Ship', 'Source', 'ShipEditor.Target.cs'));
    const engine = fakeEngine(join(t.dir, 'UE'));
    const r = spawnSync(process.execPath, [script, 'build', project, '--engine', engine], { encoding: 'utf8', cwd: root, env: { ...process.env, BCS_OUT: join(t.dir, 'out') } });
    assert.equal(r.status, 1, r.stderr);
    assert.match(r.stdout, /Building ShipEditor (Win64|Mac|Linux) Development/);
    assert.match(r.stdout, /== 1 Fehler/);
    assert.match(r.stderr, /Build fehlgeschlagen \(Exit 6\)/);
    assert.match(readFileSync(join(t.dir, 'out', 'unreal', 'Ship-build.log'), 'utf8'), /undeclared identifier/);
    // Das Projekt ist gemerkt: der nächste Aufruf braucht es nicht mehr.
    assert.equal(JSON.parse(readFileSync(join(t.dir, 'out', 'update-tool.json'), 'utf8')).project, project);
  } finally {
    t.done();
  }
});

test('Offener Editor mit Live Coding wird als Grund für den gescheiterten Build erkannt', () => {
  assert.ok(blockedByLiveCoding('Unable to build while Live Coding is active. Exit the editor and game, or press Ctrl+Alt+F11 if iterating on code in the editor or game'));
  assert.ok(!blockedByLiveCoding("LivingSky.cpp(204): error C2679: binary '='"));
});

test('pnpm unreal: falscher Befehl und fehlendes Projekt enden mit Exit 2', () => {
  const env = { ...process.env, BCS_OUT: join(tmpdir(), 'bcs-unreal-out-unbenutzt') };
  assert.equal(spawnSync(process.execPath, [script, 'bauen', 'x'], { encoding: 'utf8', env }).status, 2);
  assert.equal(spawnSync(process.execPath, [script, 'build', join(tmpdir(), 'gibt-es-nicht-bcs')], { encoding: 'utf8', env }).status, 2);
});
