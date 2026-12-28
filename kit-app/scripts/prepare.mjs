#!/usr/bin/env node
/**
 * Legt bereit, was das Gebäude-Studio mitbringt: die eingebauten Bausätze des Spiels für die Oberfläche (public/builtin) und das
 * Blender-Plugin für die Desktop-Hülle (src-tauri/resources/addon.zip). Beides entsteht aus dem Repo und liegt nicht in Git.
 */
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createZip } from '../../packages/core/dist/index.js';
import { addonEntries } from '../../scripts/lib/blender.mjs';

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
const index = JSON.stringify(names);
if (!existsSync(join(target, 'index.json')) || readFileSync(join(target, 'index.json'), 'utf8') !== index) rmSync(target, { recursive: true, force: true });
for (const { path, content } of entries) if (path.startsWith('builtin/')) write(join(app, 'public', path), content);
write(join(target, 'index.json'), index);
write(join(app, 'src-tauri', 'resources', 'addon.zip'), createZip(entries));
