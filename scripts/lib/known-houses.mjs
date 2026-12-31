/**
 * Bekannte echte Gebäude aus Resources/cities/*.bcscity für das Gebäude-Studio: je Haus ein Rohbau zum Ansehen und dieselbe Vorlage
 * für Blender, die im Spiel bcs.Towns.Template schreibt (BcsLivingOwnHouses.cpp).
 */
import { inflateSync } from 'node:zlib';
import { cross, KIND, Mesh, sub } from '../living-world/mesh.mjs';
import { moduleFile } from './builtin-kits.mjs';

/** So lang ist der Äquator der Spielwelt in cm. Die echte Karte ist kürzer, Grundrisse werden entsprechend größer, Höhen nicht. */
const WORLD_WIDTH = 4e9;
/** RealKindName im Spiel. */
const KINDS = ['Home', 'Shop', 'Warehouse', 'Office', 'Church', 'Small', 'Tower', 'Roof'];
const WALL = { outer: 0, inner: 1, glass: 3 };
/** Dachform 1000 aus den amtlichen Daten, geteilt durch 100. */
const FLAT = 10;

class Reader {
  constructor(data) { this.data = data; this.at = 0; }
  take(size, method) { const value = this.data[method](this.at); this.at += size; return value; }
  u8() { return this.take(1, 'readUInt8'); }
  u16() { return this.take(2, 'readUInt16LE'); }
  i16() { return this.take(2, 'readInt16LE'); }
  u32() { return this.take(4, 'readUInt32LE'); }
  i32() { return this.take(4, 'readInt32LE'); }
  f64() { return this.take(8, 'readDoubleLE'); }
  text(size = this.u8()) { this.at += size; return this.data.toString('utf8', this.at - size, this.at); }
  many(count, read) { return Array.from({ length: count }, () => read()); }
}

/** Das Gegenstück zu packCity: nur die Häuser mit diesen Kennungen. Punkte in cm nach Norden, Osten, oben. */
export function readCity(file, ids) {
  const head = new Reader(file);
  if (head.text(4) !== 'BCSC' || head.u32() !== 1) throw new Error('Unbekanntes Format der Stadt');
  const [equator, tile, count] = [head.f64(), head.f64(), head.u32()];
  const note = head.text(head.u32());
  const wanted = new Set(ids);
  const houses = [];
  for (let index = 0; index < count && wanted.size; index++) {
    const [north, east, offset, packed, , amount] = [head.i32(), head.i32(), head.u32(), head.u32(), head.u32(), head.u32()];
    const raw = new Reader(inflateSync(file.subarray(offset, offset + packed)));
    for (let number = 0; number < amount; number++) {
      const house = { id: raw.text(), name: raw.text(), kind: raw.u8(), roofType: raw.u8(), storeys: raw.u8(), ground: raw.i16() };
      const corner = [north * tile + raw.i32(), east * tile + raw.i32()];
      const triple = () => [raw.u16(), raw.u16(), raw.u16()];
      house.points = raw.many(raw.u16(), triple).map(([x, y, z]) => [corner[0] + x, corner[1] + y, z]);
      house.walls = raw.many(raw.u16(), () => ({ kind: raw.u8(), top: raw.many(raw.u8(), () => raw.u16()) }));
      house.roof = raw.many(raw.u16(), triple);
      if (wanted.delete(house.id)) houses.push(house);
    }
  }
  return { equator, note, houses };
}

/** Grad, in die die längste Außenwand schaut. */
function frontOf({ points, walls }) {
  let [longest, yaw] = [0, 0];
  for (const { kind, top } of walls) {
    const [a, b] = [points[top[0]], points[top.at(-1)]];
    const long = Math.hypot(b[0] - a[0], b[1] - a[1]);
    if (kind === WALL.outer && long > longest) [longest, yaw] = [long, (Math.atan2(b[0] - a[0], a[1] - b[1]) * 180) / Math.PI];
  }
  return yaw;
}

