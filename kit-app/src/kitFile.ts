import type { KitRules, Range } from './layout.js';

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
  return { ...kit, type: kit.type ?? 'house', regions: kit.regions ?? [], kinds: kit.kinds ?? [], towns: kit.towns ?? [], modules: kit.modules ?? [], materials: kit.materials ?? [], paint: kit.paint ?? [] };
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
