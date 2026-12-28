/**
 * Echte Häuser: liest das 3D-Gebäudemodell LoD2 (CityGML) und schreibt es klein für die lebendige Welt.
 *
 * Aufbau der Datei *.bcscity, alles little endian. Gelesen wird sie von
 * plugin/BcsLivingWorld/Source/BcsLivingWorld/Public/RealHouses.h.
 *
 *   Kopf    'BCSC', u32 Version, f64 Umfang (Länge des Äquators in Einheiten der Datei), f64 Kachel (Kantenlänge),
 *           u32 Zahl der Kacheln, u32 Länge des Hinweises, Hinweis zu Quelle und Lizenz als UTF-8
 *   Liste   je Kachel: i32 Nord, i32 Ost, u32 Beginn, u32 gepackt, u32 entpackt, u32 Häuser
 *   Kachel  mit zlib gepackt, Häuser hintereinander:
 *           u8 Länge + Kennung, u8 Länge + Name, u8 Art, u8 Dachform, u8 Geschosse, i16 Höhe über dem Meer in dm,
 *           i32 Nord, i32 Ost (Ecke in cm ab der Kachel)
 *           u16 Punkte: je u16 Nord, Ost, Höhe über dem Boden in cm
 *           u16 Wände: je u8 Art (WALL), u8 Zahl, dann u16 Punkte der Oberkante. Von außen gesehen von links nach rechts
 *           u16 Dachdreiecke: je drei u16 Punkte
 *
 * Eine Einheit ist auf der Breite der Stadt 1 cm. Die Ebene ist dieselbe Mercator-Karte wie im Spiel, Nord ist X, Ost ist Y.
 */
import { deflateSync } from 'node:zlib';
import earcut from 'earcut';

export const VERSION = 1;
/** Kantenlänge einer Kachel in cm. */
export const TILE = 25000;
/** Außen: Module und Fenster. Innen: Stufe zwischen zwei Dächern desselben Hauses. Brandwand: grenzt an ein anderes Haus. */
export const WALL = { outer: 0, inner: 1, party: 2 };
/** Art des Hauses, dieselben Zahlen wie ERealKind in RealHouses.h. */
export const HOUSE = { home: 0, shop: 1, warehouse: 2, office: 3, church: 4, small: 5, tower: 6, roof: 7 };

const EARTH = 6378137;
const RAD = Math.PI / 180;

/** ETRS89/UTM nach Breite und Länge in Grad, auf Millimeter genau (Reihe nach Krüger). */
export function utmToGeo(east, north, zone = 32) {
  const f = 1 / 298.257222101, n = f / (2 - f);
  const A = (EARTH / (1 + n)) * (1 + n ** 2 / 4 + n ** 4 / 64);
  const beta = [n / 2 - (2 * n ** 2) / 3 + (37 * n ** 3) / 96, n ** 2 / 48 + n ** 3 / 15, (17 * n ** 3) / 480];
  const delta = [2 * n - (2 * n ** 2) / 3 - 2 * n ** 3, (7 * n ** 2) / 3 - (8 * n ** 3) / 5, (56 * n ** 3) / 15];
  const xi = north / (0.9996 * A), eta = (east - 500000) / (0.9996 * A);
  let xi0 = xi, eta0 = eta;
  beta.forEach((b, i) => {
    const k = 2 * (i + 1);
    xi0 -= b * Math.sin(k * xi) * Math.cosh(k * eta);
    eta0 -= b * Math.cos(k * xi) * Math.sinh(k * eta);
  });
  const chi = Math.asin(Math.sin(xi0) / Math.cosh(eta0));
  const latitude = chi + delta.reduce((sum, d, i) => sum + d * Math.sin(2 * (i + 1) * chi), 0);
  return [latitude / RAD, zone * 6 - 183 + Math.atan2(Math.sinh(eta0), Math.cos(xi0)) / RAD];
}

/** Die Ebene der Datei: 1 cm auf dieser Breite, sonst die Mercator-Karte des Spiels. */
export function plane(latitude) {
  const equator = 2 * Math.PI * EARTH * Math.cos(latitude * RAD) * 100;
  return {
    equator,
    from: (lat, lon) => [(Math.log(Math.tan(Math.PI / 4 + (lat * RAD) / 2)) * equator) / (2 * Math.PI), (lon / 360) * equator],
  };
}

