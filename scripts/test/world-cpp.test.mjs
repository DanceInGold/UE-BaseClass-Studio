/**
 * Übersetzt die Rechnung des Weltsystems (BcsWorldMath im Baustein ws_core, BcsTerrain in ws_coast) wirklich und vergleicht sie mit
 * packages/core/src/world. Dazu fährt der Steuermann der Schiffs-KI (BcsShipPilot in ai_core) über echte Küsten. Weltsystem und App müssen gleich rechnen, sonst stehen Zonen und Küsten im Spiel woanders als in der App.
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
const nodeCore = await import(pathToFileURL(join(root, 'packages', 'core', 'dist', 'node.js')).href);
const living = join(root, 'plugin', 'BcsLivingWorld', 'Source', 'BcsLivingWorld', 'Public');
const mapFile = join(root, 'world', 'world-base.bcsmap');
const work = mkdtempSync(join(tmpdir(), 'bcs-world-'));
after(() => rmSync(work, { recursive: true, force: true }));

function build() {
  for (const [id, key] of [['ws_core', 'BcsWorldMath'], ['ws_coast', 'BcsTerrain'], ['ws_zones', 'BcsZoneMath'], ['ai_core', 'BcsShipMotion'], ['ai_core', 'BcsShipPilot']]) {
    const feature = JSON.parse(readFileSync(join(root, 'presets', 'bausteine', `${id}.baustein.json`), 'utf8'));
    const shared = feature.slots.sharedTypes.find((s) => s.key === key);
    writeFileSync(join(work, `${key}.h`), `#pragma once\n${shared.code}\n`);
  }
  const launch = JSON.parse(readFileSync(join(root, 'presets', 'bausteine', 'dc_core.baustein.json'), 'utf8')).slots.definitions.find((d) => d.includes('::LaunchCurve('));
  writeFileSync(join(work, 'DroneLaunch.h'), `#pragma once\nstatic ${launch.replace('{{Class}}::', '')}\n`);
  const amount = JSON.parse(readFileSync(join(root, 'presets', 'bausteine', 'sp_core.baustein.json'), 'utf8')).slots.definitions.find((d) => d.includes('::UpdateAmount('));
  writeFileSync(join(work, 'SpawnerAmount.h'), `#pragma once\n${amount.replace('{{Class}}::', 'FSpawnerAmount::')}\n`);
  for (const f of ['unreal-mini.h', 'ship-pilot.h', 'main.cpp']) copyFileSync(join(here, 'world-math', f), join(work, f));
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
      execFileSync(cxx, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-I', work, '-I', living, join(work, 'main.cpp'), '-o', exe], { stdio: 'pipe' });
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
const ask = (lines, map = mapFile) => execFileSync(exe, [map], { input: `${lines.join('\n')}\n`, encoding: 'utf8', maxBuffer: 1 << 26 }).trim().split(/\r?\n/);

/** Feste Zufallsfolge, damit ein Fehlschlag wiederholbar ist. */
function random(seed) {
  let s = seed;
  return () => ((s = (s * 1103515245 + 12345) % 2147483648) / 2147483648);
}
const W = core.DEFAULT_WORLD_WIDTH;
const pack = new core.MapPack(readFileSync(mapFile));
// Mallorca, Gibraltar, Norwegen, die Nordseeküste und Fidschi an der Naht bei 180 Grad
const COASTS = [[39.86, 2.72], [36.12, -5.35], [62.15, 5.15], [53.87, 8.68], [-16.8, 179.99]];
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

test('Wetterzonen: am Rand nichts, innen alles, Löcher zählen als Rand', { skip }, () => {
  const [edge, half, full, hole, hard] = ask(['40 100 0', '40 80 0', '40 55 0', '40 20 0', '0 99 0'].map((z) => `zone ${W} ${z}`)).map((l) => l.split(' ').map(Number));
  assert.deepEqual(edge.slice(0, 2), [0, 0]);
  assert.deepEqual(half.slice(0, 2), [20, 0.5]);
  assert.deepEqual(full.slice(0, 2), [45, 1]);
  near(hole[0], 10, 1e-6, 'Abstand zum Loch');
  assert.deepEqual(hard.slice(0, 2), [1, 1]);
  // Bauplätze: gleicher Startwert, gleiche Folge wie seededRandom der App
  const next = core.seededRandom(7);
  near(edge[2], next(), 1e-8, 'erste Zufallszahl');
  near(edge[3], next(), 1e-8, 'zweite Zufallszahl');
});

