/**
 * Legt das Kartenskript als eigenständige Kopie ins Editor-Plugin (Resources/WorldMap). Die Ordner heißen wie im
 * Repo, darum läuft scripts/world-map.mjs dort unverändert. Es braucht nur Node, kein pnpm und kein Repo.
 */
import { cpSync, existsSync, mkdirSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { TOOL_FILE } from './map-setup.mjs';

export const MAP_TOOL_DIR = join('Resources', 'WorldMap');

/** Relativ zum Repo. earcut und clipper2-ts sind die einzigen Abhängigkeiten von packages/core/src/world. */
const PARTS = [
  ['scripts', 'world-map.mjs'],
  ['scripts', 'lib', 'map-download.mjs'],
  ['scripts', 'lib', 'map-events.mjs'],
  ['scripts', 'lib', 'map-parts.mjs'],
  ['scripts', 'lib', 'map-setup.mjs'],
  ['scripts', 'lib', 'map-worker.mjs'],
  ['packages', 'core', 'package.json'],
  ['packages', 'core', 'dist', 'world'],
  ['packages', 'core', 'node_modules', 'clipper2-ts'],
  ['packages', 'core', 'node_modules', 'earcut'],
  ['world', 'world-base.bcsmap'],
  ['world', 'map-packages.json'],
  ['world', 'waterways'],
];

export function copyMapTool(root, pluginDir) {
  if (!existsSync(join(root, 'packages', 'core', 'dist', 'world', 'index.js'))) throw new Error('packages/core ist nicht gebaut. Erst: pnpm build:packages');
  const target = join(pluginDir, MAP_TOOL_DIR);
  rmSync(target, { recursive: true, force: true });
  for (const part of PARTS) {
    mkdirSync(join(target, ...part.slice(0, -1)), { recursive: true });
    // dereference: pnpm verlinkt Pakete nur
    cpSync(join(root, ...part), join(target, ...part), { recursive: true, dereference: true, filter: (from) => !/\.(d\.ts|map)$/.test(from) });
  }
  // Der Editor startet auf dem Mac ohne den PATH des Terminals. Darum merken, mit welchem Node dieses Skript läuft.
  writeFileSync(join(target, TOOL_FILE), `${JSON.stringify({ node: process.execPath, repo: root }, null, 2)}\n`);
  return target;
}