/** Gebäudefunktion nach ALKIS auf die Arten im Spiel. */
export function kindOf(code) {
  const [group, number] = [code.slice(0, 5), Number(code.split('_')[1])];
  if (group === '51001') return HOUSE.tower;
  if (group === '51002' || group === '51003') return HOUSE.tower;
  if (group === '51009') return HOUSE.roof;
  if (group !== '31001') return HOUSE.warehouse;
  if (number === 1313 || number === 1310 || number === 2463 || number === 2460 || number === 2465 || number === 2723) return HOUSE.small;
  if (number < 1100) return HOUSE.home;
  if (number === 1100 || number === 1110 || number === 1120 || number === 1130) return HOUSE.shop;
  if (number < 2000) return HOUSE.home;
  if (number === 2020 || number === 2030 || number === 2040 || number === 2060) return HOUSE.office;
  if (number < 2100) return HOUSE.shop;
  if (number === 2310) return HOUSE.shop;
  if (number < 3000) return HOUSE.warehouse;
  if (number >= 3040 && number < 3050) return HOUSE.church;
  return HOUSE.office;
}

/**
 * Kennung im Spiel. Die der Vermessung unterscheiden große und kleine Buchstaben, Namen in Unreal und Dateien unter Windows nicht.
 * Welche Buchstaben klein waren, steht darum als Zahl dahinter: DEHHALKAJ0000pTk wird HH_J0000PTK_160.
 */
export function shortId(id) {
  const [, state, rest] = id.match(/^DE([A-Z]{2})(?:ALKA)?(.+)$/) ?? [null, '', id];
  const mask = [...rest].reduce((sum, letter, i) => (/[a-z]/.test(letter) ? sum + 2n ** BigInt(i) : sum), 0n);
  return `${state ? `${state}_` : ''}${rest.toUpperCase()}_${mask}`;
}

const inside = (rings, x, y) => {
  let hit = false;
  for (const ring of rings) {
    for (let i = 0, j = ring.length - 1; i < ring.length; j = i++) {
      const [ax, ay] = ring[i], [bx, by] = ring[j];
      if (ay > y !== by > y && x < ((bx - ax) * (y - ay)) / (by - ay) + ax) hit = !hit;
    }
  }
  return hit;
};

const decode = (text) => text.replace(/&(lt|gt|quot|apos|amp);/g, (_all, name) => ({ lt: '<', gt: '>', quot: '"', apos: "'", amp: '&' })[name]);
const one = (text, pattern) => text.match(pattern)?.[1];

/** Ein Element bldg:Building als einfache Ringe in Metern [Ost, Nord, Höhe], ohne den wiederholten letzten Punkt. */
export function readBuilding(text) {
  const surfaces = { Roof: [], Wall: [], Ground: [] };
  for (const [, kind, body] of text.matchAll(/<bldg:(Roof|Wall|Ground)Surface[ >]([\s\S]*?)<\/bldg:\1Surface>/g)) {
    for (const [, polygon] of body.matchAll(/<gml:Polygon[ >]([\s\S]*?)<\/gml:Polygon>/g)) {
      const rings = [...polygon.matchAll(/<gml:posList[^>]*>([^<]*)<\/gml:posList>/g)].map(([, list]) => {
        const n = list.trim().split(/\s+/).map(Number);
        const ring = [];
        for (let i = 0; i + 2 < n.length; i += 3) ring.push([n[i], n[i + 1], n[i + 2]]);
        const [a, b] = [ring[0], ring.at(-1)];
        if (ring.length > 1 && a.every((v, k) => Math.abs(v - b[k]) < 1e-6)) ring.pop();
        return ring;
      }).filter((ring) => ring.length > 2 && ring.every((p) => p.every(Number.isFinite)));
      if (rings.length) surfaces[kind].push(rings);
    }
  }
  return {
    id: (one(text, /^<bldg:Building[^>]*gml:id="([^"]*)"/) ?? '').replace(/[^A-Za-z0-9_]/g, '_'),
    name: decode(one(text.slice(0, 2000), /<gml:name[^>]*>([^<]*)</) ?? '').trim(),
    function: one(text, /<bldg:function[^>]*>([^<]*)</) ?? '',
    roof: Number(one(text, /<bldg:roofType[^>]*>([^<]*)</) ?? 0),
    storeys: Number(one(text, /<bldg:storeysAboveGround[^>]*>([^<]*)</) ?? 0),
    ...surfaces,
  };
}

