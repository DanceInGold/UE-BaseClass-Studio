#!/usr/bin/env node
/**
 * Baut die beiden Datenlisten neu, die im Repo liegen. Nur nötig, wenn sich die Quellen ändern.
 *
 *   node scripts/living-world/make-data.mjs <orte.geojson> <häfen.geojson> <sterne.json>
 *
 * Quellen: Natural Earth 1:10m "populated_places_simple" und "ports" (gemeinfrei) und der Bright Star Catalogue in der
 * Fassung von d3-celestial (stars.6.json).
 */
import { readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const [placesFile, portsFile, starsFile] = process.argv.slice(2);
if (!starsFile) {
  console.error('Aufruf: node scripts/living-world/make-data.mjs <orte.geojson> <häfen.geojson> <sterne.json>');
  process.exit(2);
}
const read = (file) => JSON.parse(readFileSync(file, 'utf8')).features;

/** Baustil je Land, Reihenfolge wie STYLE im Plugin: 0 North 1 British 2 Med 3 Nordic 4 Asia 5 Orient 6 Tropic 7 America 8 Modern. */
const countries = {
  1: 'GBR IRL IMN JEY GGY FLK SHN GIB AUS NZL ZAF',
  2: 'ESP PRT ITA MLT GRC HRV SVN MNE ALB CYP CYN FRA MCO SMR VAT TUR AND BIH ARG URY CHL',
  3: 'NOR SWE FIN ISL FRO GRL ALA SJM',
  4: 'JPN CHN KOR PRK TWN VNM HKG MAC MNG THA KHM LAO MMR',
  5: 'MAR DZA TUN LBY EGY SAU YEM OMN ARE QAT BHR KWT IRQ IRN ISR PSX JOR LBN SYR SDN MRT SAH DJI ERI SOM SOL PAK AFG',
  6: 'IND LKA BGD IDN MYS PHL SGP BRN TLS PNG FJI SLB VUT NCL WSM TON KIR MHL FSM PLW NRU TUV COK PYF PCN NIU WLF ASM GUM MNP MDV SYC MUS COM MDG BRA GUY SUR COL VEN ECU PER PAN CRI NIC HND SLV GTM BLZ MEX CUB JAM HTI DOM PRI BHS TCA CYM BRB GRD LCA VCT ATG DMA KNA TTO ABW CUW SXM MAF BLM AIA MSR VGB VIR BMU SEN GMB GNB GIN SLE LBR CIV GHA TGO BEN NGA CMR GNQ GAB COG COD AGO NAM MOZ TZA KEN CPV STP',
  7: 'USA CAN SPM',
};
const styleOf = {};
for (const [style, list] of Object.entries(countries)) for (const code of list.split(' ')) styleOf[code] = Number(style);

const ports = read(portsFile).map((f) => f.geometry.coordinates);
const near = (lat, lon) => ports.some(([x, y]) => Math.abs(y - lat) < 0.18 && Math.abs(x - lon) * Math.cos((lat * Math.PI) / 180) < 0.18);
// Der Hafen sucht sich das nächste Ufer. In Hamburg wäre das die Alster, er gehört an den langen geraden Kai von Altenwerder
const harbours = { Hamburg: [53.505, 9.936] };
const places = read(placesFile).map(({ properties: p, geometry }) => {
  const [lon, lat] = geometry.coordinates;
  let style = styleOf[p.adm0_a3] ?? styleOf[p.sov_a3] ?? 0;
  // Südfrankreich baut wie das Mittelmeer, der Norden wie der Norden. Bretagne und Normandie in Stein
  if (p.adm0_a3 === 'FRA' && lat > 46 && lat < 52) style = lon < -1 ? 1 : 0;
  // Neuengland bis Kalifornien: Holzhäuser, im Südwesten verputzt
  if (p.adm0_a3 === 'USA' && lat < 35 && lon < -114) style = 2;
  if (p.adm0_a3 === 'USA' && lat < 23) style = 6;
  return [p.name, +lat.toFixed(3), +lon.toFixed(3), Math.max(0, p.pop_max), style, near(lat, lon) ? 1 : 0, ...(harbours[p.name] ?? [])];
}).sort((a, b) => a[1] - b[1] || a[2] - b[2]);
writeFileSync(join(here, '..', '..', 'plugin', 'BcsLivingWorld', 'Resources', 'settlements.json'), `{"version":1,"quelle":"Natural Earth 1:10m, gemeinfrei","felder":["name","lat","lon","einwohner","stil","hafen","hafenLat","hafenLon"],"orte":[\n${places.map((p) => JSON.stringify(p)).join(',\n')}\n]}\n`);

const stars = read(starsFile).map((f) => [+((f.geometry.coordinates[0] + 360) % 360).toFixed(2), +f.geometry.coordinates[1].toFixed(2), +Number(f.properties.mag).toFixed(2), +(Number(f.properties.bv) || 0).toFixed(2)]).sort((a, b) => a[2] - b[2]);
writeFileSync(join(here, 'data', 'stars.json'), `{"quelle":"Bright Star Catalogue, Fassung von d3-celestial","felder":["rektaszension","deklination","helligkeit","farbe"],"sterne":${JSON.stringify(stars)}}\n`);
console.log(`${places.length} Orte, davon ${places.filter((p) => p[5]).length} mit Hafen, ${stars.length} Sterne`);