/** Sucht Land rund um einen Weg, Punkt für Punkt mit der Rechnung der App. Findet nur, was größer als der Punktabstand ist. */
function landNear(a, b, clearance) {
  const way = { north: b.north - a.north, east: core.wrapEast(b.east - a.east) };
  const length = Math.hypot(way.north, way.east);
  const along = length > 0 ? 60 : 0;
  for (let i = 0; i <= along; i++) {
    const t = along ? i / along : 0;
    for (let ring = 0; ring <= 6; ring++) {
      for (let k = 0; k < (ring ? 36 : 1); k++) {
        const angle = (k / 36) * 2 * Math.PI;
        const { latitude, longitude } = core.worldToGeo({
          north: a.north + way.north * t + Math.cos(angle) * clearance * (ring / 6),
          east: a.east + way.east * t + Math.sin(angle) * clearance * (ring / 6),
        });
        if (pack.isLand(...core.geoToUnit(longitude, latitude), 16)) return true;
      }
    }
  }
  return false;
}

test('Sichere Orte und freie Wege: nie Land im Abstand, freies Wasser bleibt frei', { skip }, () => {
  const r = random(31);
  // Rund um echte Küsten, auch an der Naht bei 180 Grad. Orte mit 0,3 bis 5 km Abstand, Wege bis 30 km
  const cases = [];
  for (const [lat, lon] of COASTS) {
    for (let i = 0; i < 60; i++) {
      const a = core.geoToWorld({ latitude: lat + (r() - 0.5) * 0.5, longitude: lon + (r() - 0.5) * 0.5 });
      const angle = r() * 2 * Math.PI;
      const length = i % 2 ? r() * 3e6 : 0;
      cases.push({ a, b: { north: a.north + Math.cos(angle) * length, east: a.east + Math.sin(angle) * length }, clearance: 3e4 + r() * (i % 2 ? 5e4 : 47e4) });
    }
  }
  const geo = (p) => { const g = core.worldToGeo(p); return `${g.latitude} ${g.longitude}`; };
  const answers = ask(cases.map((c) => `sea ${W} ${geo(c.a)} ${geo(c.b)} ${c.clearance}`)).map((a) => a.split(' ').map(Number));
  let free = 0;
  let missed = 0;
  cases.forEach((c, i) => {
    const [isFree, tiles] = answers[i];
    assert.ok(tiles >= 1 && tiles <= 80, `${tiles} Kacheln`);
    // Etwas weniger Abstand, weil grobe Kacheln die Küste um ein Tausendstel ihrer Kante vereinfachen
    if (isFree) assert.ok(!landNear(c.a, c.b, c.clearance * 0.9), `Land im Weg: ${geo(c.a)} nach ${geo(c.b)}, ${c.clearance}`);
    else if (!landNear(c.a, c.b, c.clearance * 1.1)) missed++;
    free += isFree;
  });
  assert.ok(free > 40 && free < 260, `${free} von ${cases.length} frei`);
  assert.ok(missed <= cases.length * 0.03, `${missed} abgelehnt, obwohl kein Land in der Nähe ist`);
  // Mitten in Spanien, mitten im Atlantik und quer durch Mallorca
  assert.deepEqual(ask([`sea ${W} 40 -4 40 -4 1000`, `sea ${W} 40 -40 40 -40 5000000`, `sea ${W} 39.6 2.0 39.6 3.8 0`]).map((a) => a[0]), ['0', '1', '0']);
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

/** Höhenkachel der Grundkarte, entpackt für das Testprogramm (das Spiel nimmt dafür FCompression). */
const heightEntries = new Map(pack.heights.map((e) => [core.tileKey(e.stage, e.column, e.row), e]));
function planesFor(stage, column, row) {
  for (let s = stage; s >= 0; s--) {
    const entry = heightEntries.get(core.tileKey(s, column >> (stage - s), row >> (stage - s)));
    if (!entry) continue;
    if (!entry.size) return { args: '- 0 0 0' };
    const { precision, planes } = nodeCore.unpackHeightTile(pack.blob(entry));
    const file = join(work, `heights-${entry.stage}-${entry.column}-${entry.row}.bin`);
    writeFileSync(file, Buffer.concat([Buffer.from([precision.height, precision.relief, precision.cliff]), planes]));
    return { args: `${file.replaceAll('\\', '/')} ${entry.stage} ${entry.column} ${entry.row}`, file, entry };
  }
  return { args: '- 0 0 0' };
}
const tileOf = (lat, lon, stage) => core.tileAt(core.geoToWorld({ latitude: lat, longitude: lon }), stage);
const terrain = (tiles, bias = 0, heights = true) =>
  ask(tiles.map((t) => `terrain ${W} ${t.stage} ${t.column} ${t.row} ${bias} ${heights ? planesFor(t.stage, t.column, t.row).args : '- 0 0 0'}`)).map((a) => JSON.parse(a));
const SIDE = 65;

test('Höhen der Grundkarte liest das Spiel wie die App', { skip }, () => {
  const { file, entry } = planesFor(12, ...Object.values(tileOf(39.8, 2.75, 12)).slice(1));
  const tile = nodeCore.decodeHeightTile(pack.blob(entry));
  const n = ask([`heights ${W} ${file.replaceAll('\\', '/')}`])[0].split(' ').map(Number);
  assert.equal(n[0], 1);
  let at = 1;
  for (let i = 0; i < tile.height.length; i += 7) {
    near(n[at++], tile.height[i], 1e-2, 'Höhe');
    near(n[at++], tile.relief[i], 1e-2, 'Rauheit');
    near(n[at++], tile.cliff[i], 1e-5, 'Steilheit');
  }
  near(n[at], tile.height[(20 + core.HEIGHT_BORDER) * core.HEIGHT_SAMPLES + 10 + core.HEIGHT_BORDER], 1e-2, 'auf einem Punkt gilt sein Wert');
  assert.ok(Math.max(...tile.height) > 300, 'die Berge Mallorcas');
});

test('Gelände: Netz ist heil, Land über und Meer unter dem Wasser', { skip }, () => {
  for (const stage of [11, 13, 15]) {
    for (const [lat, lon] of COASTS) {
      const t = tileOf(lat, lon, stage);
      const around = [];
      for (let r = -1; r <= 1; r++) for (let c = -1; c <= 1; c++) around.push({ stage, column: core.wrapColumn(t.column + c, stage), row: t.row + r });
      for (const m of terrain(around)) {
        if (!m.vertices) continue;
        assert.deepEqual([m.wrongWay, m.badIndex, m.badNormals, m.badBlocks], [0, 0, 0, 0]);
        assert.ok(m.triangles <= 64 * 64 * 2 + 64 * 4 * 2, `${m.triangles} Dreiecke`);
        assert.ok(m.blocks <= 1024, `${m.blocks} Blöcke`);
        assert.equal(m.height.length, SIDE * SIDE);
        m.height.forEach((z, i) => {
          assert.ok(Number.isFinite(z) && z >= -3000.01 && z < 900000 * 2.5, `Höhe ${z}`);
          // Die Wasserlinie liegt genau auf der Küste
          if (m.shore[i] > 100) assert.ok(z > 0, `Land unter Wasser: ${z} bei ${m.shore[i]} cm`);
          if (m.shore[i] < -100) assert.ok(z < 0, `Meer über Wasser: ${z} bei ${m.shore[i]} cm`);
        });
      }
    }
  }
});

test('Gelände: Nachbarn passen ohne Stufe zusammen, auch über 180 Grad', { skip }, () => {
  for (const stage of [11, 14, 16]) {
    for (const [lat, lon] of COASTS) {
      const t = tileOf(lat, lon, stage);
      for (const [column, row] of [[1, 0], [0, 1]]) {
        const [a, b] = terrain([t, { stage, column: core.wrapColumn(t.column + column, stage), row: t.row + row }]);
        if (!a.vertices || !b.vertices) continue;
        for (let i = 0; i < SIDE; i++) {
          const here = column ? a.height[i * SIDE + SIDE - 1] : a.height[(SIDE - 1) * SIDE + i];
          const there = column ? b.height[i * SIDE] : b.height[i];
          near(here, there, 0.5, `Stufe ${stage} bei ${lat} ${lon}, Punkt ${i}`);
        }
      }
    }
  }
});

test('Gelände: Strand läuft flach aus, Klippe steigt steil', { skip }, () => {
  const spots = COASTS.map(([lat, lon]) => tileOf(lat, lon, 16));
  const wide = spots.flatMap((t) => [-2, -1, 0, 1, 2].flatMap((c) => [-2, -1, 0, 1, 2].map((r) => ({ stage: 16, column: core.wrapColumn(t.column + c, 16), row: t.row + r }))));
  const profile = (bias) => {
    const beach = [], shallow = [];
    for (const m of terrain(wide, bias)) {
      m.shore?.forEach((d, i) => {
        if (d > 2000 && d < 4000) beach.push(m.height[i]);
        if (d < -9000 && d > -11000) shallow.push(m.height[i]);
      });
    }
    assert.ok(beach.length > 50 && shallow.length > 50, `${beach.length} und ${shallow.length} Punkte an der Küste`);
    const mean = (l) => l.reduce((a, b) => a + b, 0) / l.length;
    return [mean(beach), mean(shallow)];
  };
  const [beach, shallow] = profile(-1);
  assert.ok(beach < 400, `Strand 30 m hinter dem Wasser im Mittel ${beach} cm hoch`);
  assert.ok(shallow > -600, `Strand 100 m davor ${shallow} cm tief`);
  const [cliff, deep] = profile(1);
  assert.ok(cliff > 900, `Klippe 30 m hinter dem Wasser im Mittel ${cliff} cm hoch`);
  assert.ok(deep < -2900, `vor der Klippe ${deep} cm tief`);
});

test('Tiefes Wasser: Boden sinkt nur im Meer, rundum flach auslaufend, und kein Block versperrt das Becken', { skip }, () => {
  let looked = 0;
  for (const [lat, lon] of COASTS) {
    const t = tileOf(lat, lon, 16);
    const around = [-3, -2, -1, 0, 1, 2, 3].flatMap((c) => [-3, -2, -1, 0, 1, 2, 3].map((r) => ({ stage: 16, column: core.wrapColumn(t.column + c, 16), row: t.row + r })));
    const cell = W / 2 ** 16 / 64;
    const at = terrain(around, -1).findIndex((m) => m.shore?.some((d) => d > 500) && m.shore[32 * SIDE + 32] < -1500 && m.height[32 * SIDE + 32] > -900);
    if (at < 0) continue;
    looked++;
    const line = `terrain ${W} 16 ${around[at].column} ${around[at].row} -1 ${planesFor(16, around[at].column, around[at].row).args}`;
    const [yaw, length, width, depth] = [0.7, 15000, 4000, 1200];
    const [before, , after] = ask([line, `basin ${W} ${-32 * cell} ${32 * cell} ${yaw} ${length} ${width} ${depth}`, line]).map((a) => (a === 'ok' ? null : JSON.parse(a)));
    assert.deepEqual([after.wrongWay, after.badIndex, after.badNormals, after.badBlocks], [0, 0, 0, 0]);
    let inside = 0;
    after.height.forEach((z, i) => {
      const [north, east] = [(32 - Math.floor(i / SIDE)) * cell, ((i % SIDE) - 32) * cell];
      const along = Math.max(Math.abs(north * Math.cos(yaw) + east * Math.sin(yaw)) - length, 0);
      const across = Math.max(Math.abs(east * Math.cos(yaw) - north * Math.sin(yaw)) - width, 0);
      if (after.shore[i] > 0) return near(z, before.height[i], 1e-3, 'Land bleibt');
      near(z, Math.min(before.height[i], Math.hypot(along, across) / 2 - depth), 0.5, 'Boden');
      if (along + across === 0) inside++;
    });
    assert.ok(inside > 50, `${inside} Punkte im Becken`);
    assert.ok(after.basinTop < -depth + 1400 / 2 && after.basinTop > -1e8, `Block im Becken nur ${after.basinTop} cm tief`);
  }
  assert.ok(looked >= 2, `${looked} Küsten geprüft`);
});

test('Kaimauer: kein Strand, tief direkt an der Uferlinie, flacher Boden dahinter, und nur in der Zone', { skip }, () => {
  let looked = 0;
  const top = 308;
  for (const [lat, lon] of COASTS) {
    const t = tileOf(lat, lon, 16);
    const around = [-3, -2, -1, 0, 1, 2, 3].flatMap((c) => [-3, -2, -1, 0, 1, 2, 3].map((r) => ({ stage: 16, column: core.wrapColumn(t.column + c, 16), row: t.row + r })));
    const cell = W / 2 ** 16 / 64;
    const at = terrain(around, -1).findIndex((m) => m.shore && Math.abs(m.shore[32 * SIDE + 32]) < cell * 12);
    if (at < 0) continue;
    looked++;
    const line = `terrain ${W} 16 ${around[at].column} ${around[at].row} -1 ${planesFor(16, around[at].column, around[at].row).args}`;
    const half = 20.5 * cell;
    const [before, , after, , again] = ask([line, `quay ${W} ${-32 * cell} ${32 * cell} ${half} ${top}`, line, `quay ${W} 0 0 0 0`, line]).map((a) => (a === 'ok' ? null : JSON.parse(a)));
    assert.deepEqual([after.wrongWay, after.badIndex, after.badNormals, after.badBlocks], [0, 0, 0, 0]);
    assert.deepEqual(again.height, before.height);
    const count = [0, 0];
    after.height.forEach((z, i) => {
      if (Math.max(Math.abs(Math.floor(i / SIDE) - 32), Math.abs((i % SIDE) - 32)) > 20) return near(z, before.height[i], 1e-3, 'außerhalb bleibt alles');
      const shore = after.shore[i];
      if (shore <= 0) { count[0]++; assert.ok(z <= -400 && z <= Math.max(-3000, (shore - 100) * 4) + 1, `Wasser ${-shore} cm vor der Mauer nur ${-z} cm tief`); }
      else if (shore < 8000) { count[1]++; near(z, Math.min((shore - 100) * 4, top), 1, `Boden ${shore} cm hinter der Mauer`); }
    });
    assert.ok(count[0] > 20 && count[1] > 20, `${count} Punkte vor und hinter der Mauer`);
  }
  assert.ok(looked >= 2, `${looked} Küsten geprüft`);
});

test('Küste: Das Land liegt links vom Weg, sonst stünden Kaimauern verkehrt herum', { skip }, () => {
  const [right, wrong] = ask(COASTS.map(([lat, lon]) => `banks ${W} ${Object.values(tileOf(lat, lon, 16)).join(' ')}`)).map((a) => a.split(' ').map(Number)).reduce((a, b) => [a[0] + b[0], a[1] + b[1]]);
  assert.ok(right > 50 && wrong <= right * 0.02, `${right} richtig, ${wrong} falsch`);
  // Und die Mauern des Bausatzes stehen mit der Vorderseite zum Wasser
  const [good, bad] = ask(COASTS.map(([lat, lon]) => `walls ${W} ${Object.values(tileOf(lat, lon, 16)).join(' ')}`)).map((a) => a.split(' ').map(Number)).reduce((a, b) => [a[0] + b[0], a[1] + b[1]]);
  assert.ok(good > 500 && bad <= good * 0.05, `${good} Mauern richtig, ${bad} falsch herum`);
});

test('Gelände ohne Höhendaten und offenes Meer', { skip }, () => {
  const [flat] = terrain([tileOf(53.8, 8.75, 13)], 0, false);
  assert.ok(flat.maxHeight > 500 && flat.maxHeight < 6000, `ohne Höhen etwa so hoch wie LandHeight: ${flat.maxHeight}`);
  const [sea] = terrain([tileOf(40, -40, 14)]);
  assert.equal(sea.vertices, 0);
});

test('Hafen: tief bis an die Kaimauer, dahinter flach, Nachbarn passen zusammen', { skip }, () => {
  // Ringsum nur Land, alles Wasser kommt aus world/waterways
  const [w, s, e, n] = [9.84, 53.5, 10.05, 53.56];
  const land = [[nodeCore.prepareRing([5, 50, 5, 57, 15, 57, 15, 50, 5, 50])]];
  const [west, north] = core.geoToUnit(w, n);
  const [east, south] = core.geoToUnit(e, s);
  const water = nodeCore.prepareWaterways([JSON.parse(readFileSync(join(root, 'world', 'waterways', 'hamburg.json'), 'utf8'))]);
  const blobs = [];
  let at = core.MAP_HEADER_SIZE;
  const write = (b) => {
    blobs.push(b);
    at += b.length;
    return at - b.length;
  };
  const entries = nodeCore.buildPyramid({ coarse: land, fine: land, coarseStage: 7, worldStage: 7, detail: [{ west, east, north, south, stage: 15 }], water, write });
  const { header, tail } = core.encodeIndex(entries, { name: 'Hamburg', sources: [], worldStage: 7, regions: [] }, at);
  const file = join(work, 'hamburg.bcsmap');
  writeFileSync(file, Buffer.concat([header, ...blobs, tail]));

  // HafenCity mit der Elbphilharmonie: Kaimauern am echten Ufer, Pflaster ohne Lücken und nicht über dem Wasser
  const middle = tileOf(53.5411, 9.9841, 15);
  const paved = ask([[0, 0], [1, 0], [0, 1], [-1, 1]].map(([x, y]) => `paving ${W} 15 ${middle.column + x} ${middle.row + y}`), file).map((a) => a.split(' ').map(Number));
  for (const [good, open, over] of paved) assert.ok(good > 40000 && open <= 4 && over <= 4, `${good} gepflastert, ${open} offen, ${over} über Wasser`);

  // Waltershofer Hafen, Köhlbrand, Landungsbrücken, Norderelbe
  for (const [lat, lon] of [[53.535, 9.905], [53.52, 9.939], [53.5445, 9.967], [53.535, 10.02]]) {
    const t = tileOf(lat, lon, 16);
    const [m, right, below] = ask([t, { ...t, column: t.column + 1 }, { ...t, row: t.row + 1 }].map((x) => `terrain ${W} 16 ${x.column} ${x.row} 0 - 0 0 0`), file).map((a) => JSON.parse(a));
    assert.deepEqual([m.wrongWay, m.badIndex, m.badNormals, m.badBlocks], [0, 0, 0, 0]);
    let deep = 0;
    for (const p of [m, right, below]) {
      p.shore?.forEach((d, i) => {
        if (d < -1500) {
          deep++;
          assert.ok(p.height[i] < -1000, `15 m vor dem Kai nur ${p.height[i]} cm tief`);
        }
        if (d > 200 && d < 5000) assert.ok(p.height[i] > 100 && p.height[i] <= 401, `Kai ${p.height[i]} cm hoch`);
      });
    }
    assert.ok(deep > 200, `bei ${lat} ${lon} kaum Wasser`);
    for (let i = 0; i < SIDE; i++) {
      if (right.vertices && m.vertices) near(m.height[i * SIDE + SIDE - 1], right.height[i * SIDE], 0.5, `Naht nach Osten bei ${lat} ${lon}`);
      if (below.vertices && m.vertices) near(m.height[(SIDE - 1) * SIDE + i], below.height[i], 0.5, `Naht nach Süden bei ${lat} ${lon}`);
    }
  }
});

test('Start der Drohne ist am anderen Ende der Welt so ruhig wie am Ursprung', { skip }, () => {
  const steps = Array.from({ length: 241 }, (_, i) => i / 240);
  const hawaii = core.geoToWorld({ latitude: 21, longitude: -157 });
  const way = (north, east) => ask(steps.map((e) => `launch ${W} ${north} ${east} ${e}`)).map((a) => a.split(' ').map(Number));
  const here = way(0, 0);
  const there = way(hawaii.north, hawaii.east);
  assert.deepEqual(here[0], [0, 0, 0]);
  assert.deepEqual(here.at(-1), [-8000, 900, 4000]);
  here.forEach((p, i) => p.forEach((v, axis) => near(there[i][axis], v, 0.001, `Bild ${i}, Achse ${axis}`)));
});

test('Spawner: Anzahl bleibt in den Grenzen, Pause, Neustart und Obergrenze', { skip }, () => {
  // Min Max Gesamt Auffüllen Pause, Ereignisse. Antwort: Lebende nach jeder von 60 Sekunden
  const run = (setup, ...events) => ask([`spawner ${W} ${setup} ${events.join(' ')} 0 end`])[0].trim().split(' ').map(Number);
  const plain = run('2 4 0 1 10', '5 on');
  assert.equal(plain[4], 0, 'vor dem Start nichts');
  assert.ok(plain[6] >= 2 && plain.every((n) => n <= 4), `${plain}`);
  assert.equal(new Set(plain.slice(6)).size, 1, 'ohne Verluste kommt nichts dazu');
  // Genau 3: nach einem Verlust bei Sekunde 20 fehlt einer bis zum Ende der Pause
  const lost = run('3 3 0 1 10', '0 on', '20 lose');
  assert.deepEqual([lost[19], lost[20], lost[28], lost[31]], [3, 2, 2, 3]);
  assert.equal(run('3 3 0 0 10', '0 on', '20 lose').at(-1), 2, 'ohne Auffüllen bleibt die Lücke');
  assert.equal(run('3 3 4 1 1', '0 on', '20 lose', '30 lose', '40 lose').at(-1), 1, 'höchstens vier insgesamt');
  // Zone verlassen: kein Nachschub. Wieder hinein: aufgefüllt
  const again = run('3 3 0 1 5', '0 on', '10 off', '12 lose', '40 on');
  assert.deepEqual([again[30], again[42]], [2, 3]);
});

test('Schiffs-KI: läuft an echten Küsten nie auf Grund und kommt um Inseln herum', { skip }, () => {
  const r = random(5);
  const voyages = [];
  for (const [lat, lon] of [...COASTS, [37.6, 24.8], [59.8, 24.0], [44.0, 15.0]]) {
    for (let i = 0; i < 12; i++) voyages.push([lat + (r() - 0.5) * 0.5, lon + (r() - 0.5) * 0.5, r() * 360, r(), lat + (r() - 0.5) * 0.5, lon + (r() - 0.5) * 0.5, 0.5 + r() * 0.5, 1200]);
  }
  // Starts an Land zählen nicht, auch keine so dicht davor, dass das Schiff bei seiner Fahrt nicht mehr drehen kann
  const runs = ask(voyages.map((v) => `voyage ${W} ${v.join(' ')}`)).map((a) => a.split(' ').map(Number)).map((n, i) => ({ n, v: voyages[i] })).filter(({ n }) => n[0] >= 90000);
  assert.ok(runs.length > 40, `${runs.length} Fahrten`);
  for (const { n, v } of runs) assert.ok(n[1] > 10000, `nur ${n[1]} cm bis zur Küste: ${v.join(' ')}`);
  // Einmal um Gibraltar und um die Spitze von Menorca: der gerade Weg führt über Land
  for (const a of ask([`voyage ${W} 36.16 -5.32 180 0 36.12 -5.40 0.7 3000`, `voyage ${W} 40.15 3.7 90 0 39.75 4.3 1 9000`])) {
    const [, shore, left] = a.split(' ').map(Number);
    assert.ok(shore > 10000 && left <= 50000, a);
  }
});

test('Schiffs-KI: dreht dicht vor Land noch ab und kommt aus dem Stand frei', { skip }, () => {
  // Abstand zum Land voraus in cm und Fahrt: volle Fahrt braucht 600 m, halbe 550 m, aus dem Stand reichen 300 m
  const r = random(9);
  const tries = [[80000, 1], [60000, 1], [55000, 0.5], [30000, 0]].flatMap(([ahead, speed]) => [...COASTS, [39.45, 2.65], [36.1, -5.2], [59.8, 24.0], [44.0, 15.0]]
    .flatMap(([lat, lon]) => [0, 1, 2].map(() => `${lat + (r() - 0.5) * 0.3} ${lon + (r() - 0.5) * 0.3} ${ahead} ${speed}`)));
  const runs = ask(tries.map((t) => `ashore ${W} ${t}`)).map((a, i) => ({ a, t: tries[i] })).filter(({ a }) => a !== 'none');
  assert.ok(runs.length > 30, `${runs.length} Versuche`);
  for (const { a, t } of runs) assert.ok(Number(a.split(' ')[0]) > 3000, `${t}: nur ${a} cm bis zur Küste`);
  assert.ok(runs.some(({ a }) => a.endsWith(' 1')), 'nie zurück gefahren');
});

test('Schiffs-KI: mehrere Schiffe halten Abstand zum Ziel und zueinander', { skip }, () => {
  // Offene See mit stehendem und fahrendem Ziel, mit wenigen und vielen Schiffen, und einmal vor Mallorca
  const setups = [['40 -40 0 5 80000 1500', 80000], ['40 -40 700 5 80000 1500', 80000], ['40 -40 700 8 80000 1500', 80000], ['40 -40 0 4 250000 1500', 250000], ['39.95 2.75 0 4 120000 1500', 120000],
    // Turm mit kurzer Reichweite: AIMinRange 800 m, Kampfabstand davon drei Viertel
    ['40 -40 300 3 60000 1500', 60000, 0.8], ['40 -40 700 3 60000 1500', 60000, 0.6]];
  const answers = ask(setups.map(([setup]) => `fleet ${W} ${setup}`));
  setups.forEach(([setup, distance, share = 0], i) => {
    const [together, mean, shore, inside] = answers[i].split(' ').map(Number);
    assert.ok(together > 30000, `${setup}: zwei Schiffe nur ${together} cm auseinander`);
    assert.ok(mean > distance * 0.7 && mean < distance * 1.6, `${setup}: im Mittel ${mean} cm vom Ziel`);
    assert.ok(shore > 10000, `${setup}: ${shore} cm bis zur Küste`);
    assert.ok(inside >= share, `${setup}: Ziel nur ${inside * 100} % der Zeit in Reichweite`);
  });
});

test('Umlauf: der Ozean wandert nur mit UpdateOcean, sonst wird das Wasser nicht neu gebaut', () => {
  const gather = JSON.parse(readFileSync(join(root, 'presets', 'bausteine', 'ws_wrap.baustein.json'), 'utf8')).slots.definitions.find((d) => d.includes('::GatherActors()'));
  const skipOcean = gather.indexOf('OceanActors.Contains(Actor)');
  assert.ok(skipOcean > 0 && skipOcean < gather.indexOf('ShiftActor(Actor'), 'GatherActors muss die Actors des Ozeans auslassen');
});

test('Ozean: wird vor dem Anmelden vorbereitet, sonst kann ein gepacktes Spiel beim Laden hängen bleiben', () => {
  // SetMobility meldet das Wasser neu an. Ohne PrecachePSOs dazwischen folgt eine Ensure, und deren Speicherabbild kann das Spiel blockieren
  const move = JSON.parse(readFileSync(join(root, 'presets', 'bausteine', 'ws_ocean.baustein.json'), 'utf8')).slots.definitions.find((d) => d.includes('::UpdateOcean('));
  const order = ['Drawn->UnregisterComponent()', 'Root->SetMobility(', 'Drawn->PrecachePSOs()', 'Drawn->RegisterComponent()'].map((call) => move.indexOf(call));
  assert.ok(order.every((at, index) => at > (index ? order[index - 1] : 0)), 'Reihenfolge: abmelden, Mobility, vorbereiten, anmelden');
});

test('Bewegliche Teile: werden wie der Ozean vor dem Anmelden vorbereitet, wenn sie erst beim Start beweglich werden', () => {
  const places = { tu_core: ['::ResolveSockets(', 'Runtime.Part'], mouse_control: ['::ResolveMouseAxes(', 'Part'], h_zones: ['::ResolveZones(', 'Mesh'], fx_motion: ['::LinkMotion(', 'Part'] };
  for (const [id, [name, part]] of Object.entries(places)) {
    const code = JSON.parse(readFileSync(join(root, 'presets', 'bausteine', `${id}.baustein.json`), 'utf8')).slots.definitions.find((d) => d.includes(name));
    const calls = [`if (${part}->Mobility != EComponentMobility::Movable)`, 'UnregisterComponent()', 'SetMobility(EComponentMobility::Movable)', 'PrecachePSOs()', 'RegisterComponent()'];
    const order = calls.map((call) => code.indexOf(call.startsWith('if') ? call : `\t${part}->${call}`));
    assert.ok(order.every((at, index) => at > (index ? order[index - 1] : 0)), `${id}: nur wenn nötig, dann abmelden, Mobility, vorbereiten, anmelden`);
  }
});

test('Himmelslicht: wandert mit der Atmosphäre und wird neu aufgenommen, sonst fehlt es weit weg vom Ursprung', () => {
  const slots = JSON.parse(readFileSync(join(root, 'presets', 'bausteine', 'ws_ocean.baustein.json'), 'utf8')).slots;
  const add = slots.definitions.find((d) => d.includes('::AddSky('));
  assert.match(add, /FindComponentByClass<USkyLightComponent>/);
  assert.match(add, /bRealTimeCapture/);
  const move = slots.definitions.find((d) => d.includes('::UpdateOcean('));
  assert.match(move, /Sky->SetWorldLocation\(OceanCenter \+ SkyOffsets\[Index\]\);\s+Sky->MarkRenderStateDirty\(\);/);
});