/** Alle Gebäude einer Kachel des Landesbetriebs. */
export function* readCityGml(text) {
  const END = '</bldg:Building>';
  for (let at = text.indexOf('<bldg:Building '); at >= 0;) {
    const end = text.indexOf(END, at);
    if (end < 0) return;
    yield readBuilding(text.slice(at, end + END.length));
    at = text.indexOf('<bldg:Building ', end);
  }
}

/** Die Oberkante einer Wand von einem Ende zum anderen. Sprünge in der Höhe bleiben. */
function topEdge(ring) {
  let a = 0, b = 1, far = -1;
  for (let i = 0; i < ring.length; i++) for (let j = i + 1; j < ring.length; j++) {
    const d = Math.hypot(ring[i][0] - ring[j][0], ring[i][1] - ring[j][1]);
    if (d > far) [a, b, far] = [i, j, d];
  }
  if (far < 1) return null;
  const [ox, oy] = ring[a], ux = (ring[b][0] - ox) / far, uy = (ring[b][1] - oy) / far;
  const along = ring.map((p) => (p[0] - ox) * ux + (p[1] - oy) * uy);
  const lowest = (t) => ring.reduce((best, p, i) => (Math.abs(along[i] - t) < 1 && (best < 0 || p[2] < ring[best][2]) ? i : best), -1);
  const first = lowest(0), last = lowest(far);
  const arc = (step) => {
    const list = [];
    for (let i = first; ; i = (i + step + ring.length) % ring.length) { list.push(i); if (i === last) return list; }
  };
  const mean = (list) => list.reduce((sum, i) => sum + ring[i][2], 0) / list.length;
  const up = arc(1), down = arc(-1);
  const top = mean(up) >= mean(down) ? up : down;
  if (top.length > 2 && Math.abs(along[top[1]] - along[top[0]]) < 1) top.shift();
  if (top.length > 2 && Math.abs(along[top.at(-2)] - along[top.at(-1)]) < 1) top.pop();
  return top.map((i) => ring[i]);
}

function newell(ring) {
  const n = [0, 0, 0];
  ring.forEach((a, i) => {
    const b = ring[(i + 1) % ring.length];
    n[0] += (a[1] - b[1]) * (a[2] + b[2]);
    n[1] += (a[2] - b[2]) * (a[0] + b[0]);
    n[2] += (a[0] - b[0]) * (a[1] + b[1]);
  });
  return n;
}

/** Punkte näher als 6 cm werden einer: Die Traufen der Vorlage weichen um Millimeter ab, manche Kanten sind nur wenige cm lang. */
function welder() {
  const WELD = 6;
  const places = [], points = [];
  return {
    points,
    add([x, y, z]) {
      let place = places.find((p) => Math.hypot(p.x - x, p.y - y) <= WELD);
      if (!place) places.push((place = { x: Math.round(x), y: Math.round(y), heights: [] }));
      let known = place.heights.find((h) => Math.abs(h.z - z) <= WELD);
      if (!known) {
        place.heights.push((known = { z: Math.round(z), index: points.length }));
        points.push([place.x, place.y, known.z]);
      }
      return known.index;
    },
  };
}

