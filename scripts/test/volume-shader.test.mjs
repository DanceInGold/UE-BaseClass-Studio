/**
 * Prüft scripts/lib/volume-shader.mjs und scripts/unreal-volumes.mjs an nachgebauten Shader-Dateien.
 * Sie enthalten nur die gesuchten Stellen, keinen Quelltext von Epic. Ob die Stellen zu einer echten
 * Engine passen, prüft apply selbst: Es schreibt nur, wenn jede genau so oft vorkommt wie erwartet.
 */
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { after, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { applyVolumeShader, BACKUP_SUFFIX, EDITS, HELPER, MARKER, restoreVolumeShader, shaderDir, volumeShaderStatus } from '../lib/volume-shader.mjs';

const script = join(dirname(fileURLToPath(import.meta.url)), '..', 'unreal-volumes.mjs');
const temp = mkdtempSync(join(tmpdir(), 'bcs-volumes-'));
after(() => rmSync(temp, { recursive: true, force: true }));

const fakeShader = (name) => EDITS[name].map(({ find, line, count = 1 }) => `${find ?? `\t${line}`}\n// between\n`.repeat(count)).join('');

let engines = 0;
function fakeEngine(eol = '\n') {
  const engine = join(temp, `UE ${++engines}`);
  const dir = shaderDir(engine);
  mkdirSync(dir, { recursive: true });
  const originals = {};
  for (const name of Object.keys(EDITS)) {
    originals[name] = fakeShader(name).replaceAll('\n', eol);
    writeFileSync(join(dir, name), originals[name]);
  }
  return { engine, dir, originals };
}
const read = (dir, name) => readFileSync(join(dir, name), 'utf8');
const run = (...args) => spawnSync(process.execPath, [script, ...args], { encoding: 'utf8', env: { ...process.env, BCS_OUT: join(temp, 'out') } });

for (const [label, eol] of [['LF', '\n'], ['CRLF', '\r\n']]) {
  test(`apply und restore ergeben wieder genau das Original (${label})`, () => {
    const { engine, dir, originals } = fakeEngine(eol);
    assert.equal(volumeShaderStatus(engine), 'original');
    applyVolumeShader(engine);
    assert.equal(volumeShaderStatus(engine), 'applied');
    for (const [name, original] of Object.entries(originals)) {
      const text = read(dir, name);
      assert.ok(text.startsWith(MARKER), name);
      assert.equal(read(dir, name + BACKUP_SUFFIX), original);
      if (eol === '\r\n') assert.doesNotMatch(text, /[^\r]\n/, `${name}: gemischte Zeilenenden`);
    }
    // Zweimal anwenden darf die Sicherung nicht mit der angepassten Datei überschreiben.
    applyVolumeShader(engine);
    restoreVolumeShader(engine);
    assert.deepEqual(readdirSync(dir).sort(), Object.keys(originals).sort());
    for (const [name, original] of Object.entries(originals)) assert.equal(read(dir, name), original);
  });
}

test('Dateien, die auch andere Shader einbinden, behalten für diese den Weg von Epic', () => {
  const { engine, dir } = fakeEngine();
  applyVolumeShader(engine);
  for (const [name, edits] of Object.entries(EDITS)) {
    for (const { line, own } of edits.filter((e) => e.line)) {
      assert.ok(read(dir, name).includes(`#ifdef BCS_HV_TRANSLATED_WORLD\n\t${own}\n#else\n\t${line}\n#endif\n`), `${name}: ${line}`);
    }
  }
});

test('passt eine Stelle nicht, bleibt alles unverändert', () => {
  const { engine, dir, originals } = fakeEngine();
  const last = Object.keys(EDITS).at(-1);
  writeFileSync(join(dir, last), '// changed by Epic\n');
  const result = run('apply', '--engine', engine);
  assert.equal(result.status, 2);
  assert.match(result.stderr, /Nichts wurde geändert/);
  assert.deepEqual(readdirSync(dir).sort(), Object.keys(originals).sort());
  for (const name of Object.keys(originals).filter((n) => n !== last)) assert.equal(read(dir, name), originals[name]);
});

test('nach einem Update der Engine sichert apply die neuen Originale', () => {
  const { engine, dir, originals } = fakeEngine();
  applyVolumeShader(engine);
  const [first] = Object.keys(EDITS);
  const updated = `${originals[first]}// new in update\n`;
  writeFileSync(join(dir, first), updated);
  assert.equal(volumeShaderStatus(engine), 'partial');
  applyVolumeShader(engine);
  assert.equal(volumeShaderStatus(engine), 'applied');
  restoreVolumeShader(engine);
  assert.equal(read(dir, first), updated);
});

test('fehlt die Sicherung, rührt restore nichts an', () => {
  const { engine, dir } = fakeEngine();
  applyVolumeShader(engine);
  rmSync(join(dir, Object.keys(EDITS).at(-1) + BACKUP_SUFFIX));
  assert.throws(() => restoreVolumeShader(engine), /Sicherung fehlt/);
  assert.equal(volumeShaderStatus(engine), 'applied');
});

test('Befehl: status, apply, restore', () => {
  const { engine, dir } = fakeEngine();
  assert.match(run('status', '--engine', engine).stdout, /nicht angepasst/);
  const applied = run('apply', '--engine', engine);
  assert.equal(applied.status, 0, applied.stderr);
  assert.match(applied.stdout, /Editor jetzt neu starten/);
  assert.ok(existsSync(join(dir, HELPER)));
  assert.match(run('apply', '--engine', engine).stdout, /schon angepasst/);
  assert.equal(run('restore', '--engine', engine).status, 0);
  assert.equal(volumeShaderStatus(engine), 'original');
});

test('Befehl: falscher Ordner und unbekannter Befehl brechen ab', () => {
  assert.equal(run('apply', '--engine', join(temp, 'missing')).status, 2);
  assert.equal(run('wrong').status, 2);
});
