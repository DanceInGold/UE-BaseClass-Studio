/**
 * Die eingebauten Teile des Spiels als Bausätze für das Blender-Plugin, je Region einer. Gleiche Dateien wie bei einer Übergabe aus
 * Blender (blender/bcs_building_kit/export.py), damit library.py beide auf demselben Weg öffnet.
 */
import { STYLE_FLAT, STYLE_HEIGHT, buildings } from '../living-world/buildings.mjs';
import { writeMeshes } from '../living-world/mesh.mjs';
import { QUAY_HEIGHT, QUAY_WIDTH, quays } from '../living-world/quays.mjs';

/** Namen der Bausätze: so heißen sie im Spiel, wenn sie geändert zurückkommen. Nur Buchstaben, Ziffern und _. */
const NAMES = { North: 'Nordeuropa', British: 'England', Med: 'Mittelmeer', Nordic: 'Skandinavien', Asia: 'Ostasien', Orient: 'Orient', Tropic: 'Tropen', America: 'Amerika', Modern: 'Modern' };
/** Dazu die Teile, die in jeder Region gleich sind, mit der Gebäudeart, für die sie stehen. */
const SETS = { Works: ['Fabrik', 'Factory'], Hall: ['Halle', 'Hall'], Flats: ['Wohnblock', 'Flats'] };

/** Kein Haus, sondern die Mauer am Ufer. */
const QUAY = 'Quay';

export function builtinKits() {
  const all = [...buildings(), ...quays()];
  return [...Object.entries(NAMES), ...Object.entries(SETS), [QUAY, 'Kaimauer']].flatMap(([region, known]) => {
    const [name, kind] = [known].flat();
    const prefix = `SM_LW_${region}_`;
    const parts = all.filter((part) => part.name.startsWith(prefix)).map((part) => ({ ...part, name: `${part.name.slice(prefix.length)}_A` }));
    // Eigene Bausätze lesen die Nähte aus der Liste der Abschnitte, hier gibt es je Teil nur einen
    const file = writeMeshes(parts);
    const length = file.readUInt32LE(8);
    const list = JSON.parse(file.toString('utf8', 12, 12 + length));
    for (const mesh of list.meshes) Object.assign(mesh, { material: 'Kit', nanite: true, sections: [{ slot: 'BCS_Surface', triangles: mesh.triangles }] });
    const text = Buffer.from(JSON.stringify(list), 'utf8');
    const size = Buffer.alloc(4);
    size.writeUInt32LE(text.length);
    const quay = region === QUAY;
    const kit = {
      format: 1, name, type: quay ? 'quay' : 'house', width: quay ? QUAY_WIDTH : 300, height: quay ? QUAY_HEIGHT : STYLE_HEIGHT[region], flat: STYLE_FLAT[region] ?? false,
      share: 1, wide: [2, 5], deep: [2, 4], floors: [1, 12], regions: kind || quay ? [] : [region], kinds: kind ? [kind] : [], towns: [], modules: parts.map((part) => part.name), materials: [],
    };
    return [
      { path: `builtin/${region}/kit.json`, content: `${JSON.stringify(kit, null, 1)}\n` },
      { path: `builtin/${region}/modules.bin`, content: new Uint8Array(Buffer.concat([file.subarray(0, 8), size, text, file.subarray(12 + length)])) },
    ];
  });
}