/** Rechnet ein gelesenes Gebäude in die Ebene um. null: zu wenig übrig. */
export function convert(building, toPlane) {
  if (!building.id || !building.Ground.length || !building.Roof.length) return null;
  const ground = Math.min(...building.Ground.flat(2).map((p) => p[2]));
  const place = ([e, n, z]) => { const [x, y] = toPlane(e, n); return [x, y, (z - ground) * 100]; };
  const move = (polygons) => polygons.map((rings) => rings.map((ring) => ring.map(place)));
  const footprint = move(building.Ground).flat();
  const xs = footprint.flat().map((p) => p[0]), ys = footprint.flat().map((p) => p[1]);
  const box = xs.reduce((b, x, i) => [Math.min(b[0], x), Math.min(b[1], ys[i]), Math.max(b[2], x), Math.max(b[3], ys[i])], [Infinity, Infinity, -Infinity, -Infinity]);
  const corner = [Math.floor(box[0]) - 100, Math.floor(box[1]) - 100];
  const local = ([x, y, z]) => [x - corner[0], y - corner[1], Math.max(z, 0)];
  const area = Math.abs(footprint.reduce((sum, ring) => sum + ring.reduce((s, a, i) => { const b = ring[(i + 1) % ring.length]; return s + (a[0] * b[1] - b[0] * a[1]) / 2; }, 0), 0)) / 1e4;

  const weld = welder();
  const roof = [];
  for (const rings of move(building.Roof)) {
    const flat = rings.map((ring) => ring.map(local));
    const n = newell(flat[0]);
    // Überhänge und senkrechte Splitter gehören nicht zum Dach
    if (Math.abs(n[2]) < 0.02 * Math.hypot(...n) || Math.abs(n[2]) < 200) continue;
    const corners = flat.flat(), holes = [];
    flat.slice(0, -1).reduce((at, ring) => { holes.push(at + ring.length); return at + ring.length; }, 0);
    const indices = corners.map((p) => weld.add(p));
    const cut = earcut(corners.flatMap((p) => [p[0], p[1]]), holes);
    for (let i = 0; i < cut.length; i += 3) {
      const [a, b, c] = [indices[cut[i]], indices[cut[i + 1]], indices[cut[i + 2]]];
      if (a === b || b === c || a === c) continue;
      const [p, q, r] = [a, b, c].map((k) => weld.points[k]);
      const twice = (q[0] - p[0]) * (r[1] - p[1]) - (r[0] - p[0]) * (q[1] - p[1]);
      // Nach oben: Nord × Ost zeigt im Spiel in die Höhe
      if (Math.abs(twice) >= 1) roof.push(twice > 0 ? [a, b, c] : [a, c, b]);
    }
  }
  if (!roof.length) return null;

  const walls = [];
  for (const [outline] of move(building.Wall)) {
    let top = topEdge(outline);
    if (!top) continue;
    const [a, b] = [top[0], top.at(-1)];
    const l = Math.hypot(b[0] - a[0], b[1] - a[1]);
    const middle = [(a[0] + b[0]) / 2, (a[1] + b[1]) / 2], side = [-(b[1] - a[1]) / l, (b[0] - a[0]) / l];
    const left = inside(footprint, middle[0] + side[0] * 12, middle[1] + side[1] * 12);
    const right = inside(footprint, middle[0] - side[0] * 12, middle[1] - side[1] * 12);
    const normal = newell(outline);
    // Von Westen nach Osten schaut eine Wand nach Süden: Außen liegt bei side
    if (left === right ? normal[0] * side[0] + normal[1] * side[1] > 0 : left) top.reverse();
    const chain = [];
    for (const p of top) { const index = weld.add(local(p)); if (chain.at(-1) !== index) chain.push(index); }
    const [s, e] = [weld.points[chain[0]], weld.points[chain.at(-1)]];
    if (chain.length < 2 || chain.length > 255 || Math.hypot(s[0] - e[0], s[1] - e[1]) < 1) continue;
    const kind = left && right ? WALL.inner : WALL.outer;
    const [low, high] = [Math.min(...outline.map((p) => p[2])), Math.max(...outline.map((p) => p[2]))];
    // Stufen im Dach unter einem halben Meter sieht niemand
    if (kind === WALL.outer || high - low > 50) walls.push({ kind, chain });
  }
  if (weld.points.length > 65535 || weld.points.some((p) => p[0] > 65535 || p[1] > 65535 || p[2] > 65535)) return null;
  return {
    id: shortId(building.id), name: building.name, kind: kindOf(building.function), roofType: building.roof, storeys: building.storeys,
    ground, area, footprint, box, corner, points: weld.points, walls, roof, height: Math.max(...weld.points.map((p) => p[2])) / 100,
  };
}

