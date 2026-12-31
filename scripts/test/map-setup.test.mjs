// Karteninstallation, wie das Editor-Plugin sie startet: Kopie des Skripts ohne Repo, Ausgabe als JSON-Zeilen.
import { test, after } from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createServer } from 'node:http';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, statSync, utimesSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { downloadFile } from '../lib/map-download.mjs';
import { defaultCacheDir, loadMapCatalog, resolveSelection } from '../lib/map-setup.mjs';
import { partsFile, splitEvenly, threadCount } from '../lib/map-parts.mjs';
import { copyMapTool } from '../lib/map-tool.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const work = mkdtempSync(join(tmpdir(), 'bcs map ')); // mit Leerzeichen, wie "Unreal Projects"
after(() => rmSync(work, { recursive: true, force: true }));
const tool = copyMapTool(root, join(work, 'Plugin'));
const cache = join(work, 'cache');
const project = join(work, 'ShipTest');
mkdirSync(project);

function run(...args) {
  const r = spawnSync(process.execPath, [join(tool, 'scripts', 'world-map.mjs'), ...args, '--cache', cache, '--json'], { encoding: 'utf8', cwd: work });
  assert.match(r.stdout, /^[\x00-\x7f]*$/, 'Ausgabe muss ASCII sein, das Plugin liest sie stückweise');
  const events = r.stdout.trim().split('\n').map((l) => JSON.parse(l));
  return { status: r.status, events, of: (type) => events.filter((e) => e.type === type) };
}

test('Katalog: ids eindeutig, Befehle gibt es, Quellen sind bekannt', () => {
  const catalog = loadMapCatalog(root);
  const options = catalog.groups.flatMap((g) => g.options);
  assert.equal(new Set(options.map((o) => o.id)).size, options.length);
  const script = readFileSync(join(root, 'scripts', 'world-map.mjs'), 'utf8');
  for (const o of options) {
    assert.match(o.id, /^[\w.-]+$/, `${o.id}: passt nicht in die Kommandozeile des Plugins`);
    assert.ok(o.name && o.description && o.sizeMb > 0, o.id);
    assert.ok(o.args.length || existsSync(join(root, o.ready)), `${o.id}: weder args noch fertiges Paket`);
    for (const n of o.needs) assert.ok(catalog.sources[n], `${o.id}: Quelle ${n} fehlt`);
    if (o.requires) assert.ok(catalog.groups.some((g) => g.id === o.requires), `${o.id}: Gruppe ${o.requires} fehlt`);
    const at = o.args.indexOf('--region');
    if (at >= 0) assert.match(script, new RegExp(`^  '?${o.args[at + 1]}'?: \\[`, 'm'), `Revier ${o.args[at + 1]} kennt world-map.mjs nicht`);
  }
  for (const s of Object.keys(catalog.sources)) assert.match(script, new RegExp(`^  '?${s}'?: \\(\\) =>`, 'm'), `Quelle ${s} fehlt in rawFiles`);
});

test('Auswahl: ohne Angabe die erste Karte, Welt und Revier zusammen, zwei Weltkarten nicht', () => {
  const catalog = loadMapCatalog(root);
  assert.deepEqual(resolveSelection(catalog, []).ids, ['grob']);
  assert.ok(resolveSelection(catalog, []).ready);
  const both = resolveSelection(catalog, ['deutsche-bucht', 'osm-world']);
  assert.deepEqual(both.args, ['--osm-world', '--region', 'deutsche-bucht']);
  assert.deepEqual(both.needs, ['natural-earth', 'osm']);
  assert.equal(both.ready, undefined);
  assert.equal(resolveSelection(catalog, ['nordsee']).ready, undefined);
  assert.throws(() => resolveSelection(catalog, ['grob', 'osm-world']), /nur eine/);
  // Feine Höhen gibt es nur in Revieren, das muss vor dem großen Download auffallen
  assert.throws(() => resolveSelection(catalog, ['feine-hoehen']), /Reviere/);
  assert.deepEqual(resolveSelection(catalog, ['feine-hoehen', 'nordsee']).args, ['--region', 'nordsee', '--heights', '12']);
  assert.throws(() => resolveSelection(catalog, ['mond']), /mond/);
});

