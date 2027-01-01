/**
 * Die eingebauten Teile des Spiels als Bausätze für das Blender-Plugin, je Region einer. Gleiche Dateien wie bei einer Übergabe aus
 * Blender (blender/bcs_building_kit/export.py), damit library.py beide auf demselben Weg öffnet.
 */
import { STYLE_FLAT, STYLE_HEIGHT, buildings } from '../living-world/buildings.mjs';
import { harbor } from '../living-world/harbor.mjs';
import { writeMeshes } from '../living-world/mesh.mjs';
import { QUAY_HEIGHT, QUAY_WIDTH, quays } from '../living-world/quays.mjs';

/** Namen der Bausätze: so heißen sie im Spiel, wenn sie geändert zurückkommen. Nur Buchstaben, Ziffern und _. */
const NAMES = { North: 'Nordeuropa', British: 'England', Med: 'Mittelmeer', Nordic: 'Skandinavien', Asia: 'Ostasien', Orient: 'Orient', Tropic: 'Tropen', America: 'Amerika', Modern: 'Modern' };
/** Dazu die Teile, die in jeder Region gleich sind, mit der Gebäudeart, für die sie stehen. */
const SETS = { Works: ['Fabrik', 'Factory'], Hall: ['Halle', 'Hall'], Flats: ['Wohnblock', 'Flats'] };

/** Kein Haus, sondern die Mauer am Ufer. */
const QUAY = 'Quay';

/** Ganze Bauwerke, die das Spiel einzeln aufstellt. Ordner: [Name, Modelle ohne SM_LW_]. Die Plätze dazu stehen in rules.json. */
const STRUCTURES = {
  Harbour: ['Hafen', ['Quay', 'Pier', 'CraneBig', 'CraneSmall', 'Containers_A', 'Containers_B', 'Containers_C', 'Warehouse', 'Tank', 'Silo', 'Lamp']],
  LandmarkNorth: ['Kirche_Nordeuropa', ['Landmark_North']],
  LandmarkBritish: ['Kirche_England', ['Landmark_British']],
  LandmarkMed: ['Kirche_Mittelmeer', ['Landmark_Med']],
  LandmarkNordic: ['Kirche_Skandinavien', ['Landmark_Nordic']],
  LandmarkAsia: ['Pagode_Ostasien', ['Landmark_Asia']],
  LandmarkOrient: ['Kuppelbau_Orient', ['Landmark_Orient']],
  LandmarkTropic: ['Kirche_Tropen', ['Landmark_Tropic']],
  LandmarkAmerica: ['Kirche_Amerika', ['Landmark_America']],
  TowerGlass: ['Hochhaus_Glas', ['TowerGlass', 'TowerGlassTop']],
  TowerOffice: ['Hochhaus_Buero', ['TowerOffice', 'TowerOfficeTop']],
  TowerFlats: ['Hochhaus_Wohnen', ['TowerFlats', 'TowerFlatsTop']],
  Boats: ['Boote_und_Boje', ['FishingBoat', 'Yacht', 'Junk', 'Buoy']],
};
/** Containers_B bleibt eine Variante, Landmark_North ist der Platz LandmarkNorth. */
const moduleOf = (model) => (model.startsWith('Containers_') ? model : `${model.replace('Landmark_', 'Landmark')}_A`);

export function builtinKits() {
  const all = [...buildings(), ...quays()];
  const models = new Map([...buildings(), ...harbor()].map((part) => [part.name, part]));
  const structures = Object.entries(STRUCTURES).flatMap(([folder, [name, names]]) => {
    const parts = names.map((model) => ({ ...models.get(`SM_LW_${model}`), name: moduleOf(model) }));
    return files(folder, parts, { name, type: 'structure', width: 300, height: 300, flat: false, regions: [], kinds: [] });
  });
  return [...[...Object.entries(NAMES), ...Object.entries(SETS), [QUAY, 'Kaimauer']].flatMap(([region, known]) => {
    const [name, kind] = [known].flat();
    const prefix = `SM_LW_${region}_`;
    const parts = all.filter((part) => part.name.startsWith(prefix)).map((part) => ({ ...part, name: `${part.name.slice(prefix.length)}_A` }));
    const quay = region === QUAY;
    return files(region, parts, {
      name, type: quay ? 'quay' : 'house', width: quay ? QUAY_WIDTH : 300, height: quay ? QUAY_HEIGHT : STYLE_HEIGHT[region], flat: STYLE_FLAT[region] ?? false, regions: kind || quay ? [] : [region], kinds: kind ? [kind] : [],
    });
  }), ...structures];
}

function files(folder, parts, settings) {
  const { name, type, width, height, flat, regions, kinds } = settings;
  const kit = { format: 1, name, type, width, height, flat, share: 1, wide: [2, 5], deep: [2, 4], floors: [1, 12], regions, kinds, towns: [], modules: parts.map((part) => part.name), materials: [] };
  return [
    { path: `builtin/${folder}/kit.json`, content: `${JSON.stringify(kit, null, 1)}\n` },
    { path: `builtin/${folder}/modules.bin`, content: moduleFile(parts) },
  ];
}

/** Dreiecke nach Teil sortiert, innerhalb eines Teils in der alten Reihenfolge. */
function sorted({ indices, parts }) {
  const groups = new Map([['', []]]);
  parts.forEach((part, index) => {
    if (!groups.has(part)) groups.set(part, []);
    groups.get(part).push(indices[index * 3], indices[index * 3 + 1], indices[index * 3 + 2]);
  });
  const used = [...groups].filter(([, list]) => list.length);
  return { indices: used.flatMap(([, list]) => list), sections: used.map(([part, list]) => ({ slot: 'BCS_Surface', ...(part && { part }), triangles: list.length / 3 })) };
}

/** Wie export.py sie schreibt: alle Teile mit Abschnitten für die Oberflächen des Spiels, je benanntem Teil einer. */
export function moduleFile(parts) {
  const order = new Map(parts.map(({ name, mesh }) => [name, sorted(mesh)]));
  const file = writeMeshes(parts.map((part) => ({ ...part, mesh: Object.assign(Object.create(part.mesh), { indices: order.get(part.name).indices }) })));
  const length = file.readUInt32LE(8);
  const list = JSON.parse(file.toString('utf8', 12, 12 + length));
  for (const mesh of list.meshes) Object.assign(mesh, { material: 'Kit', nanite: true, sections: order.get(mesh.name).sections });
  const text = Buffer.from(JSON.stringify(list), 'utf8');
  const size = Buffer.alloc(4);
  size.writeUInt32LE(text.length);
  return new Uint8Array(Buffer.concat([file.subarray(0, 8), size, text, file.subarray(12 + length)]));
}