/** Wie WriteTemplate im Spiel: Meter in der Größe der Spielwelt um die Mitte des Hauses. */
export function templateOf(house, equator) {
  const stretch = WORLD_WIDTH / equator;
  const middle = [0, 1].map((axis) => { const all = house.points.map((point) => point[axis]); return (Math.min(...all) + Math.max(...all)) / 2; });
  const round = (value) => Math.round(value * 1000) / 1000;
  return {
    format: 1, building: house.id, name: house.name, kind: KINDS[house.kind] ?? '',
    latitude: Math.round((2 * Math.atan(Math.exp((middle[0] * 2 * Math.PI) / equator)) - Math.PI / 2) * (180 / Math.PI) * 1e7) / 1e7,
    longitude: Math.round((middle[1] / equator) * 360 * 1e7) / 1e7,
    floors: house.storeys, yaw: round(frontOf(house)),
    points: house.points.map(([x, y, z]) => [round(((x - middle[0]) * stretch) / 100), round(((y - middle[1]) * stretch) / 100), round(z / 100)]),
    walls: house.walls, roof: house.roof,
  };
}

/** Mauern und Dach, die längste Wand schaut nach +X wie bei jedem Modul. */
export function shellOf(template, flat) {
  const turn = (template.yaw * Math.PI) / 180;
  const points = template.points.map(([x, y, z]) => [(x * Math.cos(turn) + y * Math.sin(turn)) * 100, (y * Math.cos(turn) - x * Math.sin(turn)) * 100, z * 100]);
  const mesh = new Mesh();
  for (const { kind, top } of template.walls) {
    for (let index = 0; index + 1 < top.length; index++) {
      const [a, b] = [points[top[index]], points[top[index + 1]]];
      if (Math.hypot(b[0] - a[0], b[1] - a[1]) < 0.5) continue;
      mesh.quad([[b[0], b[1], 0], [a[0], a[1], 0], a, b], { kind: kind === WALL.glass ? KIND.curtain : KIND.plaster, normal: outside(a, b) });
    }
  }
  for (const corners of template.roof) {
    let [a, b, c] = corners.map((index) => points[index]);
    let normal = cross(sub(b, a), sub(c, a));
    if (normal[2] < 0) { [b, c] = [c, b]; normal = normal.map((value) => -value); }
    const size = Math.hypot(...normal);
    if (size < 1) continue;
    const kind = flat ? KIND.flat : KIND.tile;
    mesh.triangle(...[a, b, c].map((p) => mesh.vertex(p, normal.map((value) => value / size), [p[1] / 100, -p[0] / 100], kind)));
  }
  return mesh;
}

function outside(a, b) {
  const long = Math.hypot(b[0] - a[0], b[1] - a[1]);
  return [(a[1] - b[1]) / long, (b[0] - a[0]) / long, 0];
}

/** Dateien wie bei einer Übergabe aus Blender, dazu template.json. `list`: hamburg.json, `file`: hamburg.bcscity. */
export function knownHouses(list, file) {
  const { equator, note, houses } = readCity(file, list.houses.map(([id]) => id));
  return list.houses.flatMap(([id, , , name]) => {
    const house = houses.find((found) => found.id === id);
    if (!house) return [];
    const template = templateOf({ ...house, name: name || house.name }, equator);
    const mesh = `SM_${id}`;
    const text = { format: 1, building: id, name: template.name, latitude: template.latitude, longitude: template.longitude, yaw: template.yaw, others: [], modules: [mesh], materials: [], source: note };
    return [
      { path: `Houses/${id}/house.json`, content: `${JSON.stringify(text)}\n` },
      { path: `Houses/${id}/template.json`, content: `${JSON.stringify(template)}\n` },
      { path: `Houses/${id}/modules.bin`, content: moduleFile([{ name: mesh, mesh: shellOf(template, house.roofType === FLAT), material: 'Building' }]) },
    ];
  });
}
