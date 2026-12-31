import data from '../../blender/bcs_building_kit/rules.json';

export interface Slot {
  id: string;
  label: string;
  group: string;
  text: string;
  needed?: boolean;
  stand_in?: string;
  deep?: number;
  /** Fehlt bei Häusern. */
  type?: KitType;
  /** Ersetzt nichts Eingebautes, sondern kommt dazu. */
  extra?: boolean;
  /** Nur Bauwerke: Größe des eingebauten in cm. */
  low?: number[];
  high?: number[];
}
/** Was ein Bausatz baut. */
export type KitType = 'house' | 'quay' | 'structure';
export interface Choice {
  id: string;
  label: string;
  /** Nur Gebäudearten: gilt nur, wenn der Bausatz sie nennt. */
  chosen?: boolean;
}
export interface Surface {
  id: string;
  label: string;
  kind: number;
  color: number[];
  fill?: boolean;
}

/** Dieselbe Datei wie im Blender-Plugin. */
export const RULES = data as unknown as { format: number; slots: Slot[]; regions: Choice[]; kinds: Choice[]; surfaces: Surface[] };
export const SLOT = new Map(RULES.slots.map((slot) => [slot.id, slot]));
export const slotOf = (module: string): string => module.split('_')[0]!;
export const labelOf = (list: Choice[], id: string): string => list.find((entry) => entry.id === id)?.label ?? id;

/** „Fenster B“ statt Window_B. */
export function moduleLabel(module: string): string {
  const [slot, ...variant] = module.split('_');
  const label = SLOT.get(slot!)?.label ?? slot!;
  return variant.length ? `${label} ${variant.join('_')}` : label;
}
