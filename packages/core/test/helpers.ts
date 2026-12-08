import { fileURLToPath } from 'node:url';
import { dirname, join } from 'node:path';
import { loadCatalogFromDirs, readJson } from '../src/node.js';
import type { Project, Workspace } from '../src/types.js';

export const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..');
export const PRESETS = join(ROOT, 'presets');
export const SNAPSHOTS = join(ROOT, 'tests', 'snapshots');

const loaded = loadCatalogFromDirs([PRESETS]);
export const catalog = loaded.catalog;
export const catalogIssues = loaded.issues;

export const exampleProject = readJson(join(ROOT, 'examples', 'spacegame', 'spacegame.bcsproj')) as Project;
export const exampleWorkspace = readJson(join(ROOT, 'examples', 'spacegame', 'workspace.json')) as Workspace;

export function project(...classes: Project['classes']): Project {
  return { format: 'bcsproj', version: 1, module: 'SpaceGame', classes };
}
