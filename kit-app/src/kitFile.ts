import type { KitRules, Range } from './layout.js';
import { RULES, SLOT, slotOf, type Floor } from './rules.js';

/** Ein eigenes Material aus Blender (export.describe_material). */
export interface OwnMaterial {
  name: string;
  color: number[];
  roughness: number;
  metallic: number;
  emission: number[];
  textures: Partial<Record<'color' | 'roughness' | 'metallic' | 'normal' | 'emission', string>>;
}
/** Ein eigenes Material auf einem Teil, siehe paint.ts. */
export interface PaintUse {
  /** Leer: alle Module. */
  module: string;
  /** Material aus Blender oder `BCS_Surface:<Nummer der Oberfläche>`. */
  slot: string;
  /** Leer: wie in Blender. */
  material: string;
}
/** kit.json, wie Blender sie schreibt und Unreal sie liest. */
export interface KitText extends KitRules {
  format: number;
  name: string;
  towns: string[];
  materials: OwnMaterial[];
  paint: PaintUse[];
}
/** house.json: ein eigenes Modell statt eines echten Hauses. */
export interface OwnHouseText {
  format: number;
  building: string;
  name: string;
  modules: string[];
  materials: OwnMaterial[];
  /** Nur bei bekannten Gebäuden: woher ihre Form kommt. */
  source?: string;
  paint?: PaintUse[];
}
/** Ein gemerktes Gebäude aus einem Bausatz. */
export interface Variant {
  id: string;
  name: string;
  wide: number;
  deep: number;
  floors: number;
  kind: string;
  seed: number;
}

export const SURFACE_SLOT = 'BCS_Surface';

export interface Section {
  slot: string;
  /** Name des Teils, etwa Fensterrahmen. Nur an Oberflächen des Spiels, eigene Materialien heißen schon für sich. */
  part?: string;
  triangles: number;
}
/** Ein Modul aus modules.bin. Je Ecke 12 Zahlen: Ort, Normale, UV, Art der Oberfläche, Gewicht, Zufall, Schattierung. */
export interface ModuleMesh {
  name: string;
  corners: Float32Array;
  indices: Uint32Array;
  sections: Section[];
}

export function parseModules(data: ArrayBuffer): ModuleMesh[] {
  const broken = () => new Error('modules.bin ist beschädigt.');
  if (data.byteLength < 12 || new TextDecoder().decode(new Uint8Array(data, 0, 8)) !== 'BCSLW001') throw broken();
  const length = new DataView(data).getUint32(8, true);
  if (12 + length > data.byteLength) throw broken();
  const list = JSON.parse(new TextDecoder().decode(new Uint8Array(data, 12, length))) as { meshes: { name: string; vertices: number; triangles: number; offset: number; sections: Section[] }[] };
  return list.meshes.map(({ name, vertices, triangles, offset, sections }) => {
    const start = 12 + length + offset;
    const middle = start + vertices * 48;
    const end = middle + triangles * 12;
    if (end > data.byteLength) throw broken();
    // Kopien, weil der Anfang nicht auf 4 Bytes ausgerichtet ist
    return { name, corners: new Float32Array(data.slice(start, middle)), indices: new Uint32Array(data.slice(middle, end)), sections };
  });
}

const RANGES = ['wide', 'deep', 'floors'] as const;

export function parseKit(text: string): KitText {
  const kit = JSON.parse(text) as KitText;
  for (const key of RANGES) kit[key] = [...(kit[key] ?? [1, 1])] as Range;
  return { ...kit, type: kit.type ?? 'house', regions: kit.regions ?? [], kinds: kit.kinds ?? [], towns: kit.towns ?? [], modules: kit.modules ?? [], materials: kit.materials ?? [], paint: kit.paint ?? [], verge: kit.verge ?? 1, step: kit.step ?? 0, step_houses: kit.step_houses ?? 5 };
}

/** Wie clean_name in Blender: Unreal und das Spiel benennen Dateien danach. */
export function cleanName(name: string): string {
  const plain: Record<string, string> = { ä: 'ae', ö: 'oe', ü: 'ue', Ä: 'Ae', Ö: 'Oe', Ü: 'Ue', ß: 'ss' };
  const given = /^(houses|templates|materials)$/i.test(name) ? `${name}_Bausatz` : name;
  return given.replace(/[äöüÄÖÜß]/g, (c) => plain[c]!).replace(/[^A-Za-z0-9_]+/g, '_').replace(/^_+|_+$/g, '').slice(0, 40) || 'Bausatz';
}

/** Freier Name in der Bibliothek: Speicher, Speicher_2, Speicher_3. Groß und klein sind unter Windows und macOS dasselbe. */
export function freeName(name: string, taken: Iterable<string>): string {
  const used = new Set([...taken].map((known) => known.toLowerCase()));
  const base = cleanName(name).replace(/_\d+$/, '');
  let found = cleanName(name);
  for (let number = 2; used.has(found.toLowerCase()); number++) found = `${base}_${number}`;
  return found;
}

// ---- Module in der App löschen und verdoppeln. Die Einträge samt Abschnitten bleiben, wie Blender sie geschrieben hat

/** Ein Bausatz mit seinen Modulen, so wie er auf der Platte liegt. */
export interface KitFiles {
  text: KitText;
  modules: ArrayBuffer;
}
interface Packed {
  entry: { name: string; vertices: number; triangles: number; offset: number; sections: Section[] };
  block: Uint8Array;
}

