/**
 * Echte Häuser: aus dem 3D-Gebäudemodell der Stadt (scripts/lib/city-buildings.mjs) wird eine kleine Datei. Geprüft an einer
 * erfundenen Stadt im selben Aufbau, ohne die echten Daten.
 */
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { after, test } from 'node:test';
import { fileURLToPath } from 'node:url';
import { inflateSync } from 'node:zlib';
import { convert, HOUSE, kindOf, markPartyWalls, packCity, plane, readCityGml, shortId, TILE, utmToGeo, WALL } from '../lib/city-buildings.mjs';
import { city, court, gable, step } from './city-buildings.gml.mjs';

const here = dirname(fileURLToPath(import.meta.url));
const root = join(here, '..', '..');
const work = mkdtempSync(join(tmpdir(), 'bcs-city-'));
after(() => rmSync(work, { recursive: true, force: true }));
const cxx = [process.env.CXX, 'g++', 'clang++'].filter(Boolean).find((c) => spawnSync(c, ['--version']).status === 0);

const { equator, from } = plane(53.55);
const toPlane = (east, north) => from(...utmToGeo(east, north));
const read = (...members) => [...readCityGml(city(...members))].map((b) => convert(b, toPlane));
const outward = (house, wall) => {
  const [a, b] = [house.points[wall.chain[0]], house.points[wall.chain.at(-1)]], l = Math.hypot(b[0] - a[0], b[1] - a[1]);
  return [-(b[1] - a[1]) / l, (b[0] - a[0]) / l];
};

test('Koordinaten: UTM wird Breite und Länge, eine Einheit ist 1 cm, Norden ist oben', () => {
  const [lat, lon] = utmToGeo(500000, 5934000);
  assert.ok(Math.abs(lon - 9) < 1e-9 && lat > 53.5 && lat < 53.6);
  const [a, b, c] = [toPlane(565000, 5934000), toPlane(565100, 5934000), toPlane(565000, 5934100)];
  assert.ok(Math.abs(b[1] - a[1] - 10000) < 60 && Math.abs(c[0] - a[0] - 10000) < 60);
  assert.ok(Math.abs(b[0] - a[0]) < 200, 'Osten des UTM-Gitters weicht hier um knapp ein Grad ab');
});

test('Satteldach: vier Wände mit Giebeln nach außen, gemeinsame Traufe trotz ungenauer Vorlage', () => {
  const [house] = read(gable('DEHH1', 0, 0));
  assert.equal(house.height, 11);
  assert.equal(house.points.length, 6);
  assert.equal(house.roof.length, 4);
  assert.deepEqual(house.walls.map((w) => w.chain.length).sort(), [2, 2, 3, 3]);
  const sum = house.walls.map((w) => outward(house, w)).reduce((s, n) => [s[0] + n[0], s[1] + n[1]], [0, 0]);
  assert.ok(Math.hypot(...sum) < 0.02);
  const middle = [0, 1].map((k) => house.points.reduce((s, p) => s + p[k], 0) / 6);
  for (const wall of house.walls) {
    const [a, b] = [house.points[wall.chain[0]], house.points[wall.chain.at(-1)]], n = outward(house, wall);
    assert.ok(((a[0] + b[0]) / 2 - middle[0]) * n[0] + ((a[1] + b[1]) / 2 - middle[1]) * n[1] > 0);
  }
});

test('Innenhof: Loch im Dach, Wände schauen in den Hof', () => {
  const [house] = read(court('DEHH2', 0, 0, { name: 'Haus &amp; Hof' }));
  assert.equal(house.name, 'Haus & Hof');
  assert.equal(house.kind, HOUSE.office);
  assert.equal(house.walls.length, 8);
  const area = house.roof.reduce((s, t) => { const [p, q, r] = t.map((i) => house.points[i]); return s + ((q[0] - p[0]) * (r[1] - p[1]) - (r[0] - p[0]) * (q[1] - p[1])) / 2e4; }, 0);
  assert.ok(Math.abs(area - 1040) < 5, `Dachfläche ${area}`);
});

