/**
 * Eigene Materialien aus drei Bildern, wie Substance Painter sie für Unreal exportiert, und welche Teile sie tragen.
 * Dieselben Regeln stehen für Unreal in plugin/BcsLivingWorld/Content/Python/bcs_living_world/paint.py, `pnpm test` vergleicht beide.
 */
import type { Entry } from './backend.js';
import { cleanName, SURFACE_SLOT, type ModuleMesh, type PaintUse, type Section } from './kitFile.js';
import { RULES } from './rules.js';

export type Channel = 'color' | 'normal' | 'orm';
/** material.json */
export interface MaterialText {
  format: number;
  name: string;
  /** Färbt die BaseColor ein, weiß lässt sie, wie sie ist. */
  tint: string;
  brightness: number;
  /** So viele Meter deckt das Bild auf Oberflächen des Spiels ab. Module mit eigenen UVs behalten ihre. */
  size: number;
  textures: Partial<Record<Channel, string>>;
}

export const CHANNELS: { id: Channel; label: string; names: string[] }[] = [
  { id: 'color', label: 'BaseColor', names: ['basecolor', 'basecolour', 'albedo', 'diffuse', 'color'] },
  { id: 'normal', label: 'Normal', names: ['normal', 'normaldirectx', 'normaldx'] },
  { id: 'orm', label: 'OcclusionRoughnessMetallic', names: ['occlusionroughnessmetallic', 'orm', 'arm'] },
];

export const PAINT_PREFIX = 'Paint_';
export const MATERIAL_ID = 'Materials/';
export const newMaterial = (name: string): MaterialText => ({ format: 1, name, tint: '#ffffff', brightness: 1, size: 2, textures: {} });
export const parseMaterial = (text: string): MaterialText => ({ ...newMaterial(''), ...(JSON.parse(text) as MaterialText) });
export const materialName = (id: string): string => id.slice(MATERIAL_ID.length);

// ---- Dateien erkennen

/** `Mk45_Barrel_BaseColor.png` → Material `Mk45_Barrel`, Kanal `color`. Null, wenn die Endung keiner der drei Arten entspricht. */
export function readFileName(file: string): { material: string; channel: Channel } | null {
  const plain = file.replace(/\.[^.]+$/, '');
  for (const { id, names } of CHANNELS) {
    for (const name of names) {
      // Auch Base_Color und Occlusion-Roughness-Metallic
      const found = plain.match(new RegExp(`^(.*?)[\\s_.-]+${[...name].join('[\\s_.-]?')}$`, 'i'));
      if (found?.[1]) return { material: found[1], channel: id };
    }
  }
  return null;
}

/** Sortiert Dateien nach Material. Was nicht zu erkennen ist, steht in `unknown`. */
export function groupFiles<T extends { name: string }>(files: T[]): { sets: Map<string, Partial<Record<Channel, T>>>; unknown: string[] } {
  const sets = new Map<string, Partial<Record<Channel, T>>>();
  const unknown: string[] = [];
  for (const file of files) {
    const read = /\.png$/i.test(file.name) ? readFileName(file.name) : null;
    if (!read) {
      unknown.push(file.name);
      continue;
    }
    const name = cleanName(read.material);
    sets.set(name, { ...sets.get(name), [read.channel]: file });
  }
  return { sets, unknown };
}

// ---- Wer was trägt

/** Name des Materials für ein Teil, '' für das Aussehen aus Blender. Das einzelne Modul zählt mehr als das ganze Gebäude. */
export function chosen(uses: PaintUse[], module: string, slot: string): string {
  return (uses.find((use) => use.module === module && use.slot === slot) ?? uses.find((use) => !use.module && use.slot === slot))?.material ?? '';
}

/** `material` null nimmt den Eintrag weg: Das Modul richtet sich dann nach dem Gebäude, das Gebäude nach Blender. */
export function choose(uses: PaintUse[], module: string, slot: string, material: string | null): PaintUse[] {
  const rest = uses.filter((use) => use.module !== module || use.slot !== slot);
  return material === null ? rest : [...rest, { module, slot, material }];
}

export const usesOf = (entry: Entry): PaintUse[] => (entry.kind === 'material' ? [] : (JSON.parse(entry.text) as { paint?: PaintUse[] }).paint ?? []);

const LABELS = new Map(RULES.surfaces.map((surface) => [String(surface.kind), surface.label]));
/** `BCS_Surface:22:Fensterrahmen` → Fensterrahmen, dazu die Oberfläche „Weiß gestrichen“. Ohne Teil heißt es wie die Oberfläche. */
export function describeSlot(slot: string): { label: string; surface: string } {
  if (!slot.startsWith(SURFACE_SLOT)) return { label: slot.replace(/^M_/, ''), surface: '' };
  const [, kind = '', ...part] = slot.split(':');
  const surface = LABELS.get(kind) ?? `Oberfläche ${kind}`;
  return part.length ? { label: part.join(':'), surface } : { label: surface, surface: '' };
}

const slotAt = (mesh: ModuleMesh, { slot, part }: Section, corner: number) => (slot === SURFACE_SLOT ? `${SURFACE_SLOT}:${Math.round(mesh.corners[corner * 12 + 8]!)}${part ? `:${part}` : ''}` : slot);

