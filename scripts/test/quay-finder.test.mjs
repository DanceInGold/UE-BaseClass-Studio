/**
 * Kaimauern in Städten, die niemand gezeichnet hat: QuayFinder.h an echten Küsten, und die Liste der Städte am Wasser.
 * Die Küsten in quay-finder/ sind Ausschnitte aus OpenStreetMap (© OpenStreetMap contributors, ODbL 1.0).
 */
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { after, test } from 'node:test';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const plugin = join(here, '..', '..', 'plugin', 'BcsLivingWorld');
const source = join(plugin, 'Source', 'BcsLivingWorld');
const work = mkdtempSync(join(tmpdir(), 'bcs-quays-'));
after(() => rmSync(work, { recursive: true, force: true }));
const cxx = [process.env.CXX, 'g++', 'clang++'].filter(Boolean).find((c) => spawnSync(c, ['--version']).status === 0);

test('Häfen in Städten werden zu Kaimauern, Strand, Deich und Ufer ohne Stadt nicht', { skip: cxx ? false : 'kein C++-Compiler' }, (t) => {
  const binary = join(work, process.platform === 'win32' ? 'quays.exe' : 'quays');
  const built = spawnSync(cxx, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-Wno-unknown-warning-option', '-I', join(source, 'Public'), join(here, 'quay-finder.cpp'), '-o', binary], { encoding: 'utf8' });
  assert.equal(built.status, 0, built.stderr);
  const run = spawnSync(binary, [join(here, 'quay-finder')], { encoding: 'utf8' });
  assert.equal(run.status, 0, run.stdout + run.stderr);
  t.diagnostic(run.stdout.trim());
});

test('Liste der Städte am Wasser: vollständig, gültig und mit Quelle', () => {
  const list = JSON.parse(readFileSync(join(plugin, 'Resources', 'coast-towns.json'), 'utf8'));
  assert.ok(list.orte.length > 5000, `${list.orte.length} Städte`);
  assert.match(JSON.stringify({ ...list, orte: [] }), /OpenStreetMap/);
  for (const [name, lat, lon, people] of list.orte) {
    assert.ok(name && Math.abs(lat) < 85 && Math.abs(lon) <= 180 && people >= 5000, `${name} ${lat} ${lon} ${people}`);
  }
  assert.ok(list.orte.some(([name, lat]) => name === 'Cuxhaven' && Math.abs(lat - 53.86) < 0.05));
});

test('Das Weltsystem bietet genau die Funktion an, die die Lebendige Welt mit Namen sucht', () => {
  const zones = readFileSync(join(here, '..', '..', 'presets', 'bausteine', 'ws_zones.baustein.json'), 'utf8');
  const actor = readFileSync(join(source, 'Private', 'BcsLivingWorldActor.cpp'), 'utf8');
  assert.match(zones, /bool SetQuayPlaces\(FName Source, const TArray<FVector>& Corners, double Top\);/);
  assert.match(actor, /struct FQuayPlaces\s*\{\s*FName Source;\s*TArray<FVector> Corners;\s*double Top = 0\.0;\s*bool bReturnValue/);
});