/** Wände, die an ein anderes Haus grenzen, brauchen keine Fenster. */
export function markPartyWalls(houses) {
  const CELL = 5000, cells = new Map();
  const key = (x, y) => `${Math.floor(x / CELL)},${Math.floor(y / CELL)}`;
  for (const house of houses) {
    for (let x = Math.floor(house.box[0] / CELL); x <= Math.floor(house.box[2] / CELL); x++) for (let y = Math.floor(house.box[1] / CELL); y <= Math.floor(house.box[3] / CELL); y++) {
      const at = `${x},${y}`;
      if (!cells.has(at)) cells.set(at, []);
      cells.get(at).push(house);
    }
  }
  let count = 0;
  for (const house of houses) for (const wall of house.walls) {
    if (wall.kind !== WALL.outer) continue;
    const a = house.points[wall.chain[0]], b = house.points[wall.chain.at(-1)], l = Math.hypot(b[0] - a[0], b[1] - a[1]);
    const x = house.corner[0] + (a[0] + b[0]) / 2 - ((b[1] - a[1]) / l) * 40, y = house.corner[1] + (a[1] + b[1]) / 2 + ((b[0] - a[0]) / l) * 40;
    const beside = (cells.get(key(x, y)) ?? []).find((h) => h !== house && x >= h.box[0] && x <= h.box[2] && y >= h.box[1] && y <= h.box[3] && inside(h.footprint, x, y));
    // Neben einem Schuppen bleiben die Fenster
    if (beside && beside.height > Math.min(a[2], b[2]) / 100 * 0.5) { wall.kind = WALL.party; count++; }
  }
  return count;
}

class Writer {
  parts = [];
  put(size, method, value) { const b = Buffer.alloc(size); b[method](value); this.parts.push(b); }
  u8(v) { this.put(1, 'writeUInt8', v); }
  u16(v) { this.put(2, 'writeUInt16LE', v); }
  i16(v) { this.put(2, 'writeInt16LE', v); }
  u32(v) { this.put(4, 'writeUInt32LE', v); }
  i32(v) { this.put(4, 'writeInt32LE', v); }
  f64(v) { this.put(8, 'writeDoubleLE', v); }
  text(v) { let b = Buffer.from(v, 'utf8'); while (b.length > 255) b = Buffer.from((v = v.slice(0, -1)), 'utf8'); this.u8(b.length); this.parts.push(b); }
  done() { return Buffer.concat(this.parts); }
}

const clampByte = (v) => Math.min(255, Math.max(0, Math.round(v) || 0));

function packHouse(house, north, east) {
  const w = new Writer();
  w.text(house.id); w.text(house.name);
  w.u8(house.kind); w.u8(clampByte(house.roofType / 100)); w.u8(clampByte(house.storeys)); w.i16(Math.round(house.ground * 10));
  w.i32(house.corner[0] - north); w.i32(house.corner[1] - east);
  w.u16(house.points.length);
  for (const point of house.points) for (const v of point) w.u16(v);
  w.u16(house.walls.length);
  for (const { kind, chain } of house.walls) { w.u8(kind); w.u8(chain.length); for (const index of chain) w.u16(index); }
  w.u16(house.roof.length);
  for (const triangle of house.roof) for (const index of triangle) w.u16(index);
  return w.done();
}

/** Alle Häuser als Datei. Jedes steht in der Kachel, in der seine Mitte liegt. */
export function packCity(houses, { equator, note }) {
  const tiles = new Map();
  for (const house of houses) {
    const at = [0, 1].map((k) => Math.floor((house.box[k] + house.box[k + 2]) / 2 / TILE));
    const key = at.join(',');
    if (!tiles.has(key)) tiles.set(key, { at, houses: [] });
    tiles.get(key).houses.push(house);
  }
  const list = [...tiles.values()].sort((a, b) => a.at[0] - b.at[0] || a.at[1] - b.at[1]);
  const text = Buffer.from(note, 'utf8');
  const head = new Writer();
  head.parts.push(Buffer.from('BCSC', 'ascii'));
  head.u32(VERSION); head.f64(equator); head.f64(TILE); head.u32(list.length); head.u32(text.length); head.parts.push(text);
  let offset = 4 + 4 + 8 + 8 + 4 + 4 + text.length + list.length * 24;
  const blobs = [];
  for (const { at, houses: own } of list) {
    own.sort((a, b) => (a.id < b.id ? -1 : a.id > b.id ? 1 : 0));
    const raw = Buffer.concat(own.map((h) => packHouse(h, at[0] * TILE, at[1] * TILE)));
    const packed = deflateSync(raw, { level: 9 });
    head.i32(at[0]); head.i32(at[1]); head.u32(offset); head.u32(packed.length); head.u32(raw.length); head.u32(own.length);
    offset += packed.length;
    blobs.push(packed);
  }
  return Buffer.concat([head.done(), ...blobs]);
}
