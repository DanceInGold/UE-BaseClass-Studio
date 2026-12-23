#!/usr/bin/env node
/**
 * Befahrbares Wasser hinter der Küste: holt Flüsse, Hafenbecken und Kanäle eines Reviers aus Overture Maps und legt sie als
 * kleine Datei nach world/waterways/. Nur für die Entwicklung des Tools, wer eine Karte baut, braucht es nicht.
 *
 *   pnpm world:water hamburg
 *
 * Overture hebt nur die letzten Ausgaben auf. Darum liegt das Ergebnis im Repo, statt es beim Bauen zu laden.
 */
import { writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { area as ringArea, Clipper64, ClipType, difference, EndType, FillRule, inflatePaths, intersect as cross, isPositive, JoinType, pointInPolygon, PointInPolygonResult, PolyTree64, simplifyPaths, union as merge } from 'clipper2-ts';
import { asyncBufferFromUrl, cachedAsyncBuffer, parquetMetadataAsync, parquetReadObjects } from 'hyparquet';
import { compressors } from 'hyparquet-compressors';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const BUCKET = 'https://overturemaps-us-west-2.s3.amazonaws.com';

/** Grenzen als Westen, Süden, Osten, Norden in Grad, Längen in Metern. */
const AREAS = {
  hamburg: {
    name: 'Elbe und Hamburger Hafen',
    bounds: [8.6, 53.4, 10.13, 53.98],
    /** Hier gelten Ufer als Kaimauer, und auch schmale Kanäle zählen. */
    harbor: [9.845, 53.44, 10.13, 53.6],
    /** Schmaleres Wasser im Hafen fällt weg, etwa Gräben. */
    harborWidth: 10,
    /** Außerhalb des Hafens bleibt nur der Strom selbst, ohne Nebenflüsse. */
    riverWidth: 120,
    /** Ein Punkt im Strom, alles andere muss von dort aus erreichbar sein. */
    seed: [9.95, 53.5435],
    /** Auch ohne Weg für Schiffe dabei, weil es das Stadtbild prägt: Außen- und Binnenalster. */
    extra: [[10.006, 53.568], [9.995, 53.5555]],
  },
};
const KINDS = ['river', 'canal', 'water', 'lake', 'reservoir'];
const NOT = ['wastewater', 'pond', 'fishpond', 'ditch', 'drain', 'moat', 'sewage', 'stream'];

const id = process.argv.slice(2).find((a) => a !== '--');
const area = AREAS[id];
if (!area) {
  console.error(`Revier fehlt. Es gibt: ${Object.keys(AREAS).join(', ')}`);
  process.exit(1);
}

// ---- Rechnen in Zentimetern um die Mitte des Reviers -------------------------------------------

const [west, south, east, north] = area.bounds;
const middle = [(west + east) / 2, (south + north) / 2];
const perLat = 11132000;
const perLon = perLat * Math.cos((middle[1] * Math.PI) / 180);
const toPlane = ([lon, lat]) => ({ x: Math.round((lon - middle[0]) * perLon), y: Math.round((lat - middle[1]) * perLat) });
const digits = (v) => Math.round(v * 1e6) / 1e6;
const toGeo = ({ x, y }) => [digits(x / perLon + middle[0]), digits(y / perLat + middle[1])];
const rectangle = ([w, s, e, n]) => [[[w, s], [e, s], [e, n], [w, n]].map(toPlane)];

const union = (a, b = []) => merge([...a, ...b], FillRule.NonZero);
const intersect = (a, b) => cross(a, b, FillRule.NonZero);
const subtract = (a, b) => difference(a, b, FillRule.NonZero);
const grow = (paths, meters) => inflatePaths(paths, meters * 100, JoinType.Round, EndType.Polygon, 2, 10);
/** Nimmt alles weg, was schmaler ist. */
const open = (paths, width) => intersect(grow(grow(paths, -width / 2), width / 2 + 0.5), paths);
/** Flächen mit ihren Löchern, je Fläche eine Liste von Ringen. */
function polygons(paths) {
  const c = new Clipper64();
  c.addSubject(paths);
  const tree = new PolyTree64();
  c.execute(ClipType.Union, FillRule.NonZero, tree);
  const out = [];
  const collect = (node) => {
    for (let i = 0; i < node.count; i++) {
      const outer = node.child(i);
      const polygon = [outer.poly];
      for (let k = 0; k < outer.count; k++) {
        polygon.push(outer.child(k).poly);
        collect(outer.child(k));
      }
      out.push(polygon);
    }
  };
  collect(tree);
  return out;
}
const contains = (polygon, at) => pointInPolygon(at, polygon[0]) !== PointInPolygonResult.IsOutside && !polygon.slice(1).some((h) => pointInPolygon(at, h) === PointInPolygonResult.IsInside);
const hectares = (paths) => paths.reduce((sum, p) => sum + ringArea(p), 0) / 1e8;

// ---- Laden -------------------------------------------------------------------------------------

const list = async (query) => (await (await fetch(`${BUCKET}/?list-type=2&${query}`)).text());
const release = [...(await list('prefix=release/&delimiter=/')).matchAll(/<Prefix>release\/([^/<]+)\/<\/Prefix>/g)].map((m) => m[1]).sort().at(-1);
if (!release) throw new Error('Overture nennt keine Ausgabe.');
console.log(`Overture ${release}, ${area.name}`);
const files = [...(await list(`prefix=release/${release}/theme=base/type=water/`)).matchAll(/<Key>([^<]*)<\/Key>.*?<Size>(\d+)<\/Size>/gs)];
const rows = (await Promise.all(files.map(async ([, key, size]) => {
  const file = cachedAsyncBuffer(await asyncBufferFromUrl({ url: `${BUCKET}/${key}`, byteLength: Number(size) }));
  const metadata = await parquetMetadataAsync(file);
  const found = [];
  let first = 0;
  for (const group of metadata.row_groups) {
    const rowStart = first;
    first += Number(group.num_rows);
    const limit = (name, end) => group.columns.find((c) => c.meta_data.path_in_schema.join('.') === `bbox.${name}`).meta_data.statistics[end];
    if (limit('xmin', 'min_value') > east || limit('xmax', 'max_value') < west || limit('ymin', 'min_value') > north || limit('ymax', 'max_value') < south) continue;
    found.push(...await parquetReadObjects({ file, metadata, compressors, rowStart, rowEnd: first, columns: ['bbox', 'geometry', 'subtype', 'class'] }));
  }
  return found.filter(({ bbox: b }) => b.xmin <= east && b.xmax >= west && b.ymin <= north && b.ymax >= south);
}))).flat();

const pathsOf = (g) => {
  const all = g.type === 'Polygon' ? [g.coordinates] : g.type === 'MultiPolygon' ? g.coordinates : [];
  return all.flatMap((rings) => rings.map((ring, i) => {
    const path = ring.slice(0, -1).map(toPlane);
    // Außen linksherum, Löcher rechtsherum, damit sich Nachbarn beim Vereinen nicht aufheben
    if (isPositive(path) !== (i === 0)) path.reverse();
    return path;
  }));
};
const box = rectangle(area.bounds);
/** Nur was über Nachbarn mit dem Strom oder einem Ort aus `extra` verbunden sein kann. Tausende Teiche machten Clipper sonst langsam. */
function reachable(candidates) {
  const near = 1e-5;
  const touch = (a, b) => a.xmin <= b.xmax + near && a.xmax >= b.xmin - near && a.ymin <= b.ymax + near && a.ymax >= b.ymin - near;
  const queue = [area.seed, ...area.extra].map(([x, y]) => ({ xmin: x, xmax: x, ymin: y, ymax: y }));
  const found = new Set();
  while (queue.length) {
    const at = queue.pop();
    for (const r of candidates) {
      if (found.has(r) || !touch(at, r.bbox)) continue;
      found.add(r);
      queue.push(r.bbox);
    }
  }
  return [...found];
}
const water = intersect(reachable(rows.filter((r) => /Polygon/.test(r.geometry?.type) && KINDS.includes(r.subtype) && !NOT.includes(r.class))).flatMap((r) => pathsOf(r.geometry)), box);
const sea = intersect(rows.filter((r) => r.subtype === 'ocean').flatMap((r) => pathsOf(r.geometry)), box);
if (!water.length || !sea.length) throw new Error('Overture hat hier kein Wasser geliefert.');

// ---- Auswählen ---------------------------------------------------------------------------------

const harbor = rectangle(area.harbor);
// Flächen, die sich nur berühren, sollen zusammenwachsen
const joined = grow(grow(water, 0.6), -0.6);
const wide = union(open(subtract(joined, harbor), area.riverWidth), open(intersect(joined, grow(harbor, area.riverWidth)), area.harborWidth));
const parts = polygons(grow(grow(wide, 0.6), -0.6));
const wanted = [area.seed, ...area.extra].map((p) => {
  const part = parts.find((q) => contains(q, toPlane(p)));
  if (!part) throw new Error(`Bei ${p.join(', ')} ist kein Wasser.`);
  return part;
});
const chosen = [...new Set(wanted)].flat();
// Ein Stück ins Meer hinein, damit an der Mündung kein Streifen Land stehen bleibt
const mouth = intersect(sea, grow(wanted[0], 300));
if (!mouth.length) throw new Error('Der Strom erreicht das Meer nicht.');
const all = simplifyPaths(union(chosen, mouth), 30);

// Beide Teile überlappen sich etwas, sonst bliebe an der Naht ein Haar Land
const quay = intersect(all, grow(harbor, 10));
const river = subtract(all, harbor);
const rings = (paths) => polygons(paths).filter((p) => hectares(p) > 0.02).map((p) => p.map((ring) => ring.map(toGeo)));
const out = {
  format: 'bcs-waterways',
  version: 1,
  name: area.name,
  source: { name: `Overture Maps ${release}, Wasserflächen aus OpenStreetMap`, license: 'ODbL 1.0', attribution: '© OpenStreetMap contributors, Overture Maps Foundation', date: release.slice(0, 10) },
  bounds: area.bounds,
  river: rings(river),
  quay: rings(quay),
};
const lines = (kind) => `  ${JSON.stringify(kind)}: [\n${out[kind].map((p) => `    [${p.map((r) => JSON.stringify(r)).join(',\n     ')}]`).join(',\n')}\n  ]`;
const head = ['format', 'version', 'name', 'source', 'bounds'].map((k) => `  ${JSON.stringify(k)}: ${JSON.stringify(out[k])}`);
const target = join(root, 'world', 'waterways', `${id}.json`);
writeFileSync(target, `{\n${[...head, lines('river'), lines('quay')].join(',\n')}\n}\n`);
const points = (kind) => out[kind].flat().reduce((sum, r) => sum + r.length, 0);
for (const kind of ['river', 'quay']) console.log(`  ${kind}: ${out[kind].length} Flächen, ${points(kind)} Punkte, ${Math.round(hectares(kind === 'river' ? river : quay))} ha`);
console.log(`→ ${target}`);
