/**
 * Übersetzt die Rechnung des Weltsystems (BcsWorldMath im Baustein ws_core) wirklich und vergleicht sie mit
 * packages/core/src/world. Beide müssen gleich rechnen, sonst stehen Zonen und Küsten im Spiel woanders als in der App.
 * Braucht g++ oder clang++. Ohne Compiler wird der Test übersprungen, die CI hat einen.
 */
import { test, after } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { copyFileSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const root = join(here, '..', '..');
const core = await import(pathToFileURL(join(root, 'packages', 'core', 'dist', 'index.js')).href);
const mapFile = join(root, 'world', 'world-base.bcsmap');
const work = mkdtempSync(join(tmpdir(), 'bcs-world-'));
after(() => rmSync(work, { recursive: true, force: true }));

function build() {
  const feature = JSON.parse(readFileSync(join(root, 'presets', 'bausteine', 'ws_core.baustein.json'), 'utf8'));
  const shared = feature.slots.sharedTypes.find((s) => s.key === 'BcsWorldMath');
  writeFileSync(join(work, 'BcsWorldMath.h'), `#pragma once\n${shared.code}\n`);
  for (const f of ['unreal-mini.h', 'main.cpp']) copyFileSync(join(here, 'world-math', f), join(work, f));
  const exe = join(work, process.platform === 'win32' ? 'world.exe' : 'world');
  const errors = [];
  for (const cxx of [process.env.CXX, 'g++', 'clang++'].filter(Boolean)) {
    try {
      execFileSync(cxx, ['--version'], { stdio: 'ignore' });
      execFileSync(cxx, ['-std=c++20', '-fsyntax-only', '-include', 'vector', '-x', 'c++', join(work, 'unreal-mini.h')], { stdio: 'ignore' });
    } catch {
      continue;
    }
    try {
      execFileSync(cxx, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-I', work, join(work, 'main.cpp'), '-o', exe], { stdio: 'pipe' });
      return exe;
    } catch (e) {
      errors.push(`${cxx}:\n${e.stderr}`);
    }
  }
  if (errors.length) throw new Error(`BcsWorldMath lässt sich nicht übersetzen.\n${errors.join('\n')}`);
  return null;
}
const exe = build();
const skip = exe ? false : 'kein C++-Compiler';
const ask = (lines) => execFileSync(exe, [mapFile], { input: `${lines.join('\n')}\n`, encoding: 'utf8', maxBuffer: 1 << 26 }).trim().split(/\r?\n/);

/** Feste Zufallsfolge, damit ein Fehlschlag wiederholbar ist. */
function random(seed) {
  let s = seed;
  return () => ((s = (s * 1103515245 + 12345) % 2147483648) / 2147483648);
}
const W = core.DEFAULT_WORLD_WIDTH;
const near = (a, b, tolerance, what) => assert.ok(Math.abs(a - b) <= tolerance, `${what}: ${a} statt ${b}`);

test('Koordinaten, Entfernung, Peilung und Kachel wie in der App', { skip }, () => {
  const r = random(7);
  const places = Array.from({ length: 2000 }, () => [r() * 168 - 84, r() * 360 - 180, r() * 168 - 84, r() * 360 - 180, Math.floor(r() * 17)]);
  places.push([54, 180, 54, -179.999, 16], [0, -180, 0, 179.999, 16], [0, 0, 0, 0, 0]);
  const answers = ask(places.map((p) => `place ${W} ${p.join(' ')}`));
  places.forEach(([lat, lon, lat2, lon2, stage], i) => {
    const [numbers, latText, lonText] = answers[i].split('|');
    const n = numbers.split(' ').map(Number);
    const a = core.geoToWorld({ latitude: lat, longitude: lon });
    const b = core.geoToWorld({ latitude: lat2, longitude: lon2 });
    near(n[0], a.north, 1e-3, 'Nord');
    near(n[1], a.east, 1e-3, 'Ost');
    near(n[2], lat, 1e-9, 'Breite zurück');
    near(core.wrapEast((n[3] - lon) * W / 360), 0, 1e-2, 'Länge zurück');
    near(n[4], core.distance(a, b), 1e-2, 'Entfernung');
    near(n[5], core.bearing(a, b), 1e-6, 'Peilung');
    const tile = core.tileAt(a, stage);
    assert.deepEqual([n[6], n[7]], [tile.column, tile.row], `Kachel von ${lat} ${lon} Stufe ${stage}`);
    const edge = core.tileEdge(stage);
    assert.ok(a.north <= n[8] + 1 && a.north >= n[8] - edge - 1 && a.east >= n[9] - 1 && a.east <= n[9] + edge + 1, 'Kachel liegt um den Ort');
    assert.equal(latText, core.formatLatitude(lat));
    assert.equal(lonText, core.formatLongitude(lon));
  });
});

test('Stufe und Kacheln eines Kreises wie in der App, auch über die Naht', { skip }, () => {
  const r = random(11);
  const circles = Array.from({ length: 400 }, () => [(r() - 0.5) * W * 0.9, (r() - 0.5) * W, core.CM_PER_NAUTICAL_MILE * 0.5 * 2 ** (r() * 8)]);
  circles.push([0, W / 2 - 1000, 24 * core.CM_PER_NAUTICAL_MILE], [0, W / 2 + 5000000, 6 * core.CM_PER_NAUTICAL_MILE]);
  const answers = ask(circles.map((c) => `circle ${W} ${c.join(' ')}`));
  circles.forEach(([north, east, radius], i) => {
    const stage = core.stageForRange(radius);
    const tiles = core.tilesInCircle({ north, east }, radius, stage);
    assert.equal(answers[i], [stage, ...tiles.map((t) => `${t.column}/${t.row}`)].join(' '));
    assert.ok(tiles.length <= 16);
  });
});

test('Kartenpaket: Land und Wasser wie in der App, Ersatz aus gröberen Kacheln passt', { skip }, () => {
  const pack = new core.MapPack(readFileSync(mapFile));
  const r = random(23);
  const places = [];
  for (let i = 0; i < 1500; i++) places.push([r() * 160 - 78, r() * 360 - 180, Math.floor(r() * 12)]);
  const answers = ask(places.map((p) => `land ${W} ${p.join(' ')}`));
  let land = 0;
  let cut = 0;
  places.forEach(([lat, lon, stage], i) => {
    const [is, kind, source, area, inCut] = answers[i].split(' ');
    const [u, v] = core.geoToUnit(lon, lat);
    assert.equal(is === '1', pack.isLand(u, v, stage), `${lat} ${lon} Stufe ${stage}: ${answers[i]}`);
    land += Number(is);
    if (kind === 'entry') {
      // Punkte sind float, darum summieren sich kleine Fehler
      assert.ok(Number(area) >= -1e-5 && Number(area) <= 1 + 1e-5, `Fläche ${area}`);
      if (Number(source) < stage) {
        cut++;
        assert.equal(inCut, is, `ausgeschnittene Kachel bei ${lat} ${lon}`);
      }
    }
  });
  assert.ok(land > 200 && land < 900, `${land} Orte an Land`);
  assert.ok(cut > 50, `${cut} ausgeschnittene Kacheln`);
});

test('Zuschnitt auf den Kreis der Karte', { skip }, () => {
  const answers = ask([
    `clip ${W} -9 -9 9 -9 0 20`,
    `clip ${W} 0 0 0.1 0 0 0.1`,
    `clip ${W} 2 2 3 2 2 3`,
    `clip ${W} 0.98 0.98 0.99 0.98 0.98 0.99`,
  ]).map((a) => a.split(' ').map(Number));
  near(answers[0][1], Math.PI, 0.01, 'ganzer Kreis');
  assert.ok(answers[0][2] <= 1.00001);
  near(answers[1][1], 0.005, 1e-6, 'innen unverändert');
  assert.equal(answers[2][0], 0);
  assert.equal(answers[3][0], 0);
});

test('Packeiskante ist an der Naht gleich und hat keine Sprünge', { skip }, () => {
  const places = [0, W / 2, -W / 2 + 1, W * 0.123, W / 2 - 50];
  for (const a of ask(places.map((e) => `ice ${W} ${e}`))) {
    const [here, around, next] = a.split(' ').map(Number);
    near(here, around, 1e-6, 'eine Weltbreite weiter');
    near(here, next, 0.01, 'ein Meter weiter');
    assert.ok(here >= 0 && here <= 1);
  }
});