test('Zwischenspeicher: Repo, Kopie mit Repo, Kopie ohne Repo', () => {
  assert.equal(defaultCacheDir(root), join(root, 'out', 'world'));
  assert.equal(defaultCacheDir(tool), join(root, 'out', 'world'));
  const alone = join(work, 'alone');
  mkdirSync(alone);
  writeFileSync(join(alone, 'tool.json'), JSON.stringify({ node: 'x', repo: join(work, 'weg') }));
  assert.match(defaultCacheDir(alone, { platform: 'darwin', home: 'H', env: {} }), /Library.Caches/);
  assert.match(defaultCacheDir(alone, { platform: 'win32', home: 'H', env: { LOCALAPPDATA: 'L' } }), /^L.ue-baseclass-studio/);
});

test('Kopie im Plugin installiert die mitgelieferte Karte und meldet den Zustand', () => {
  const before = run('status', project);
  assert.equal(before.status, 0);
  assert.equal(before.of('status')[0].installed, null);

  const setup = run('setup', project, '--select', 'grob');
  assert.equal(setup.status, 0, JSON.stringify(setup.events));
  assert.equal(setup.of('done').length, 1);
  assert.deepEqual(readFileSync(join(project, 'Content', 'WorldMap', 'World.bcsmap')), readFileSync(join(root, 'world', 'world-base.bcsmap')));
  assert.ok(existsSync(join(project, 'Content', 'WorldMap', 'WorldZones.json')));

  const status = run('status', project).of('status')[0];
  assert.deepEqual(status.installed.selection, ['grob']);
  assert.ok(status.sources.every((s) => !s.present));
});

test('Laufende Installation sperrt den Zwischenspeicher, eine abgebrochene nicht', () => {
  mkdirSync(cache, { recursive: true });
  const lock = join(cache, 'setup.lock');
  writeFileSync(lock, String(process.pid));
  const blocked = run('setup', project, '--select', 'nordsee');
  assert.equal(blocked.status, 1);
  assert.match(blocked.of('error')[0].text, /läuft schon/);
  assert.ok(existsSync(lock), 'fremde Sperre muss bleiben');

  const dead = spawnSync(process.execPath, ['-e', '']).pid;
  writeFileSync(lock, String(dead));
  const tile = join(cache, 'raw', 'heights', '11', '3', '4.png');
  mkdirSync(dirname(tile), { recursive: true });
  writeFileSync(tile, 'x');
  assert.equal(run('clean').status, 0);
  assert.equal(existsSync(tile), false, 'clean nimmt auch die Höhenkacheln mit');
  assert.equal(existsSync(lock), false);
});

test('Threads: ein Kern bleibt frei, der Speicher begrenzt, die Arbeit ist verteilt', () => {
  assert.equal(threadCount({ cores: 16, memory: 32e9 }), 8);
  assert.equal(threadCount({ cores: 16, memory: 8e9 }), 2);
  assert.equal(threadCount({ cores: 4, memory: 64e9 }), 3);
  assert.equal(threadCount({ cores: 1, memory: 1e9 }), 1);
  const items = [1, 1, 1, 9, 1, 1, 1, 1, 8];
  const groups = splitEvenly(items, 3, (n) => n);
  assert.deepEqual(groups.flat(), items);
  assert.equal(groups.length, 3);
  assert.ok(Math.max(...groups.map((g) => g.reduce((a, b) => a + b))) <= 12);
  assert.deepEqual(splitEvenly([5], 4, (n) => n), [[5]]);
  assert.deepEqual(splitEvenly([], 4, (n) => n), []);
});

