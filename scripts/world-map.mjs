#!/usr/bin/env node
/**
 * Kartendaten der Seekarte: Rohdaten laden, Kachelpyramide bauen, ins Projekt legen. Läuft offline und
 * reproduzierbar (D-5), das Spiel liest nur das fertige Paket. Windows, macOS und Linux.
 *
 *   node scripts/world-map.mjs --help
 *
 * Voraussetzung: pnpm --filter @bcs/core build (pnpm world:map macht das selbst)
 */
import { constants, closeSync, copyFileSync, createReadStream, createWriteStream, existsSync, mkdirSync, openSync, readdirSync, readFileSync, readSync, renameSync, rmSync, statSync, writeFileSync, writeSync, fstatSync } from 'node:fs';
import { basename, dirname, join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { Transform } from 'node:stream';
import { pipeline } from 'node:stream/promises';
import { createInflateRaw } from 'node:zlib';
import { totalmem } from 'node:os';
import { catalogSources, defaultCacheDir, freeBytes, loadMapCatalog, resolveSelection, setupKey } from './lib/map-setup.mjs';
import { fileStamp, openParts, partKey, partsFile, runThreads, saveParts, splitEvenly, threadCount } from './lib/map-parts.mjs';
import { downloadFile } from './lib/map-download.mjs';
import { jsonMode, mb, progress, startJson, step, emit } from './lib/map-events.mjs';

// Dieses Skript läuft auch als Kopie im Editor-Plugin (scripts/lib/map-tool.mjs). Dort gibt es vom Repo nur
// packages/core/dist/world, earcut, clipper2-ts und world/. Darum nichts anderes aus packages/ laden.
const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const dist = join(root, 'packages', 'core', 'dist', 'world');
const argv = process.argv.slice(2).filter((a) => a !== '--');
if (argv.includes('--json')) startJson();
if (!existsSync(join(dist, 'index.js'))) {
  console.error('packages/core ist nicht gebaut. Erst: pnpm --filter @bcs/core build');
  process.exit(2);
}
const load = (name) => import(pathToFileURL(join(dist, name)).href);
const core = await load('index.js');
const nodeCore = { ...(await load('tiler.js')), ...(await load('sources.js')), ...(await load('heights.js')), ...(await load('waterways.js')) };

const cacheAt = argv.indexOf('--cache');
const CACHE = cacheAt >= 0 && argv[cacheAt + 1] ? resolve(argv[cacheAt + 1]) : defaultCacheDir(root);
const RAW = join(CACHE, 'raw');
const DEFAULT_OUT = join(CACHE, 'World.bcsmap');
/** Das zuletzt mit `setup` gebaute Paket. Eigene Datei, damit ein von Hand gebautes Paket bleibt. */
const SETUP_OUT = join(CACHE, 'Setup.bcsmap');
const BASE_MAP = join(root, 'world', 'world-base.bcsmap');
/** Flüsse und Häfen hinter der Küste, aus scripts/world-water.mjs. Gelten in jeder Karte mit OpenStreetMap. */
const WATERWAYS = join(root, 'world', 'waterways');
const SEA_AREAS = join(root, 'world', 'sea-areas.json');
const NE = 'https://raw.githubusercontent.com/nvkelso/natural-earth-vector/v5.1.2/geojson/';
const NATURAL_EARTH = { name: 'Natural Earth 5.1.2 (1:10m)', license: 'Public Domain', attribution: 'Made with Natural Earth' };
const OSM = { name: 'OpenStreetMap, Küstenlinien von osmdata.openstreetmap.de', license: 'ODbL 1.0', attribution: '© OpenStreetMap contributors, openstreetmap.org/copyright' };
const HEIGHTS = {
  name: 'Terrain Tiles (Tilezen, AWS Open Data)',
  license: 'je Quelle frei nutzbar mit Nennung, siehe github.com/tilezen/joerd/blob/master/docs/attribution.md',
  attribution: 'Terrain: ETOPO1 (NOAA), GMTED2010 and SRTM courtesy of the U.S. Geological Survey, contains information licensed under the Open Government Licence – Canada',
};
/** Ab Zoom 9 stecken weitere nationale Quellen in den Kacheln. */
const HEIGHTS_FINE = {
  ...HEIGHTS,
  attribution: `${HEIGHTS.attribution}, 3DEP courtesy of the U.S. Geological Survey, ArcticDEM (DigitalGlobe, Inc., NSF awards 1043681, 1559691, 1542736), produced using Copernicus data and information funded by the European Union – EU-DEM layers, © Kartverket, © Environment Agency 2015, © offene Daten Österreichs – DGM, © Land Information New Zealand 2011, © Commonwealth of Australia (Geoscience Australia) 2017, INEGI Continental relief 2016`,
};
const HEIGHTS_URL = 'https://elevation-tiles-prod.s3.amazonaws.com/terrarium';
/** Höhen der Grundkarte, überall in dieser einen Stufe: ein Punkt je 9,8 km. Eine Stufe feiner wären 13 statt 5 MB. */
const BASE_HEIGHT_STAGE = 6;
/** Gröber baut das Spiel nie Land (CoastStage ab 8), darunter reicht die Grundkarte. */
const FIRST_REGION_HEIGHT_STAGE = 8;
/** Nördlich und südlich davon ist Packeis. */
const HEIGHT_LATITUDE = 82;
const OSM_URL = 'https://osmdata.openstreetmap.de/download/land-polygons-complete-4326.zip';

/** Fertige Reviere: Westen, Süden, Osten, Norden in Grad. */
const REGIONS = {
  'deutsche-bucht': [6.5, 53.2, 9.2, 55.2],
  hamburg: [8.5, 53.42, 10.13, 54.02],
  nordsee: [-4.5, 50.8, 12.5, 61.5],
  ostsee: [9.5, 53.5, 30.5, 66],
  aermelkanal: [-6.5, 48, 2.8, 51.5],
  mittelmeer: [-6.5, 30, 36.5, 46],
};

const HELP = `Kartendaten der Seekarte (Weltsystem)

  pnpm world:map download [natural-earth] [osm]   Rohdaten nach out/world/raw (osm: 930 MB, entpackt 1,3 GB)
  pnpm world:map download heights --region <...> --heights 12   Höhen der Reviere vorab laden (macht build sonst selbst)
  pnpm world:map build [Optionen]                 Kartenpaket bauen, Standard: out/world/World.bcsmap
  pnpm world:map install <Projekt> [--map Datei]  Paket nach <Projekt>/Content/WorldMap/World.bcsmap legen
  pnpm world:map setup <Projekt> --select <ids>   alles in einem: laden, bauen, ins Projekt legen. Das nutzt das Plugin
  pnpm world:map status [Projekt]                 Karten zur Auswahl, installierte Karte, geladene Rohdaten
  pnpm world:map clean                            geladene Rohdaten und das mit setup gebaute Paket löschen
  pnpm world:map info [Datei]                     Inhalt eines Pakets
  pnpm world:map base                             mitgelieferte Grundkarte und Seegebiete neu bauen (world/)

Optionen für build
  --region <Name|Name:W,S,O,N>[:Stufe]   Revier mit feiner Küste aus OpenStreetMap, mehrfach möglich.
                                         Namen: ${Object.keys(REGIONS).join(', ')}. Stufe 15, wenn nichts dasteht
  --world-stage <0-15>    bis zu dieser Stufe weltweit. Standard 8 (Natural Earth), mit --osm-world 12
  --osm-world             OpenStreetMap weltweit statt nur in den Revieren (braucht 6 bis 10 GB Speicher, je nach Threads)
  --coarse-stage <n>      letzte Stufe aus Natural Earth, Standard 7
  --tolerance <n>         Vereinfachung als Teil der Kachelkante, Standard 1000 (ein Tausendstel)
  --heights <none|base|10-14>  Geländehöhen. base: die groben der Grundkarte, weltweit (Standard).
                          Eine Zahl: in den Revieren bis zu dieser Stufe, 12 empfohlen. Lädt fehlende Kacheln selbst
  --osm <Datei.shp>       eigene Küstendaten, WGS84
  --jobs <1-32>           so viele Threads rechnen. Standard: Kerne minus einer, höchstens 8, je 4 GB Speicher einer
  --out <Datei>

Für alle Befehle
  --cache <Ordner>        Ort für Rohdaten und gebaute Pakete, Standard: out/world
  --json                  Ausgabe als JSON-Zeilen, für das Editor-Plugin

Auswahl für setup: ids aus world/map-packages.json mit Komma, z. B. osm-world,deutsche-bucht
Beispiel: pnpm world:map build --region nordsee:12 --region deutsche-bucht --heights 12
Messbereich und Stufe: 48 sm = 9, 24 = 10, 12 = 11, 6 = 12, 3 = 13, 1,5 = 14, 0,75 = 15`;

const fail = (text) => {
  if (jsonMode()) emit({ type: 'error', text });
  else console.error(text);
  process.exit(1);
};

function options(args) {
  const opts = { region: [], _: [] };
  for (let i = 0; i < args.length; i++) {
    const a = args[i];
    if (!a.startsWith('--')) opts._.push(a);
    else if (a === '--osm-world') opts.osmWorld = true;
    else if (a === '--json') continue;
    else {
      const key = a.slice(2);
      if (!['region', 'world-stage', 'coarse-stage', 'tolerance', 'osm', 'out', 'map', 'heights', 'cache', 'select', 'jobs'].includes(key)) fail(`Unbekannte Option ${a}. Hilfe: pnpm world:map --help`);
      const value = args[++i];
      if (value === undefined) fail(`Nach ${a} fehlt ein Wert.`);
      if (key === 'region') opts.region.push(value);
      else opts[key] = value;
    }
  }
  return opts;
}

function parseRegion(text) {
  const parts = text.split(':');
  const name = parts[0].trim();
  let bounds = REGIONS[name.toLowerCase()];
  let rest = parts.slice(1);
  if (rest[0]?.includes(',')) {
    bounds = rest[0].split(',').map(Number);
    rest = rest.slice(1);
  }
  if (!bounds) fail(`Revier „${name}“ gibt es nicht. Eigenes Revier: --region "Name:W,S,O,N:Stufe", fertige: ${Object.keys(REGIONS).join(', ')}.`);
  const stage = rest[0] === undefined ? 15 : Number(rest[0]);
  if (bounds.length !== 4 || !bounds.every(Number.isFinite) || bounds[0] >= bounds[2] || bounds[1] >= bounds[3]) fail(`Revier „${name}“: Grenzen als Westen,Süden,Osten,Norden angeben. Über 180° hinweg zwei Reviere nehmen.`);
  if (!Number.isInteger(stage) || stage < 1 || stage > 15) fail(`Revier „${name}“: Stufe 1 bis 15.`);
  return { name, bounds, stage };
}

const number = (text, standard, min, max, label) => {
  if (text === undefined) return standard;
  const n = Number(text);
  if (!Number.isInteger(n) || n < min || n > max) fail(`${label}: ganze Zahl von ${min} bis ${max}.`);
  return n;
};

const download = (url, target) => downloadFile(url, target).catch((e) => fail(e.message));

/** Holt eine Datei aus einem ZIP, ohne es ganz in den Speicher zu laden. */
async function unzipOne(zip, suffix, target) {
  const fd = openSync(zip, 'r');
  let found = null;
  try {
    const size = fstatSync(fd).size;
    const tailSize = Math.min(size, 66000);
    const tail = Buffer.alloc(tailSize);
    readSync(fd, tail, 0, tailSize, size - tailSize);
    const end = tail.lastIndexOf(Buffer.from([0x50, 0x4b, 0x05, 0x06]));
    if (end < 0) fail(`${zip} ist kein vollständiges ZIP. Datei löschen und neu laden.`);
    const count = tail.readUInt16LE(end + 10);
    const dir = Buffer.alloc(tail.readUInt32LE(end + 12));
    readSync(fd, dir, 0, dir.length, tail.readUInt32LE(end + 16));
    for (let i = 0, at = 0; i < count; i++) {
      const nameLength = dir.readUInt16LE(at + 28);
      const name = dir.toString('utf8', at + 46, at + 46 + nameLength);
      if (name.endsWith(suffix)) {
        const local = Buffer.alloc(30);
        const offset = dir.readUInt32LE(at + 42);
        readSync(fd, local, 0, 30, offset);
        found = { method: dir.readUInt16LE(at + 10), packed: dir.readUInt32LE(at + 20), size: dir.readUInt32LE(at + 24), start: offset + 30 + local.readUInt16LE(26) + local.readUInt16LE(28) };
        break;
      }
      at += 46 + nameLength + dir.readUInt16LE(at + 30) + dir.readUInt16LE(at + 32);
    }
  } finally {
    closeSync(fd);
  }
  if (!found) fail(`${zip} enthält keine Datei ${suffix}.`);
  console.log(`Entpacke ${basename(target)} (${mb(found.size)})`);
  const input = createReadStream(zip, { start: found.start, end: found.start + found.packed - 1 });
  const part = `${target}.part`;
  let read = 0;
  const count = new Transform({
    transform(chunk, _enc, cb) {
      read += chunk.length;
      progress(read, found.packed, 'bytes');
      cb(null, chunk);
    },
  });
  await (found.method === 0 ? pipeline(input, count, createWriteStream(part)) : pipeline(input, count, createInflateRaw(), createWriteStream(part)));
  if (statSync(part).size !== found.size) fail('Entpacken unvollständig.');
  renameSync(part, target);
}

const naturalEarthFiles = ['ne_10m_land', 'ne_10m_minor_islands'].map((n) => join(RAW, `${n}.geojson`));
const osmFile = join(RAW, 'land_polygons.shp');

async function runDownload(what, opts = { region: [] }) {
  const all = what.length ? what : ['natural-earth'];
  for (const w of all) {
    if (w === 'natural-earth') {
      for (const n of ['ne_10m_land', 'ne_10m_minor_islands', 'ne_10m_geography_marine_polys']) await download(`${NE}${n}.geojson`, join(RAW, `${n}.geojson`));
    } else if (w === 'osm') {
      if (existsSync(osmFile)) {
        console.log(`Schon da: ${osmFile}`);
        continue;
      }
      const zip = join(RAW, 'land-polygons-complete-4326.zip');
      await download(OSM_URL, zip);
      await unzipOne(zip, 'land_polygons.shp', osmFile);
      rmSync(zip);
    } else if (w === 'heights') {
      const regions = opts.region.map(parseRegion);
      const { stage } = parseHeights(opts.heights ?? '12');
      if (!regions.length || !stage) fail('Höhen lädt das Skript je Revier: pnpm world:map download heights --region <Name> --heights 12');
      // Welche Kacheln Land haben, sagt die Grundkarte. build rechnet genauer und lädt den Rest nach
      const pack = new core.MapPack(readFileSync(BASE_MAP));
      const jobs = heightJobs((s, c, r) => pack.lookup(s, c, r), regions, stage);
      await downloadHeights(jobs);
    } else fail(`Unbekannte Quelle „${w}“. Es gibt natural-earth, osm und heights.`);
  }
}

function parseHeights(text) {
  if (text === 'none' || text === 'base') return { mode: text, stage: 0 };
  const stage = Number(text);
  if (!Number.isInteger(stage) || stage < 10 || stage > 14) fail('--heights: none, base oder eine Stufe von 10 bis 14.');
  return { mode: 'regions', stage };
}

const unitBox = ([west, south, east, north]) => {
  const [w, n] = core.geoToUnit(west, north);
  const [e, s] = core.geoToUnit(east, south);
  return { west: w, east: e, north: n, south: s };
};

/** Höhenkacheln der Reviere bis zur feinsten Stufe. Zwei Bildpunkte je Punkt, damit Rauheit und Steilheit stimmen. */
function heightJobs(lookup, regions, finest) {
  const jobs = new Map();
  for (const r of regions) {
    for (let stage = FIRST_REGION_HEIGHT_STAGE; stage <= finest; stage++) {
      for (const t of nodeCore.heightTilesFor(lookup, stage, unitBox(r.bounds), 10)) jobs.set(core.tileKey(stage, t.column, t.row), { stage, ...t, extra: 1 });
    }
  }
  return [...jobs.values()];
}

/** Die ganze Welt für die Grundkarte. An der Küste genauer gemessen, damit Strand und Klippe zu unterscheiden sind. */
function baseHeightJobs(lookup) {
  const box = unitBox([-180, -HEIGHT_LATITUDE, 180, HEIGHT_LATITUDE]);
  const coast = new Set(nodeCore.heightTilesFor(lookup, BASE_HEIGHT_STAGE, box, BASE_HEIGHT_STAGE).map((t) => core.tileKey(BASE_HEIGHT_STAGE, t.column, t.row)));
  return nodeCore.heightTilesFor(lookup, BASE_HEIGHT_STAGE, box).map((t) => ({ stage: BASE_HEIGHT_STAGE, ...t, extra: coast.has(core.tileKey(BASE_HEIGHT_STAGE, t.column, t.row)) ? 4 : 2, smoothInland: true }));
}

const heightFile = (t) => join(RAW, 'heights', String(t.zoom), String(t.column), `${t.row}.png`);

async function downloadHeights(jobs) {
  const wanted = new Map();
  for (const j of jobs) for (const t of nodeCore.heightSourceTiles(j.stage, j.column, j.row, j.extra)) wanted.set(core.tileKey(t.zoom, t.column, t.row), t);
  const missing = [...wanted.values()].filter((t) => !existsSync(heightFile(t)));
  console.log(`Höhen: ${wanted.size} Kacheln der Quelle, ${missing.length} fehlen${missing.length ? `, etwa ${mb(missing.length * 80000)}` : ''}`);
  let next = 0;
  let done = 0;
  let bytes = 0;
  const load = async (t) => {
    const target = heightFile(t);
    for (let attempt = 1; ; attempt++) {
      try {
        const res = await fetch(`${HEIGHTS_URL}/${t.zoom}/${t.column}/${t.row}.png`);
        // Gibt es nicht: leere Datei merken, dort ist Meer
        if (!res.ok && res.status !== 404) throw new Error(`HTTP ${res.status}`);
        const data = res.ok ? new Uint8Array(await res.arrayBuffer()) : new Uint8Array(0);
        if (data.length) nodeCore.decodeTerrarium(data);
        mkdirSync(dirname(target), { recursive: true });
        writeFileSync(`${target}.part`, data);
        renameSync(`${target}.part`, target);
        bytes += data.length;
        return;
      } catch (e) {
        if (attempt >= 4) fail(`Höhenkachel ${t.zoom}/${t.column}/${t.row} lässt sich nicht laden: ${e.message}. Noch einmal starten, Geladenes bleibt.`);
        await new Promise((r) => setTimeout(r, 500 * 2 ** attempt));
      }
    }
  };
  await Promise.all(Array.from({ length: 16 }, async () => {
    while (next < missing.length) {
      await load(missing[next++]);
      done++;
      progress(done / missing.length / 2, 1);
      if (done % 500 === 0) console.log(`  ${done} von ${missing.length} (${mb(bytes)})`);
    }
  }));
}

/** Rechnet Höhenkacheln und schreibt sie ins Paket. `write` bekommt ein Stück und nennt seinen Platz. */
async function writeHeights(jobs, precision, write, threads) {
  // In Blöcken von 8 × 8, damit ein Thread die Kacheln der Quelle nicht für jede Zeile neu entpackt
  const blocks = new Map();
  for (const j of jobs) {
    const key = core.tileKey(j.stage, j.column >> 3, j.row >> 3);
    if (!blocks.has(key)) blocks.set(key, []);
    blocks.get(key).push(j);
  }
  const out = [];
  await runThreads(threads, { kind: 'terrain', dir: join(RAW, 'heights'), precision }, [...blocks.values()], ({ entries }, data) => {
    const at = write(data);
    for (const e of entries) out.push(e.size ? { ...e, offset: e.offset + at } : e);
    progress(0.5 + out.length / jobs.length / 2, 1);
  });
  return out;
}

function logTiles(title, entries) {
  const stats = new Map();
  for (const e of entries) {
    const s = stats.get(e.stage) ?? { tiles: 0, bytes: 0 };
    if (e.size) s.tiles++;
    s.bytes += e.size;
    stats.set(e.stage, s);
  }
  for (const [stage, s] of [...stats].sort((a, b) => a[0] - b[0])) console.log(`  ${title} ${String(stage).padStart(2)}: ${s.tiles} Kacheln, ${mb(s.bytes)}`);
}

/**
 * Küsten: teilt die Pyramide in Zweige, nimmt unveränderte aus dem alten Paket und rechnet den Rest auf mehreren Kernen.
 * Liefert die Einträge und je Zweig Schlüssel und Zustand für das nächste Mal.
 */
async function buildLand({ options, osm, osmBoxes, old, write, threads }) {
  const split = nodeCore.splitStage(options);
  const id = (p) => `${p.column}/${p.row}`;
  const stamps = [...naturalEarthFiles, ...(options.hasFine ? [osm] : [])].map(fileStamp);
  const { detail, water, ...common } = options;
  const parts = nodeCore.listParts(options).map((p) => ({ ...p, key: partKey(nodeCore.LAND_VERSION, stamps, common, split, id(p), nodeCore.detailFor(detail, p, split), ...(nodeCore.touchesWater(water, nodeCore.tileBox(split, p.column, p.row)) ? [nodeCore.WATER_VERSION, water] : [])) }));

  const built = [];
  const add = (part, data) => {
    const at = write(data);
    for (const e of part.entries) if (e.size) e.offset += at;
    built.push(part);
  };
  const missing = [];
  const oldEntries = new Map();
  for (const e of old?.index.entries ?? []) {
    if (e.stage < split) continue;
    const key = `${e.column >> (e.stage - split)}/${e.row >> (e.stage - split)}`;
    if (!oldEntries.has(key)) oldEntries.set(key, []);
    oldEntries.get(key).push(e);
  }
  for (const p of parts) {
    const known = old?.parts.land?.[id(p)];
    const found = known?.[0] === p.key ? old.readPart(oldEntries.get(id(p)) ?? []) : null;
    if (found) add({ column: p.column, row: p.row, state: known[1], entries: found.entries }, found.data);
    else missing.push(p);
  }
  console.log(`Küsten: ${parts.length - missing.length} von ${parts.length} Teilen sind schon fertig`);

  if (missing.length) {
    const started = Date.now();
    let index = null;
    let weights = null;
    if (options.hasFine) {
      index = nodeCore.indexShapefile(osm, osmBoxes, (at, size) => progress(at / size / 10, 1));
      weights = nodeCore.weighTiles(osm, index, split);
      console.log(`OpenStreetMap: ${index.length / nodeCore.RECORD_FIELDS} Flächen (${((Date.now() - started) / 1000).toFixed(0)} s)`);
    }
    // Auch ein Zweig ganz ohne feine Küste kostet etwas
    const weigh = (p) => 2000 + (weights?.[p.row * 2 ** split + p.column] ?? 0);
    const total = missing.reduce((sum, p) => sum + weigh(p), 0);
    let done = 0;
    await runThreads(threads, { kind: 'land', coarseFiles: naturalEarthFiles, osm, index, options }, splitEvenly(missing.map(({ column, row }) => ({ column, row })), threads, weigh), (part, data) => {
      add(part, data);
      done += weigh(part);
      progress(0.1 + (done / total) * 0.9, 1);
    });
  }
  const coarse = naturalEarthFiles.flatMap((f) => nodeCore.readLand(f));
  const states = new Map(built.map((p) => [id(p), p.state]));
  return { entries: nodeCore.joinParts({ ...options, coarse, write }, built), parts: Object.fromEntries(parts.map((p) => [id(p), [p.key, states.get(id(p))]])) };
}

/** `reuse`: fertige Teile aus dem Paket an `out` übernehmen und sich merken, welche drin sind. */
async function buildMap({ out, name, coarseStage, worldStage, regions, osm, osmWorld, tolerance, heights, onHeights, selection, setupKey: buildKey, reuse, threads }) {
  const started = Date.now();
  for (const f of naturalEarthFiles) if (!existsSync(f)) fail(`Natural Earth fehlt (${f}). Erst: pnpm world:map download`);
  const useOsm = osmWorld || regions.some((r) => r.stage > coarseStage);
  if (useOsm && !existsSync(osm)) fail(`Küstendaten fehlen (${osm}). Erst: pnpm world:map download osm`);
  const detail = regions.map((r) => ({ ...unitBox(r.bounds), stage: r.stage }));
  // Kacheln am Rand des Reviers reichen darüber hinaus, bis zu einer Kachel der ersten feinen Stufe
  const pad = 1 / 2 ** (coarseStage + 1);
  const osmBoxes = osmWorld ? null : detail.map((d) => {
    const nw = core.unitToGeo(d.west - pad, Math.max(0, d.north - pad));
    const se = core.unitToGeo(d.east + pad, Math.min(1, d.south + pad));
    return [nw.longitude, se.latitude, se.longitude, nw.latitude];
  });
  const waterways = useOsm ? readdirSync(WATERWAYS).filter((f) => f.endsWith('.json')).sort().map((f) => JSON.parse(readFileSync(join(WATERWAYS, f), 'utf8'))) : [];
  mkdirSync(dirname(out), { recursive: true });
  const old = reuse ? openParts(out, readIndex) : null;
  const part = `${out}.part`;
  const fd = openSync(part, 'w');
  let at = core.MAP_HEADER_SIZE;
  let land;
  let heightEntries = [];
  const heightsKey = partKey(nodeCore.HEIGHTS_VERSION, nodeCore.FINE_HEIGHTS);
  try {
    writeSync(fd, new Uint8Array(core.MAP_HEADER_SIZE), 0, core.MAP_HEADER_SIZE, 0);
    const write = (blob) => {
      for (let sent = 0; sent < blob.length;) sent += writeSync(fd, blob, sent, blob.length - sent, at + sent);
      const offset = at;
      at += blob.length;
      return offset;
    };
    land = await buildLand({
      options: { coarseStage: useOsm ? coarseStage : worldStage, worldStage, detail, tolerance: 1 / tolerance, hasFine: useOsm, ...(useOsm ? { water: nodeCore.prepareWaterways(waterways) } : {}) },
      osm, osmBoxes, old, write, threads,
    });
    const { entries } = land;
    console.log(`Küsten fertig nach ${((Date.now() - started) / 1000).toFixed(0)} s`);
    const known = new Map(entries.map((e) => [core.tileKey(e.stage, e.column, e.row), e]));
    const lookup = (stage, column, row) => core.lookupTile(known, stage, column, row);
    if (heights.mode === 'world') {
      const jobs = baseHeightJobs(lookup);
      await downloadHeights(jobs);
      heightEntries = await writeHeights(jobs, nodeCore.COARSE_HEIGHTS, write, threads);
    } else if (heights.mode !== 'none') {
      // Weltweit grob aus der Grundkarte, ohne Download
      const base = new core.MapPack(readFileSync(BASE_MAP));
      heightEntries = base.heights.map((e) => ({ ...e, offset: e.size ? write(base.blob(e)) : 0 }));
      if (!heightEntries.length) console.log('Hinweis: Die Grundkarte hat keine Höhen, das Land wird überall gleich hoch.');
      if (heights.stage) {
        onHeights?.();
        const jobs = heightJobs(lookup, regions, heights.stage);
        const ready = new Map();
        if (old?.parts.heights === heightsKey) for (const e of old.index.heights) ready.set(core.tileKey(e.stage, e.column, e.row), e);
        const missing = [];
        for (const j of jobs) {
          const e = ready.get(core.tileKey(j.stage, j.column, j.row));
          if (e) heightEntries.push(e.size ? { ...e, offset: write(old.read(e.offset, e.size)) } : e);
          else missing.push(j);
        }
        console.log(`Feine Höhen: ${jobs.length - missing.length} von ${jobs.length} Kacheln sind schon fertig`);
        await downloadHeights(missing);
        for (const e of await writeHeights(missing, nodeCore.FINE_HEIGHTS, write, threads)) heightEntries.push(e);
      }
    }
    const info = {
      name,
      sources: [NATURAL_EARTH, ...(useOsm ? [{ ...OSM, date: statSync(osm).mtime.toISOString().slice(0, 10) }, ...waterways.map((w) => ({ ...w.source, name: `${w.name}: ${w.source.name}` }))] : []), ...(heightEntries.length ? [heights.stage ? HEIGHTS_FINE : HEIGHTS] : [])],
      worldStage,
      regions,
      ...(heightEntries.length ? { heights: { worldStage: BASE_HEIGHT_STAGE, stage: heights.stage || BASE_HEIGHT_STAGE } } : {}),
      ...(selection ? { selection, setupKey: buildKey } : {}),
    };
    const { header, tail } = core.encodeIndex(entries, info, at, heightEntries);
    write(tail);
    writeSync(fd, header, 0, header.length, 0);
  } finally {
    closeSync(fd);
    old?.close();
  }
  renameSync(part, out);
  if (reuse) saveParts(out, { setupKey: buildKey, land: land.parts, heights: heightsKey });
  logTiles('Stufe', land.entries);
  if (heightEntries.length) logTiles('Höhen Stufe', heightEntries);
  console.log(`${out}: ${mb(statSync(out).size)} in ${((Date.now() - started) / 1000).toFixed(0)} s mit ${threads} Threads`);
}

async function runBuild(opts, extra = {}) {
  const regions = opts.region.map(parseRegion);
  const heights = parseHeights(opts.heights ?? 'base');
  if (heights.stage && !regions.length) fail('--heights mit einer Stufe braucht ein Revier (--region).');
  const worldStage = number(opts['world-stage'], opts.osmWorld ? 12 : 8, 0, 15, '--world-stage');
  const coarseStage = Math.min(number(opts['coarse-stage'], 7, 0, 10, '--coarse-stage'), worldStage);
  if (!opts.osmWorld && regions.length && worldStage > coarseStage) {
    // Ohne OpenStreetMap für die ganze Welt endet sie an der letzten groben Stufe, darüber gibt es nur die Reviere
    console.log(`Weltweit bis Stufe ${coarseStage} aus Natural Earth, feiner nur in den Revieren.`);
  }
  await buildMap({
    heights,
    out: resolve(opts.out ?? DEFAULT_OUT),
    name: regions.length ? regions.map((r) => r.name).join(', ') : 'Welt',
    coarseStage,
    worldStage: !opts.osmWorld && regions.length ? coarseStage : worldStage,
    regions,
    osm: resolve(opts.osm ?? osmFile),
    osmWorld: !!opts.osmWorld,
    tolerance: number(opts.tolerance, 1000, 50, 10000, '--tolerance'),
    threads: number(opts.jobs, threadCount(), 1, 32, '--jobs'),
    ...extra,
  });
}

/** Natural Earth nennt Nord- und Südteil auf Deutsch gleich. */
const OCEAN_NAMES = {
  'North Atlantic Ocean': 'Nordatlantik',
  'South Atlantic Ocean': 'Südatlantik',
  'North Pacific Ocean': 'Nordpazifik',
  'South Pacific Ocean': 'Südpazifik',
};

/** Seegebiete aus Natural Earth, auf 0,01° gerundet und vereinfacht. */
function buildSeaAreas() {
  const data = JSON.parse(readFileSync(join(RAW, 'ne_10m_geography_marine_polys.geojson'), 'utf8'));
  const taken = new Set();
  const areas = data.features.filter((f) => f.geometry && f.properties.name).map((f) => {
    const polygons = (f.geometry.type === 'Polygon' ? [f.geometry.coordinates] : f.geometry.coordinates)
      .map((p) => p.map((r) => simplify(r, 0.02)).filter((r, i) => r.length >= 3 || i === 0))
      .filter((p) => p[0].length >= 3);
    const title = (s) => (s === s.toUpperCase() ? s.toLowerCase().replace(/(^|[\s-])\p{L}/gu, (c) => c.toUpperCase()) : s);
    const name = title(f.properties.name.trim());
    const id = core.zoneId(name, taken);
    taken.add(id);
    return { id, name, nameDe: OCEAN_NAMES[name] ?? (f.properties.name_de || name).trim(), rank: f.properties.scalerank, polygons };
  }).filter((a) => a.polygons.length);
  areas.sort((a, b) => a.rank - b.rank || (a.nameDe < b.nameDe ? -1 : 1));
  writeFileSync(SEA_AREAS, `[\n${areas.map((a) => JSON.stringify(a)).join(',\n')}\n]\n`);
  console.log(`${SEA_AREAS}: ${areas.length} Seegebiete, ${mb(statSync(SEA_AREAS).size)}`);
}

function simplify(ring, tolerance) {
  const pts = ring.slice(0, -1).map(([x, y]) => [Math.round(x * 100) / 100, Math.round(y * 100) / 100]);
  if (pts.length < 4) return pts;
  let far = 0;
  pts.forEach((p, i) => {
    if (Math.hypot(p[0] - pts[0][0], p[1] - pts[0][1]) > Math.hypot(pts[far][0] - pts[0][0], pts[far][1] - pts[0][1])) far = i;
  });
  const keep = new Set([0, far]);
  const stack = [[0, far], [far, pts.length]];
  while (stack.length) {
    const [a, b] = stack.pop();
    const [ax, ay] = pts[a];
    const [bx, by] = pts[b % pts.length];
    const len = Math.hypot(bx - ax, by - ay);
    let best = 0;
    let index = -1;
    for (let i = a + 1; i < b; i++) {
      const d = len > 0 ? Math.abs((pts[i][0] - ax) * (by - ay) - (pts[i][1] - ay) * (bx - ax)) / len : Math.hypot(pts[i][0] - ax, pts[i][1] - ay);
      if (d > best) {
        best = d;
        index = i;
      }
    }
    if (index >= 0 && best > tolerance) {
      keep.add(index);
      stack.push([a, index], [index, b]);
    }
  }
  return pts.filter((_, i) => keep.has(i));
}

/** Liest nur Kopf, Beschreibung und Verzeichnis, damit auch Pakete über 2 GB gehen. */
function readIndex(path) {
  const fd = openSync(path, 'r');
  try {
    const read = (at, length) => {
      const b = new Uint8Array(length);
      if (readSync(fd, b, 0, length, at) !== length) throw new Error('Kartendatei ist unvollständig.');
      return b;
    };
    return core.readMapIndex(read, fstatSync(fd).size);
  } finally {
    closeSync(fd);
  }
}

function openIndex(path) {
  try {
    return readIndex(path);
  } catch (e) {
    return fail(`${path}: ${e.message}`);
  }
}

function projectDir(target, command) {
  if (!target) fail(`Projekt fehlt: pnpm world:map ${command} <Projektordner oder .uproject>`);
  const project = /\.uproject$/i.test(target) ? dirname(resolve(target)) : resolve(target);
  if (!existsSync(project)) fail(`Projektordner gibt es nicht: ${project}`);
  return project;
}

function runInstall(opts) {
  const project = projectDir(opts._[0], 'install');
  installMap(project, resolve(opts.map ?? (existsSync(DEFAULT_OUT) ? DEFAULT_OUT : BASE_MAP)));
}

function installMap(project, source) {
  const { info } = openIndex(source);
  const dir = join(project, ...core.WORLD_MAP_DIR.split('/'));
  mkdirSync(dir, { recursive: true });
  const target = join(dir, 'World.bcsmap');
  const part = `${target}.part`;
  // Erst daneben kopieren, dann tauschen: Bricht es ab, bleibt die alte Karte heil
  try {
    copyFileSync(source, part, constants.COPYFILE_FICLONE);
    renameSync(part, target);
  } catch (e) {
    rmSync(part, { force: true });
    if (['EBUSY', 'EPERM', 'EACCES'].includes(e.code)) fail(`Die Karte lässt sich nicht ersetzen (${e.code}): ${target}\nLäuft das Spiel noch? Beenden und noch einmal versuchen.`);
    throw e;
  }
  console.log(`${source}\n  → ${target} (${mb(statSync(source).size)})`);
  if (info.sources.some((s) => s.license !== 'Public Domain')) console.log(`Im Spiel nennen: ${info.sources.map((s) => s.attribution).join('; ')}`);
  const zones = join(dir, core.ZONES_FILE);
  if (!existsSync(zones)) {
    writeFileSync(zones, core.serializeZones(core.emptyZones()));
    console.log(`  → ${zones} (leer, Zonen legt die App unter „Weltkarte“ an)`);
  }
  console.log('Fürs fertige Spiel: Project Settings › Packaging › Additional Non-Asset Directories to Package: WorldMap');
}

// ---- Alles in einem, fürs Editor-Plugin ---------------------------------------------------------

/** Was eine Rohdatenquelle auf der Platte hat. Neue Quelle: hier, in runDownload und in map-packages.json. */
const rawFiles = {
  'natural-earth': () => naturalEarthFiles,
  osm: () => [osmFile],
};
const hasRaw = (source) => rawFiles[source]().every((f) => existsSync(f));

async function runSetup(opts) {
  const project = projectDir(opts._[0], 'setup');
  const catalog = loadMapCatalog(root);
  let choice;
  try {
    choice = resolveSelection(catalog, (opts.select ?? '').split(',').map((s) => s.trim()).filter(Boolean));
  } catch (e) {
    fail(e.message);
  }
  if (choice.ready) {
    step(1, 1, 'Karte ins Projekt legen');
    installMap(project, join(root, choice.ready));
    emit({ type: 'done', text: `${choice.name} ist installiert.` });
    return;
  }

  const missing = choice.needs.filter((s) => !hasRaw(s));
  const key = () => setupKey(root, choice, choice.needs.flatMap((s) => rawFiles[s]()));
  const built = () => {
    try {
      return existsSync(SETUP_OUT) && readIndex(SETUP_OUT).info.setupKey === key();
    } catch {
      return false;
    }
  };
  const ready = !missing.length && built();

  mkdirSync(CACHE, { recursive: true });
  lockCache();
  const cacheNeed = ready ? 0 : missing.reduce((sum, s) => sum + catalog.sources[s].diskMb, 0) + choice.sizeMb;
  for (const [dir, need] of [[CACHE, cacheNeed], [project, choice.sizeMb]]) {
    const free = freeBytes(dir);
    if (free !== null && free < need * 1e6) fail(`Zu wenig Platz: Gebraucht werden etwa ${mb(need * 1e6)}, frei sind ${mb(free)}.\n${dir}`);
  }

  const count = missing.length + (ready ? 1 : 2);
  let at = 0;
  for (const s of missing) {
    step(++at, count, `${catalog.sources[s].name} laden`);
    await runDownload([s]);
  }
  if (ready) console.log('Diese Karte ist schon gebaut.');
  else {
    step(++at, count, 'Karte bauen');
    await runBuild(options([...choice.args, '--out', SETUP_OUT]), {
      name: choice.name, selection: choice.ids, setupKey: key(), reuse: true, onHeights: () => step(at, count, 'Höhen laden und Gelände rechnen'),
    });
  }
  step(++at, count, 'Karte ins Projekt legen');
  installMap(project, SETUP_OUT);
  emit({ type: 'done', text: `${choice.name} ist installiert.` });
}

function runStatus(opts) {
  const catalog = loadMapCatalog(root);
  let installed = null;
  if (opts._[0]) {
    const file = join(projectDir(opts._[0], 'status'), ...core.WORLD_MAP_DIR.split('/'), 'World.bcsmap');
    if (existsSync(file)) {
      try {
        const { info } = readIndex(file);
        const base = info.name === 'Grundkarte' ? resolveSelection(catalog, []) : null;
        installed = {
          name: base?.name ?? info.name,
          sizeMb: Math.round(statSync(file).size / 1e5) / 10,
          worldStage: info.worldStage,
          selection: info.selection ?? base?.ids ?? [],
          attribution: info.sources.filter((s) => s.license !== 'Public Domain').map((s) => s.attribution).join('; '),
        };
      } catch (e) {
        installed = { name: `nicht lesbar (${e.message})`, sizeMb: 0, worldStage: 0, selection: [], attribution: '' };
      }
    }
  }
  const files = cacheFiles();
  const status = {
    type: 'status',
    groups: catalog.groups,
    sources: catalogSources(catalog, hasRaw),
    installed,
    cache: { dir: CACHE, sizeMb: Math.round(files.reduce((sum, f) => sum + statSync(f).size, 0) / 1e6) },
    memoryGb: Math.round(totalmem() / 2 ** 30),
  };
  if (jsonMode()) {
    emit(status);
    return;
  }
  for (const g of catalog.groups) {
    console.log(`${g.name}${g.kind === 'one' ? ' (eine davon)' : ''}`);
    for (const o of g.options) console.log(`  ${o.id.padEnd(16)} ${o.name}, etwa ${o.sizeMb} MB`);
  }
  for (const s of status.sources) console.log(`Rohdaten ${s.name}: ${s.present ? 'geladen' : `fehlen, ${s.downloadMb} MB`}`);
  console.log(`Zwischenspeicher: ${CACHE}, ${status.cache.sizeMb} MB`);
  if (opts._[0]) console.log(installed ? `Im Projekt: ${installed.name}, ${installed.sizeMb} MB` : 'Im Projekt: keine Karte');
}

/** Dateien, die dieses Skript selbst angelegt hat und `clean` löschen darf. */
function cacheFiles() {
  const own = [...Object.values(rawFiles).flatMap((f) => f()), join(RAW, 'ne_10m_geography_marine_polys.geojson'), join(RAW, 'land-polygons-complete-4326.zip'), SETUP_OUT, partsFile(SETUP_OUT)];
  const heights = join(RAW, 'heights');
  const tiles = existsSync(heights) ? readdirSync(heights, { recursive: true }).filter((f) => /\.png(\.part)?$/.test(f)).map((f) => join(heights, f)) : [];
  return own.flatMap((f) => [f, `${f}.part`, `${f}.part.json`]).filter((f) => existsSync(f)).concat(tiles);
}

/**
 * Zwei Editoren teilen sich den Zwischenspeicher. Wer zuerst kommt, baut, der andere bekommt eine Meldung. Die
 * Datei bleibt nach einem Abbruch liegen und zählt nicht mehr, sobald es den Prozess nicht mehr gibt.
 */
function lockCache() {
  const lock = join(CACHE, 'setup.lock');
  for (let attempt = 0; ; attempt++) {
    try {
      writeFileSync(lock, String(process.pid), { flag: 'wx' });
      break;
    } catch (e) {
      if (e.code !== 'EEXIST' || attempt) throw e;
      const pid = Number(readFileSync(lock, 'utf8'));
      if (pid && isAlive(pid)) fail('Es läuft schon eine Karteninstallation, vielleicht in einem anderen Projekt. Bitte warten, bis sie fertig ist.');
      rmSync(lock, { force: true });
    }
  }
  process.on('exit', () => rmSync(lock, { force: true }));
}

function isAlive(pid) {
  try {
    process.kill(pid, 0); // prüft nur, geht auch unter Windows
    return true;
  } catch (e) {
    return e.code === 'EPERM';
  }
}

function runClean() {
  if (existsSync(CACHE)) lockCache();
  const files = cacheFiles();
  const bytes = files.reduce((sum, f) => sum + statSync(f).size, 0);
  for (const f of files) rmSync(f);
  rmSync(join(RAW, 'heights'), { recursive: true, force: true });
  emit({ type: 'done', text: `${mb(bytes)} gelöscht.` });
  console.log(`${mb(bytes)} gelöscht aus ${CACHE}`);
}

function runInfo(file) {
  const path = resolve(file ?? (existsSync(DEFAULT_OUT) ? DEFAULT_OUT : BASE_MAP));
  const { info, entries, heights } = openIndex(path);
  const tiles = new Map();
  for (const e of entries) {
    const s = tiles.get(e.stage) ?? { tiles: 0, bytes: 0 };
    if (e.size) s.tiles++;
    s.bytes += e.size;
    tiles.set(e.stage, s);
  }
  console.log(`${path}: ${mb(statSync(path).size)}, „${info.name}“, weltweit bis Stufe ${info.worldStage}`);
  for (const r of info.regions) console.log(`  Revier ${r.name}: ${r.bounds.join(', ')} bis Stufe ${r.stage}`);
  for (const s of info.sources) console.log(`  Quelle ${s.name}, ${s.license}, Nennung: ${s.attribution}`);
  for (const [stage, s] of [...tiles].sort((a, b) => a[0] - b[0])) console.log(`  Stufe ${String(stage).padStart(2)}: ${s.tiles} Kacheln, ${mb(s.bytes)}`);
  if (info.heights) console.log(`  Höhen: weltweit bis Stufe ${info.heights.worldStage}, in den Revieren bis ${info.heights.stage}, ${mb(heights.reduce((sum, e) => sum + e.size, 0))}`);
  else console.log('  keine Höhen, das Land ist überall gleich hoch');
}

const [command, ...rest] = argv;
const opts = options(rest.filter((a) => a !== '--help' && a !== '-h'));
if (!command || command === '--help' || command === '-h' || rest.includes('--help')) console.log(HELP);
else if (command === 'download') await runDownload(opts._, opts);
else if (command === 'build') await runBuild(opts);
else if (command === 'install') runInstall(opts);
else if (command === 'setup') await runSetup(opts);
else if (command === 'status') runStatus(opts);
else if (command === 'clean') runClean();
else if (command === 'info') runInfo(opts._[0]);
else if (command === 'base') {
  await runDownload(['natural-earth']);
  await buildMap({ out: BASE_MAP, heights: { mode: 'world', stage: 0 }, name: 'Grundkarte', coarseStage: 6, worldStage: 6, regions: [], osm: '', osmWorld: false, tolerance: 300, threads: threadCount() });
  buildSeaAreas();
} else fail(`Unbekannter Befehl „${command}“.\n\n${HELP}`);