/** Oberflächen eines Moduls, die größte Fläche zuerst. */
export function slotsOf(mesh: ModuleMesh): string[] {
  const areas = new Map<string, number>();
  let at = 0;
  for (const section of mesh.sections) {
    for (let i = 0; i < section.triangles; i++, at += 3) {
      const [a, b, c] = [0, 1, 2].map((k) => mesh.corners.subarray(mesh.indices[at + k]! * 12, mesh.indices[at + k]! * 12 + 3)) as [Float32Array, Float32Array, Float32Array];
      const [e, f] = [[0, 1, 2].map((k) => b[k]! - a[k]!), [0, 1, 2].map((k) => c[k]! - a[k]!)] as [number[], number[]];
      const area = Math.hypot(e[1]! * f[2]! - e[2]! * f[1]!, e[2]! * f[0]! - e[0]! * f[2]!, e[0]! * f[1]! - e[1]! * f[0]!);
      const slot = slotAt(mesh, section, mesh.indices[at]!);
      areas.set(slot, (areas.get(slot) ?? 0) + area);
    }
  }
  return [...areas].sort((x, y) => y[1] - x[1]).map(([slot]) => slot);
}

/** Diese Oberflächen tragen ein Bild von Rand zu Rand, alle anderen zählen in Metern. */
const FILL = new Set(RULES.surfaces.filter((surface) => surface.fill).map((surface) => surface.kind));

/** Wirkt „Ein Bild deckt“ auf diesem Teil? Nur, wo das Spiel in Metern zählt. */
export const inMetres = (slot: string): boolean => slot.startsWith(SURFACE_SLOT) && !FILL.has(Number(slot.split(':')[1]));

/** Muss ein Bild gedreht werden, damit es auf diesem Dreieck aufrecht und nicht gespiegelt steht? */
function turned(corners: Float32Array, one: number, two: number, three: number): [boolean, boolean] {
  const [a, b, c] = [one * 12, two * 12, three * 12];
  const [e, f] = [[0, 1, 2].map((i) => corners[b + i]! - corners[a + i]!), [0, 1, 2].map((i) => corners[c + i]! - corners[a + i]!)] as [number[], number[]];
  const [eu, ev, fu, fv] = [corners[b + 6]! - corners[a + 6]!, corners[b + 7]! - corners[a + 7]!, corners[c + 6]! - corners[a + 6]!, corners[c + 7]! - corners[a + 7]!];
  const det = eu * fv - fu * ev;
  if (Math.abs(det) < 1e-9) return [false, false];
  const along = [0, 1, 2].map((i) => (e[i]! * fv - f[i]! * ev) / det) as [number, number, number];
  const down = [0, 1, 2].map((i) => (f[i]! * eu - e[i]! * fu) / det) as [number, number, number];
  const turnV = down[2] > 0.05 * Math.sqrt(down[0] ** 2 + down[1] ** 2 + down[2] ** 2);
  const side = (along[1] * down[2] - along[2] * down[1]) * corners[a + 3]! + (along[2] * down[0] - along[0] * down[2]) * corners[a + 4]! + (along[0] * down[1] - along[1] * down[0]) * corners[a + 5]!;
  return [side > 0 === turnV, turnV];
}

/** Dieselben Module, sortiert nach den Materialien, die sie jetzt tragen. Teile mit demselben Material werden ein Abschnitt. */
export function applyPaint(meshes: ModuleMesh[], uses: PaintUse[]): ModuleMesh[] {
  return meshes.map((mesh) => {
    if (!uses.length && !mesh.sections.some((section) => section.part)) return mesh;
    const corners = mesh.corners.slice();
    const groups = new Map<string, number[]>();
    const done = new Set<number>();
    let at = 0;
    for (const section of mesh.sections) {
      const surface = section.slot === SURFACE_SLOT;
      for (let i = 0; i < section.triangles; i++, at += 3) {
        const triangle = [mesh.indices[at]!, mesh.indices[at + 1]!, mesh.indices[at + 2]!] as const;
        const material = chosen(uses, mesh.name, slotAt(mesh, section, triangle[0]));
        const slot = material ? PAINT_PREFIX + material : section.slot;
        if (!groups.has(slot)) groups.set(slot, []);
        groups.get(slot)!.push(...triangle);
        if (!material) continue;
        const metres = surface && !FILL.has(Math.round(mesh.corners[triangle[0] * 12 + 8]!));
        // Aus den alten Ecken: Die neuen sind im selben Viereck schon halb gedreht
        const turn = surface ? turned(mesh.corners, ...triangle) : [false, false];
        for (const corner of triangle) {
          if (done.has(corner)) continue;
          done.add(corner);
          for (const axis of [0, 1]) if (turn[axis]) corners[corner * 12 + 6 + axis] = 1 - corners[corner * 12 + 6 + axis]!;
          corners[corner * 12 + 8] = metres ? 1 : 0;
        }
      }
    }
    const order = [...groups].sort(([a], [b]) => Number(a !== SURFACE_SLOT) - Number(b !== SURFACE_SLOT));
    return { name: mesh.name, corners, indices: Uint32Array.from(order.flatMap(([, list]) => list)), sections: order.map(([slot, list]) => ({ slot, triangles: list.length / 3 })) };
  });
}
