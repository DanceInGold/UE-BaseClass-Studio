// Tests fürs Installieren des Plugins. Laufen mit pnpm test.
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { PassThrough } from 'node:stream';
import { askRetry, isLockError, isOwnPluginDir, replaceDir, runningEditorPid } from '../lib/plugin-install.mjs';

const P = 'BaseClassStudio';

function tmp() {
  const dir = mkdtempSync(join(tmpdir(), 'bcs-install-'));
  return { dir, done: () => rmSync(dir, { recursive: true, force: true }) };
}

function put(path, content = 'x') {
  mkdirSync(join(path, '..'), { recursive: true });
  writeFileSync(path, content);
}

test('Plugin-Ordner: mit .uplugin, als Rest eines abgebrochenen Versuchs, fehlend, fremd', () => {
  const t = tmp();
  try {
    assert.equal(isOwnPluginDir(join(t.dir, 'fehlt'), P), true);

    put(join(t.dir, 'voll', `${P}.uplugin`));
    put(join(t.dir, 'voll', 'Source', 'a.cpp'));
    assert.equal(isOwnPluginDir(join(t.dir, 'voll'), P), true);

    // Was ein Löschversuch bei offenem Editor unter Windows übrig lässt: nur die gesperrten DLLs.
    put(join(t.dir, 'rest', 'Binaries', 'Win64', `UnrealEditor-${P}.dll`));
    assert.equal(isOwnPluginDir(join(t.dir, 'rest'), P), true);

    mkdirSync(join(t.dir, 'leer'));
    assert.equal(isOwnPluginDir(join(t.dir, 'leer'), P), true);

    put(join(t.dir, 'anderes', 'Other.uplugin'));
    assert.equal(isOwnPluginDir(join(t.dir, 'anderes'), P), false);

    put(join(t.dir, 'fremd', 'Notizen.txt'));
    assert.equal(isOwnPluginDir(join(t.dir, 'fremd'), P), false);
  } finally {
    t.done();
  }
});

test('Editor läuft: Sitzungsdatei mit lebender, toter oder ohne Prozess-ID', async () => {
  const t = tmp();
  try {
    const session = join(t.dir, 'Saved', P, 'session.json');
    assert.equal(runningEditorPid(t.dir, P), undefined);

    put(session, JSON.stringify({ pid: process.pid }));
    assert.equal(runningEditorPid(t.dir, P), process.pid);

    // Ein beendeter Prozess, z. B. nach einem Absturz des Editors.
    const child = spawn(process.execPath, ['-e', '']);
    await new Promise((r) => child.on('exit', r));
    put(session, JSON.stringify({ pid: child.pid }));
    assert.equal(runningEditorPid(t.dir, P), undefined);

    put(session, '{kaputt');
    assert.equal(runningEditorPid(t.dir, P), undefined);
  } finally {
    t.done();
  }
});

test('Ersetzen: neuer Stand liegt vollständig da, alter ist weg, Ausgelassenes wird nicht kopiert', () => {
  const t = tmp();
  try {
    const src = join(t.dir, 'src');
    const dest = join(t.dir, 'Plugins', P);
    const aside = join(t.dir, 'Saved', P, 'old-plugin');
    put(join(src, `${P}.uplugin`), 'neu');
    put(join(src, 'Intermediate', 'x.obj'));
    put(join(dest, `${P}.uplugin`), 'alt');
    put(join(dest, 'Source', 'Weg.cpp'));

    replaceDir(src, dest, aside, new Set(['Intermediate']));
    assert.equal(readFileSync(join(dest, `${P}.uplugin`), 'utf8'), 'neu');
    assert.equal(existsSync(join(dest, 'Source', 'Weg.cpp')), false);
    assert.equal(existsSync(join(dest, 'Intermediate')), false);
    assert.deepEqual(readdirSync(aside), []);
  } finally {
    t.done();
  }
});

test('Ersetzen: scheitert das Kopieren, liegt der alte Stand wieder da', () => {
  const t = tmp();
  try {
    const dest = join(t.dir, 'Plugins', P);
    put(join(dest, `${P}.uplugin`), 'alt');
    assert.throws(() => replaceDir(join(t.dir, 'gibt-es-nicht'), dest, join(t.dir, 'Saved', 'aside')));
    assert.equal(readFileSync(join(dest, `${P}.uplugin`), 'utf8'), 'alt');
  } finally {
    t.done();
  }
});

test('Sperrfehler werden erkannt', () => {
  assert.equal(isLockError({ code: 'EBUSY' }), true);
  assert.equal(isLockError({ code: 'EPERM' }), true);
  assert.equal(isLockError({ code: 'ENOENT' }), false);
  assert.equal(isLockError(undefined), false);
});

test('Nachfrage: ohne Terminal kein Warten, im Terminal Enter und y weiter, n abbrechen', async () => {
  assert.equal(await askRetry('?', { input: Object.assign(new PassThrough(), { isTTY: false }), output: new PassThrough() }), false);
  for (const [typed, expected] of [['\n', true], ['y\n', true], ['J\n', true], ['n\n', false], ['nein\n', false]]) {
    const input = Object.assign(new PassThrough(), { isTTY: true });
    const answer = askRetry('?', { input, output: new PassThrough() });
    input.write(typed);
    assert.equal(await answer, expected, `Eingabe ${JSON.stringify(typed)}`);
  }
});