function unpack(data: ArrayBuffer): { head: Record<string, unknown>; list: Packed[] } {
  // Prüft auch, ob die Datei ganz ist
  parseModules(data);
  const length = new DataView(data).getUint32(8, true);
  const { meshes, ...head } = JSON.parse(new TextDecoder().decode(new Uint8Array(data, 12, length))) as { meshes: Packed['entry'][] };
  return { head, list: meshes.map((entry) => ({ entry, block: new Uint8Array(data, 12 + length + entry.offset, entry.vertices * 48 + entry.triangles * 12) })) };
}

function pack(head: Record<string, unknown>, list: Packed[]): ArrayBuffer {
  let offset = 0;
  const meshes = list.map(({ entry, block }) => {
    const placed = { ...entry, offset };
    offset += block.length;
    return placed;
  });
  const text = new TextEncoder().encode(JSON.stringify({ ...head, meshes }));
  const out = new Uint8Array(12 + text.length + offset);
  out.set(new TextEncoder().encode('BCSLW001'));
  new DataView(out.buffer).setUint32(8, text.length, true);
  out.set(text, 12);
  list.forEach(({ block }, index) => out.set(block, 12 + text.length + meshes[index]!.offset));
  return out.buffer;
}

export function removeModules({ text, modules }: KitFiles, names: string[]): KitFiles {
  const { head, list } = unpack(modules);
  const stays = (name: string) => !names.includes(name);
  return { text: { ...text, modules: text.modules.filter(stays), paint: text.paint.filter((use) => stays(use.module)) }, modules: pack(head, list.filter(({ entry }) => stays(entry.name))) };
}

function addModules({ text, modules }: KitFiles, added: { like: string; packed: Packed }[]): KitFiles {
  const { head, list } = unpack(modules);
  const fresh = added.filter(({ packed }) => !text.modules.includes(packed.entry.name));
  const paint = fresh.flatMap(({ like, packed }) => text.paint.filter((use) => use.module === like).map((use) => ({ ...use, module: packed.entry.name })));
  return { text: { ...text, modules: [...text.modules, ...fresh.map(({ packed }) => packed.entry.name)], paint: [...text.paint, ...paint] }, modules: pack(head, [...list, ...fresh.map(({ packed }) => packed)]) };
}

export const floorModules = (kit: { modules: string[] }, floor: Floor): string[] => kit.modules.filter((name) => SLOT.get(slotOf(name))?.floor === floor);

/** Gibt einem Geschoss eigene Module. Sie fangen als Kopien der gewöhnlichen an und tragen dieselben Materialien. */
export function ownFloor(files: KitFiles, floor: Floor): KitFiles {
  const { list } = unpack(files.modules);
  const slots = RULES.slots.filter((slot) => slot.floor === floor && !files.text.modules.some((name) => slotOf(name) === slot.id));
  return addModules(files, slots.flatMap((slot) => list.filter(({ entry }) => slotOf(entry.name) === slot.like).map(({ entry, block }) => ({ like: entry.name, packed: { entry: { ...entry, name: entry.name.replace(slot.like!, slot.id) }, block } }))));
}

/** So weit ragt das Dach über die Wand, wenn die App den Giebel selbst verlängert, in cm. */
const OVERHANG = 50;

function bounds(block: Uint8Array, corners: number): number[] {
  const view = new DataView(block.buffer, block.byteOffset, block.byteLength);
  const box = [Infinity, Infinity, Infinity, -Infinity, -Infinity, -Infinity];
  for (let corner = 0; corner < corners; corner++) {
    for (let axis = 0; axis < 3; axis++) {
      const value = view.getFloat32(corner * 48 + axis * 4, true);
      box[axis] = Math.min(box[axis]!, value);
      box[axis + 3] = Math.max(box[axis + 3]!, value);
    }
  }
  return box;
}

/**
 * Giebel mit Überstand zu allen Giebeln, die noch keinen haben. Ist ein Giebel noch der eingebaute, kommt auch sein Gegenstück aus
 * `builtin`. Sonst wird er über die Wand hinaus verlängert. `short` nennt Giebel, an denen es dafür nichts zu verlängern gab.
 */
export function addOverhangs(files: KitFiles, builtin: ArrayBuffer[]): KitFiles & { short: string[] } {
  const known = builtin.flatMap((data) => {
    const { list } = unpack(data);
    return list.flatMap((packed) => {
      const open = list.find(({ entry }) => entry.name === packed.entry.name.replace('RoofEnd', 'RoofEndOpen'));
      return /^RoofEnd\d/.test(packed.entry.name) && open ? [{ slot: slotOf(packed.entry.name), box: bounds(packed.block, packed.entry.vertices), open }] : [];
    });
  });
  const short: string[] = [];
  const added = unpack(files.modules).list.filter(({ entry }) => /^RoofEnd\d/.test(entry.name) && !files.text.modules.some((name) => slotOf(name) === slotOf(entry.name).replace('RoofEnd', 'RoofEndOpen'))).map(({ entry, block }) => {
    const name = entry.name.replace('RoofEnd', 'RoofEndOpen');
    const box = bounds(block, entry.vertices);
    const same = known.find((one) => one.slot === slotOf(entry.name) && one.box.every((value, axis) => Math.abs(value - box[axis]!) < 1));
    if (same) return { like: entry.name, packed: { entry: { ...same.open.entry, name }, block: same.open.block } };
    const copy = block.slice();
    const out = box[4]!;
    if (out < 3) short.push(entry.name);
    else if (out < OVERHANG) {
      const view = new DataView(copy.buffer);
      for (let corner = 0; corner < entry.vertices; corner++) {
        const y = view.getFloat32(corner * 48 + 4, true);
        if (y > 0) view.setFloat32(corner * 48 + 4, (y * OVERHANG) / out, true);
      }
    }
    return { like: entry.name, packed: { entry: { ...entry, name }, block: copy } };
  });
  return { ...addModules(files, added), short };
}
