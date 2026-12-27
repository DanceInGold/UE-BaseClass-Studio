#!/usr/bin/env node
/**
 * Echte Häuser für eine Stadt: rechnet das 3D-Gebäudemodell LoD2 der Stadt (CityGML) in eine kleine Datei für die lebendige
 * Welt um. Nur für die Entwicklung des Tools, im Plugin liegt das Ergebnis schon bei.
 *
 *   pnpm world:buildings hamburg <Ordner mit den .gml-Dateien> [--distance 3000]
 */
import { mkdirSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { convert, HOUSE, markPartyWalls, packCity, plane, readCityGml, utmToGeo, WALL } from './lib/city-buildings.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const CITIES = {
  hamburg: {
    latitude: 53.55,
    waterways: 'hamburg.json',
    note: 'Freie und Hansestadt Hamburg, Landesbetrieb Geoinformation und Vermessung (LGV): 3D-Gebäudemodell LoD2-DE Hamburg, Ausgabe 2026-04-28. Datenlizenz Deutschland Namensnennung 2.0, https://www.govdata.de/dl-de/by-2-0. Daten verändert: umgerechnet, vereinfacht und auf Häuser am Wasser gekürzt.',
  },
};

const args = process.argv.slice(2).filter((a) => a !== '--');
const flag = args.indexOf('--distance');
const distance = flag >= 0 ? Number(args.splice(flag, 2)[1]) : 3000;
const [id, folder] = args;
const city = CITIES[id];
if (!city || !folder || !(distance > 0)) {
  console.error(`Aufruf: pnpm world:buildings <Stadt> <Ordner mit .gml> [--distance <Meter vom Wasser>]. Städte: ${Object.keys(CITIES).join(', ')}`);
  process.exit(1);
}

const { equator, from } = plane(city.latitude);
const toPlane = (east, north) => from(...utmToGeo(east, north));

// Nur was man vom Schiff aus sieht: Abstand zu befahrbarem Wasser, die Ufer als Punkte alle 100 m
const CELL = distance * 100;
const shore = new Map();
const cellOf = (x, y) => `${Math.floor(x / CELL)},${Math.floor(y / CELL)}`;
const waterways = JSON.parse(readFileSync(join(root, 'world', 'waterways', city.waterways), 'utf8'));
for (const ring of [...waterways.river, ...waterways.quay].flatMap((entry) => (Array.isArray(entry[0][0]) ? entry : [entry]))) {
  ring.forEach((point, i) => {
    const a = from(point[1], point[0]), next = ring[(i + 1) % ring.length], b = from(next[1], next[0]);
    const steps = Math.max(1, Math.ceil(Math.hypot(b[0] - a[0], b[1] - a[1]) / 10000));
    for (let k = 0; k < steps; k++) {
      const p = [a[0] + ((b[0] - a[0]) * k) / steps, a[1] + ((b[1] - a[1]) * k) / steps];
      const key = cellOf(...p);
      if (!shore.has(key)) shore.set(key, []);
      shore.get(key).push(p);
    }
  });
}
const nearWater = (x, y) => {
  for (let i = -1; i <= 1; i++) for (let j = -1; j <= 1; j++) {
    for (const p of shore.get(cellOf(x + i * CELL, y + j * CELL)) ?? []) if ((p[0] - x) ** 2 + (p[1] - y) ** 2 < CELL * CELL) return true;
  }
  return false;
};

const files = readdirSync(folder).filter((name) => name.toLowerCase().endsWith('.gml')).sort();
if (!files.length) {
  console.error(`In ${resolve(folder)} liegen keine .gml-Dateien.`);
  process.exit(1);
}
const houses = [], left = { far: 0, tiny: 0, broken: 0 };
const brokenIds = [];
files.forEach((name, index) => {
  for (const building of readCityGml(readFileSync(join(folder, name), 'utf8'))) {
    const place = building.Ground[0]?.[0]?.[0];
    if (place && !nearWater(...toPlane(place[0], place[1]))) { left.far++; continue; }
    const house = convert(building, toPlane);
    if (!house) { left.broken++; if (brokenIds.length < 20) brokenIds.push(building.id); continue; }
    // Gartenhäuser, Müllboxen und Carports sieht niemand
    if (house.area < 18 || (house.kind === HOUSE.small && house.area < 30) || house.height < 1.8) { left.tiny++; continue; }
    houses.push(house);
  }
  if (index % 50 === 49) console.log(`${index + 1} von ${files.length} Kacheln, ${houses.length} Häuser`);
});
const party = markPartyWalls(houses);
const file = packCity(houses, { equator, note: city.note });
const out = join(root, 'plugin', 'BcsLivingWorld', 'Resources', 'cities', `${id}.bcscity`);
mkdirSync(dirname(out), { recursive: true });
writeFileSync(out, file);

const count = (pick) => Object.entries(houses.reduce((sum, h) => { const k = pick(h); sum[k] = (sum[k] ?? 0) + 1; return sum; }, {})).sort((a, b) => b[1] - a[1]).map(([k, n]) => `${k} ${n}`).join(', ');
const names = Object.keys(HOUSE);
console.log(`${houses.length} Häuser, ${(file.length / 1e6).toFixed(1)} MB: ${out}`);
console.log(`Weggelassen: ${left.far} weit weg vom Wasser, ${left.tiny} sehr kleine, ${left.broken} ohne brauchbare Flächen${brokenIds.length ? ` (${brokenIds.join(', ')})` : ''}`);
console.log(`Arten: ${count((h) => names[h.kind])}`);
console.log(`Je Haus im Mittel: ${(houses.reduce((s, h) => s + h.points.length, 0) / houses.length).toFixed(1)} Punkte, ${(houses.reduce((s, h) => s + h.walls.length, 0) / houses.length).toFixed(1)} Wände, ${(houses.reduce((s, h) => s + h.roof.length, 0) / houses.length).toFixed(1)} Dachdreiecke. Brandwände: ${party}, Dachstufen: ${houses.reduce((s, h) => s + h.walls.filter((w) => w.kind === WALL.inner).length, 0)}`);
console.log(`Höchste: ${[...houses].sort((a, b) => b.height - a.height).slice(0, 12).map((h) => `${h.id} ${h.name} ${h.height.toFixed(0)} m`).join('; ')}`);
console.log(`Mit Namen (${houses.filter((h) => h.name).length}): ${houses.filter((h) => h.name).sort((a, b) => b.area - a.area).slice(0, 25).map((h) => `${h.name} ${h.id}`).join('; ')}`);
