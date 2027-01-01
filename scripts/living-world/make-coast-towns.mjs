#!/usr/bin/env node
/**
 * Baut die Liste der Städte am Wasser neu (Resources/coast-towns.json). Dort sucht die lebendige Welt nach Kaimauern und Häfen.
 * Nur nötig, wenn sich die Quellen ändern.
 *
 *   pnpm world:map download osm
 *   node scripts/living-world/make-coast-towns.mjs [land_polygons.shp]
 *
 * Quellen: Overture Maps "division" (Orte mit Einwohnern aus OpenStreetMap, ODbL) und die Küsten von osmdata.openstreetmap.de.
 */
import { closeSync, existsSync, openSync, readdirSync, readFileSync, readSync, statSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { asyncBufferFromUrl, cachedAsyncBuffer, parquetMetadataAsync, parquetReadObjects } from 'hyparquet';
import { compressors } from 'hyparquet-compressors';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const shapes = process.argv[2] ?? join(root, 'out', 'world', 'raw', 'land_polygons.shp');
if (!existsSync(shapes)) {
  console.error(`Küsten fehlen (${shapes}). Erst: pnpm world:map download osm`);
  process.exit(2);
}
const LEAST_PEOPLE = 5000;
/** So weit reicht eine Stadt um ihre Mitte, in km. Wie TownReach in QuayFinder.h. */
const reach = (people) => Math.min(Math.max(Math.sqrt(people / (Math.PI * 2000)) + 1, 1.5), 20);

// ---- Wo Küste ist: Felder von 0,02 Grad ---------------------------------------------------------

const STEP = 0.02;
const COLUMNS = 360 / STEP;
const coast = new Uint8Array(COLUMNS * (180 / STEP));
const cell = (lon, lat) => Math.min(Math.floor((lat + 90) / STEP), 180 / STEP - 1) * COLUMNS + ((Math.floor((lon + 180) / STEP) % COLUMNS) + COLUMNS) % COLUMNS;
const mark = (ax, ay, bx, by) => {
  const count = Math.ceil(Math.max(Math.abs(bx - ax), Math.abs(by - ay)) / (STEP / 2));
  for (let i = 0; i <= count; i++) coast[cell(ax + (bx - ax) * (count ? i / count : 0), ay + (by - ay) * (count ? i / count : 0))] = 1;
};
const file = openSync(shapes, 'r');
const size = statSync(shapes).size;
const head = Buffer.alloc(8);
for (let at = 100; at < size;) {
  readSync(file, head, 0, 8, at);
  const length = head.readInt32BE(4) * 2;
  const record = Buffer.alloc(length);
  readSync(file, record, 0, length, at + 8);
  at += 8 + length;
  if (record.readInt32LE(0) !== 5) continue;
  const [parts, points] = [record.readInt32LE(36), record.readInt32LE(40)];
  for (let p = 0; p < parts; p++) {
    const end = p + 1 < parts ? record.readInt32LE(44 + (p + 1) * 4) : points;
    const first = 44 + parts * 4 + record.readInt32LE(44 + p * 4) * 16;
    let [x, y] = [record.readDoubleLE(first), record.readDoubleLE(first + 8)];
    for (let i = first + 16; i < 44 + parts * 4 + end * 16; i += 16) {
      const [nx, ny] = [record.readDoubleLE(i), record.readDoubleLE(i + 8)];
      mark(x, y, nx, ny);
      [x, y] = [nx, ny];
    }
  }
}
closeSync(file);
// Häfen hinter der Küste, zum Beispiel Hamburg
const waterways = join(root, 'world', 'waterways');
for (const name of readdirSync(waterways)) {
  const { river, quay } = JSON.parse(readFileSync(join(waterways, name), 'utf8'));
  for (const ring of [...river, ...quay].flat()) ring.forEach(([x, y], i) => i && mark(...ring[i - 1], x, y));
}
function nearWater(lat, lon, km) {
  const up = km / 111.2;
  const side = up / Math.max(0.1, Math.cos((lat * Math.PI) / 180));
  for (let y = lat - up; y <= lat + up + STEP; y += STEP) {
    for (let x = lon - side; x <= lon + side + STEP; x += STEP) if (Math.abs(y) < 90 && coast[cell(x, y)]) return true;
  }
  return false;
}

// ---- Städte -------------------------------------------------------------------------------------

const BUCKET = 'https://overturemaps-us-west-2.s3.amazonaws.com';
const list = async (query) => (await fetch(`${BUCKET}/?list-type=2&${query}`)).text();
const release = [...(await list('prefix=release/&delimiter=/')).matchAll(/<Prefix>release\/([^/<]+)\/<\/Prefix>/g)].map((m) => m[1]).sort().at(-1);
const towns = [];
for (const [, key, bytes] of (await list(`prefix=release/${release}/theme=divisions/type=division/`)).matchAll(/<Key>([^<]*)<\/Key>.*?<Size>(\d+)<\/Size>/gs)) {
  const source = cachedAsyncBuffer(await asyncBufferFromUrl({ url: `${BUCKET}/${key}`, byteLength: Number(bytes) }));
  const metadata = await parquetMetadataAsync(source);
  let rowStart = 0;
  const groups = metadata.row_groups.map((g) => ({ rowStart, rowEnd: (rowStart += Number(g.num_rows)) }));
  await Promise.all(Array.from({ length: 8 }, async () => {
    for (let group = groups.pop(); group; group = groups.pop()) {
      for (const d of await parquetReadObjects({ file: source, metadata, compressors, ...group, columns: ['bbox', 'subtype', 'class', 'population', 'names'] })) {
        if (d.subtype !== 'locality' || (d.class !== 'city' && d.class !== 'town') || !(Number(d.population) >= LEAST_PEOPLE)) continue;
        const [lat, lon, people] = [+Number(d.bbox.ymin).toFixed(4), +Number(d.bbox.xmin).toFixed(4), Number(d.population)];
        if (nearWater(lat, lon, reach(people))) towns.push([d.names?.primary ?? '', lat, lon, people]);
      }
    }
  }));
}
towns.sort((a, b) => a[1] - b[1] || a[2] - b[2]);
writeFileSync(join(root, 'plugin', 'BcsLivingWorld', 'Resources', 'coast-towns.json'), `{"version":1,"quelle":"Overture Maps ${release} und OpenStreetMap, ODbL 1.0, © OpenStreetMap contributors","felder":["name","lat","lon","einwohner"],"orte":[\n${towns.map((t) => JSON.stringify(t)).join(',\n')}\n]}\n`);
console.log(`${towns.length} Städte am Wasser`);
