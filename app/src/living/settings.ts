import air from '../../../plugin/BcsLivingWorld/Resources/settings/air.json';
import animals from '../../../plugin/BcsLivingWorld/Resources/settings/animals.json';
import bowWave from '../../../plugin/BcsLivingWorld/Resources/settings/bow-wave.json';
import forests from '../../../plugin/BcsLivingWorld/Resources/settings/forests.json';
import sea from '../../../plugin/BcsLivingWorld/Resources/settings/sea.json';
import shipWater from '../../../plugin/BcsLivingWorld/Resources/settings/ship-water.json';
import sky from '../../../plugin/BcsLivingWorld/Resources/settings/sky.json';
import towns from '../../../plugin/BcsLivingWorld/Resources/settings/towns.json';
import weather from '../../../plugin/BcsLivingWorld/Resources/settings/weather.json';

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
  /** Warum die Vorschau diesen Wert nicht zeigen kann. */
  unseen?: string;
  /** Der Wert wirkt nicht oder schwächer, solange `on` unter oder über der Grenze liegt. */
  hints?: { on: string; below?: number; above?: number; text: string }[];
}

export interface LivingSystem {
  id: string;
  label: string;
  component: string;
  /** Name der Komponente am Actor, wenn er anders ist als die Kennung. */
  actorName?: string;
  console: string;
  intro: string;
  settings: LivingSetting[];
}

export type LivingValues = Record<string, number | boolean>;

export const SKY = sky as LivingSystem;
export const WEATHER = weather as LivingSystem;
export const AIR = air as LivingSystem;
export const SEA = sea as LivingSystem;
export const SHIP_WATER = shipWater as LivingSystem;
export const BOW_WAVE = bowWave as LivingSystem;
export const TOWNS = towns as LivingSystem;
export const FORESTS = forests as LivingSystem;
export const ANIMALS = animals as LivingSystem;

export const defaultsOf = (system: LivingSystem): LivingValues => Object.fromEntries(system.settings.map((s) => [s.id, s.default]));

/** Hinweise, die gerade zutreffen. `numbers` sind gerechnete Größen wie der Wind, die keine Einstellung sind. */
export function activeHints(setting: LivingSetting, values: LivingValues, numbers: Record<string, number>): string[] {
  return (setting.hints ?? []).filter((h) => {
    const now = Number(numbers[h.on] ?? values[h.on]);
    return (h.below !== undefined && now < h.below) || (h.above !== undefined && now > h.above);
  }).map((h) => h.text);
}
