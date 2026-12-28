/** Große Städte ohne Daten: Viertel, Straßen und Blöcke aus CityPlanner.h, dazu die Liste der einzelnen echten Häuser. */
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { after, test } from 'node:test';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const plugin = join(here, '..', '..', 'plugin', 'BcsLivingWorld');
const work = mkdtempSync(join(tmpdir(), 'bcs-plan-'));
after(() => rmSync(work, { recursive: true, force: true }));
const cxx = [process.env.CXX, 'g++', 'clang++'].filter(Boolean).find((c) => spawnSync(c, ['--version']).status === 0);

test('Städte: jeder Baustil, keine Häuser ineinander, im Wasser oder am Steilhang, aus der Ferne weniger', { skip: cxx ? false : 'kein C++-Compiler' }, (t) => {
  const binary = join(work, process.platform === 'win32' ? 'plan.exe' : 'plan-test');
  const built = spawnSync(cxx, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-Wno-unknown-warning-option', '-I', join(plugin, 'Source', 'BcsLivingWorld', 'Public'), join(here, 'city-plan.cpp'), '-o', binary], { encoding: 'utf8' });
  assert.equal(built.status, 0, built.stderr);
  const run = spawnSync(binary, [], { encoding: 'utf8' });
  assert.equal(run.status, 0, run.stdout.slice(0, 4000) + run.stderr);
  t.diagnostic(run.stdout.trim());
});

test('Einzelne echte Häuser: jede Kennung steht wirklich in Hamburg, der Hafen bleibt in Altenwerder', () => {
  const { houses } = JSON.parse(readFileSync(join(plugin, 'Resources', 'cities', 'hamburg.json'), 'utf8'));
  assert.ok(houses.length >= 5 && houses.length <= 40, 'nur einzelne');
  assert.equal(new Set(houses.map((h) => h[0])).size, houses.length);
  for (const [id, lat, lon, name] of houses) {
    assert.match(id, /^HH_[A-Z0-9]+_\d+$/);
    assert.ok(Math.abs(lat - 53.55) < 0.1 && Math.abs(lon - 9.99) < 0.2, name);
  }
  const { felder, orte } = JSON.parse(readFileSync(join(plugin, 'Resources', 'settlements.json'), 'utf8'));
  const hamburg = orte.find((o) => o[0] === 'Hamburg');
  assert.deepEqual([hamburg[felder.indexOf('hafenLat')], hamburg[felder.indexOf('hafenLon')]], [53.505, 9.936]);
});
