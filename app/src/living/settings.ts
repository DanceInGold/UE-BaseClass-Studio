import sea from '../../../plugin/BcsLivingWorld/Resources/settings/sea.json';

/** Beschreibung eines Werts, dieselbe Datei wie für Unreal und die Anleitung (scripts/living-world/settings.mjs). */
export interface LivingSetting {
  id: string;
  label: string;
  group: 'important' | 'details';
  type: 'number' | 'bool';
  default: number | boolean;
  min?: number;
  max?: number;
  step?: number;
  unit?: string;
  text: string;
  changes: string[];
  same: string[];
  looks?: { value: number; name: string; text: string }[];
  /** Der Wert wirkt nicht oder schwächer, solange `on` unter oder über der Grenze liegt. */
  hints?: { on: string; below?: number; above?: number; text: string }[];
}

export interface LivingSystem {
  id: string;
  label: string;
  component: string;
  console: string;
  intro: string;
  settings: LivingSetting[];
}

export type LivingValues = Record<string, number | boolean>;

export const SEA = sea as LivingSystem;

export const defaultsOf = (system: LivingSystem): LivingValues => Object.fromEntries(system.settings.map((s) => [s.id, s.default]));

/** Hinweise, die gerade zutreffen. `numbers` sind gerechnete Größen wie der Wind, die keine Einstellung sind. */
export function activeHints(setting: LivingSetting, values: LivingValues, numbers: Record<string, number>): string[] {
  return (setting.hints ?? []).filter((h) => {
    const now = Number(numbers[h.on] ?? values[h.on]);
    return (h.below !== undefined && now < h.below) || (h.above !== undefined && now > h.above);
  }).map((h) => h.text);
}
