import { loadCatalog, type CatalogFile, type CatalogSchemas, type LoadedCatalog, type Project, type Workspace } from '@bcs/core';
import common from '../../presets/schema/common.schema.json';
import preset from '../../presets/schema/preset.schema.json';
import baustein from '../../presets/schema/baustein.schema.json';
import exampleWorkspace from '../../examples/spacegame/workspace.json';
import exampleProject from '../../examples/spacegame/spacegame.bcsproj?raw';

export const schemas: CatalogSchemas = { common, preset, baustein };

/** Mitgelieferte Presets und Bausteine. In der Desktop-App liest Tauri sie ab M2 zur Laufzeit von der Platte. */
const builtin = import.meta.glob<{ default: unknown }>(['../../presets/**/*.preset.json', '../../presets/**/*.baustein.json'], { eager: true });

export const builtinFiles: CatalogFile[] = Object.entries(builtin)
  .sort(([a], [b]) => a.localeCompare(b))
  .map(([path, mod]) => ({ name: path.replace('../../', ''), data: mod.default }));

export function buildCatalog(extra: CatalogFile[] = []): LoadedCatalog {
  return loadCatalog([...builtinFiles, ...extra], schemas);
}

export const sampleWorkspace = exampleWorkspace as Workspace;
export const sampleProject = JSON.parse(exampleProject) as Project;

export function workspaceTags(ws: Workspace | null): string[] {
  if (!ws) return [];
  return [...new Set(ws.blueprints.flatMap((b) => b.tags))].sort();
}
