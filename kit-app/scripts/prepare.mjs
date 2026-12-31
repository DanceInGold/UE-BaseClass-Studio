#!/usr/bin/env node
/**
 * Legt bereit, was das Gebäude-Studio mitbringt: die eingebauten Bausätze und bekannten Gebäude des Spiels für die Oberfläche
 * (public/builtin) und das Blender-Plugin für die Desktop-Hülle (src-tauri/resources/addon.zip). Beides entsteht aus dem Repo und liegt nicht in Git.
 */
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createZip } from '../../packages/core/dist/index.js';
import { addonEntries } from '../../scripts/lib/blender.mjs';
import { knownHouses } from '../../scripts/lib/known-houses.mjs';

const app = join(dirname(fileURLToPath(import.meta.url)), '..');
const entries = addonEntries(join(app, '..', 'blender', 'bcs_building_kit'), null);

/** Nur schreiben, wenn sich etwas geändert hat: Sonst baut cargo jedes Mal neu. */
function write(path, content) {
  const data = Buffer.from(content);
  if (existsSync(path) && readFileSync(path).equals(data)) return;
  mkdirSync(dirname(path), { recursive: true });
  writeFileSync(path, data);
}

const target = join(app, 'public', 'builtin');
const names = [...new Set(entries.map(({ path }) => path.match(/^builtin\/(\w+)\/kit\.json$/)?.[1]).filter(Boolean))];
const cities = join(app, '..', 'plugin', 'BcsLivingWorld', 'Resources', 'cities');
const houses = readdirSync(cities).filter((name) => name.endsWith('.json')).flatMap((name) => knownHouses(JSON.parse(readFileSync(join(cities, name), 'utf8')), readFileSync(join(cities, name.replace(/\.json$/, '.bcscity')))));
names.push(...houses.filter(({ path }) => path.endsWith('/house.json')).map(({ path }) => path.slice(0, -'/house.json'.length)));
const index = JSON.stringify(names);
if (!existsSync(join(target, 'index.json')) || readFileSync(join(target, 'index.json'), 'utf8') !== index) rmSync(target, { recursive: true, force: true });
for (const { path, content } of entries) if (path.startsWith('builtin/')) write(join(app, 'public', path), content);
for (const { path, content } of houses) write(join(target, path), content);
write(join(target, 'index.json'), index);
write(join(app, 'src-tauri', 'resources', 'addon.zip'), createZip(entries));