/** Kleine Rohdaten: ein Festland im Osten der Nordsee und eine Insel, als GeoJSON und als Shapefile. */
function writeRaw(raw) {
  const ring = (lon, lat, size) => Array.from({ length: 81 }, (_, i) => {
    const a = (-(i % 80) / 80) * 2 * Math.PI;
    const r = size * (1 + (((i % 80) * 7) % 5) / 20);
    return [lon + Math.cos(a) * r, lat + Math.sin(a) * r];
  });
  const rings = [ring(9.5, 54, 1.5), ring(3, 56, 0.4), ring(-60, 10, 5)];
  mkdirSync(raw, { recursive: true });
  const features = rings.map((r) => ({ type: 'Feature', properties: {}, geometry: { type: 'Polygon', coordinates: [r] } }));
  writeFileSync(join(raw, 'ne_10m_land.geojson'), JSON.stringify({ type: 'FeatureCollection', features }));
  writeFileSync(join(raw, 'ne_10m_minor_islands.geojson'), JSON.stringify({ type: 'FeatureCollection', features: [] }));
  const head = Buffer.alloc(100);
  head.writeInt32BE(9994, 0);
  head.writeInt32LE(5, 32);
  [-180, -90, 180, 90].forEach((v, i) => head.writeDoubleLE(v, 36 + i * 8));
  const records = rings.map((r, n) => {
    const b = Buffer.alloc(56 + r.length * 16);
    b.writeInt32BE(n + 1, 0);
    b.writeInt32BE((b.length - 8) / 2, 4);
    b.writeInt32LE(5, 8);
    const [lon, lat] = [r.map((p) => p[0]), r.map((p) => p[1])];
    [Math.min(...lon), Math.min(...lat), Math.max(...lon), Math.max(...lat)].forEach((v, i) => b.writeDoubleLE(v, 12 + i * 8));
    b.writeInt32LE(1, 44);
    b.writeInt32LE(r.length, 48);
    r.flat().forEach((v, i) => b.writeDoubleLE(v, 56 + i * 8));
    return b;
  });
  writeFileSync(join(raw, 'land_polygons.shp'), Buffer.concat([head, ...records]));
}

test('Neue Auswahl rechnet nur, was fehlt, und ergibt dieselbe Karte wie ein ganzer Bau', async () => {
  const core = await import(new URL('../../packages/core/dist/world/index.js', import.meta.url));
  writeRaw(join(cache, 'raw'));
  const built = join(cache, 'Setup.bcsmap');
  const content = (file) => {
    const pack = new core.MapPack(readFileSync(file));
    return [...pack.allEntries(), ...pack.heights].map((e) => [e.stage, e.column, e.row, e.own, e.children.join(''), Buffer.from(pack.blob(e)).toString('base64')].join(' ')).sort();
  };
  const reused = (r) => Number(/^Küsten: (\d+) von 1024/.exec(r.of('log').map((e) => e.text).find((t) => t.startsWith('Küsten: ')))[1]);
  const setup = (select) => {
    const r = run('setup', project, '--select', select);
    assert.equal(r.status, 0, JSON.stringify(r.of('error')));
    return r;
  };

  assert.equal(reused(setup('deutsche-bucht')), 0);
  const more = reused(setup('deutsche-bucht,nordsee'));
  assert.ok(more > 1000 && more < 1024, `${more} Teile übernommen`);
  const direct = join(work, 'direct.bcsmap');
  assert.equal(run('build', '--region', 'deutsche-bucht', '--region', 'nordsee', '--jobs', '1', '--out', direct).status, 0);
  assert.deepEqual(content(built), content(direct));
  assert.ok(setup('deutsche-bucht,nordsee').of('log').some((e) => /schon gebaut/.test(e.text)));

  // Neue Rohdaten: nichts übernehmen
  const shp = join(cache, 'raw', 'land_polygons.shp');
  utimesSync(shp, new Date(), new Date(Date.now() - 86400000));
  assert.equal(reused(setup('deutsche-bucht,nordsee')), 0);
  // Teileliste kaputt oder von einem anderen Paket: alles neu, kein Fehler
  writeFileSync(partsFile(built), '{');
  assert.equal(reused(setup('deutsche-bucht')), 0);
  writeFileSync(partsFile(built), JSON.stringify({ ...JSON.parse(readFileSync(partsFile(built), 'utf8')), setupKey: 'anders' }));
  assert.equal(reused(setup('nordsee')), 0);
  assert.equal(run('clean').status, 0);
  assert.equal(existsSync(partsFile(built)), false);
});