test('Stufe zwischen zwei Dächern zählt als innen, Wand zum Nachbarn als Brandwand', () => {
  const houses = read(gable('A', 0, 0), gable('B', 12, 0), step('C', 60, 0));
  assert.equal(markPartyWalls(houses), 2);
  assert.deepEqual(houses.map((h) => h.walls.filter((w) => w.kind === WALL.party).length), [1, 1, 0]);
  assert.equal(houses[2].walls.filter((w) => w.kind === WALL.inner).length, 1);
  assert.equal(houses[2].kind, HOUSE.warehouse);
});

test('Datei: Kopf, Liste und Kacheln passen zusammen, gleiche Häuser geben dieselbe Datei', () => {
  const houses = read(gable('A', 0, 0), court('B', 400, 0), step('C', 60, 0));
  const file = packCity(houses, { equator, note: 'Quelle' });
  assert.equal(file.toString('ascii', 0, 4), 'BCSC');
  assert.equal(file.readDoubleLE(16), TILE);
  const tiles = file.readUInt32LE(24), at = 32 + file.readUInt32LE(28);
  let count = 0, end = at + tiles * 24;
  for (let i = 0; i < tiles; i++) {
    assert.equal(file.readUInt32LE(at + i * 24 + 8), end);
    end += file.readUInt32LE(at + i * 24 + 12);
    count += file.readUInt32LE(at + i * 24 + 20);
  }
  assert.equal(end, file.length);
  assert.equal(count, 3);
  assert.ok(file.equals(packCity([...houses].reverse(), { equator, note: 'Quelle' })));
});

test('Kennungen bleiben eindeutig, auch wenn groß und klein nicht zählt', () => {
  assert.equal(shortId('DEHHALKAJ0000pTk'), 'HH_J0000PTK_160');
  const ids = ['DEHHALKAJ0000yvD', 'DEHHALKAJ0000yVd', 'DEHHALKAJ0000YVD', 'DEHHALKAJ0000Yvd'].map(shortId);
  assert.equal(new Set(ids.map((id) => id.toLowerCase())).size, ids.length);
  assert.match(shortId('fremd-1x'.replace('-', '_')), /^FREMD_1X_\d+$/);
});

test('Gebäudefunktionen aus dem Liegenschaftskataster', () => {
  const kinds = { '31001_1010': 'home', '31001_1120': 'shop', '31001_2010': 'shop', '31001_2020': 'office', '31001_2143': 'warehouse', '31001_2463': 'small', '31001_3041': 'church', '31001_3020': 'office', '51009_1610': 'roof', '51003_1205': 'tower' };
  for (const [code, kind] of Object.entries(kinds)) assert.equal(kindOf(code), HOUSE[kind], code);
});

test('Im Spiel: Wände, Dächer und Module stehen richtig herum, Häuser lassen sich ersetzen', { skip: cxx ? false : 'kein C++-Compiler' }, (t) => {
  const houses = read(gable('A', 0, 0), gable('B', 12, 0), court('C', 0, 20), step('D', 60, 0));
  markPartyWalls(houses);
  const file = packCity(houses, { equator, note: 'Quelle' });
  const list = 32 + file.readUInt32LE(28);
  assert.equal(file.readUInt32LE(24), 1, 'alle Häuser in einer Kachel');
  writeFileSync(join(work, 'city'), file);
  writeFileSync(join(work, 'tile'), inflateSync(file.subarray(file.readUInt32LE(list + 8))));
  const binary = join(work, process.platform === 'win32' ? 'city.exe' : 'city-test');
  const built = spawnSync(cxx, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-Wno-unknown-warning-option', '-I', join(root, 'plugin', 'BcsLivingWorld', 'Source', 'BcsLivingWorld', 'Public'), join(here, 'city-buildings.cpp'), '-o', binary], { encoding: 'utf8' });
  assert.equal(built.status, 0, built.stderr);
  const run = spawnSync(binary, [join(work, 'city'), join(work, 'tile')], { encoding: 'utf8' });
  assert.equal(run.status, 0, run.stdout + run.stderr);
  t.diagnostic(run.stdout.trim());
});