test('Fehler in einem Thread bricht den Bau ab, die alte Karte bleibt', () => {
  writeRaw(join(cache, 'raw'));
  assert.equal(run('setup', project, '--select', 'deutsche-bucht').status, 0);
  const before = readFileSync(join(project, 'Content', 'WorldMap', 'World.bcsmap'));
  // Der Hauptthread liest diese Datei erst ganz am Schluss
  writeFileSync(join(cache, 'raw', 'ne_10m_land.geojson'), 'kaputt');
  const r = run('setup', project, '--select', 'nordsee');
  assert.equal(r.status, 1);
  assert.equal(r.of('error').length, 1);
  assert.deepEqual(readFileSync(join(project, 'Content', 'WorldMap', 'World.bcsmap')), before);
  assert.equal(run('clean').status, 0);
});

test('Fehler kommen als error mit Exit 1', () => {
  const r = run('setup', project, '--select', 'mond');
  assert.equal(r.status, 1);
  assert.equal(r.of('error').length, 1);
});

test('Plugin kennt jede Art von Meldung', () => {
  const cpp = readFileSync(join(root, 'plugin', 'BaseClassStudio', 'Source', 'BaseClassStudio', 'Private', 'BcsWorldMapSetup.cpp'), 'utf8');
  for (const type of ['step', 'progress', 'status', 'error', 'done']) assert.ok(cpp.includes(`Type == TEXT("${type}")`), type);
});

test('Download: geht nach Abbruch weiter, fängt bei geänderter Datei neu an', async () => {
  const data = Buffer.from(Array.from({ length: 300000 }, (_, i) => i % 251));
  const target = join(work, 'raw', 'x.bin');
  const ranges = [];
  let etag = '"a"';
  let cut = true;
  const server = createServer((req, res) => {
    ranges.push(req.headers.range ?? '');
    const from = req.headers.range && req.headers['if-range'] === etag ? Number(/\d+/.exec(req.headers.range)[0]) : 0;
    const body = data.subarray(from);
    res.writeHead(from ? 206 : 200, { 'content-length': body.length, 'accept-ranges': 'bytes', etag });
    if (cut) {
      cut = false;
      // Erst trennen, wenn wirklich ein Teilstück auf der Platte liegt, auf langsamen Rechnern dauert das länger
      const drop = () => (existsSync(`${target}.part`) && statSync(`${target}.part`).size > 0 ? res.destroy() : setTimeout(drop, 10));
      res.write(body.subarray(0, 100000), drop);
    } else res.end(body);
  });
  await new Promise((r) => server.listen(0, '127.0.0.1', r));
  try {
    const url = `http://127.0.0.1:${server.address().port}/x`;
    await downloadFile(url, target, { wait: 10 });
    assert.ok(readFileSync(target).equals(data));
    assert.equal(ranges.length, 2);
    assert.match(ranges[1], /^bytes=[1-9]\d*-$/, 'zweiter Versuch muss an das Teilstück anhängen');
    assert.equal(existsSync(`${target}.part.json`), false);

    const other = join(work, 'raw', 'y.bin');
    writeFileSync(`${other}.part`, 'alter Stand');
    writeFileSync(`${other}.part.json`, JSON.stringify({ url, etag: '"alt"' }));
    etag = '"neu"';
    await downloadFile(url, other, { wait: 10 });
    assert.ok(readFileSync(other).equals(data));
  } finally {
    server.closeAllConnections();
    server.close();
  }
});
