/** Auswahl der Karten (world/map-packages.json) und alles, was `world-map.mjs setup` daraus ableitet. */
import { createHash } from 'node:crypto';
import { existsSync, readdirSync, readFileSync, statfsSync, statSync } from 'node:fs';
import { homedir } from 'node:os';
import { join } from 'node:path';

/** Liegt nur in der Kopie im Plugin, siehe map-tool.mjs: `{ node, repo }`. */
export const TOOL_FILE = 'tool.json';

/**
 * Ort für Rohdaten und gebaute Pakete. Im Repo out/world. Die Kopie im Plugin nimmt denselben Ordner, solange es
 * das Repo auf diesem Rechner gibt, damit nichts doppelt geladen wird. Sonst einen Ordner des Benutzers.
 */
export function defaultCacheDir(root, { platform = process.platform, env = process.env, home = homedir() } = {}) {
  const file = join(root, TOOL_FILE);
  if (!existsSync(file)) return join(root, 'out', 'world');
  try {
    const { repo } = JSON.parse(readFileSync(file, 'utf8'));
    if (repo && existsSync(join(repo, 'scripts', 'world-map.mjs'))) return join(repo, 'out', 'world');
  } catch {
    // Kaputte Datei: wie ohne Repo
  }
  const base = platform === 'win32' ? env.LOCALAPPDATA || join(home, 'AppData', 'Local') : platform === 'darwin' ? join(home, 'Library', 'Caches') : env.XDG_CACHE_HOME || join(home, '.cache');
  return join(base, 'ue-baseclass-studio', 'world');
}

export function loadMapCatalog(root) {
  const catalog = JSON.parse(readFileSync(join(root, 'world', 'map-packages.json'), 'utf8'));
  if (catalog.format !== 'bcs-map-packages' || catalog.version !== 1) throw new Error('world/map-packages.json: unbekanntes Format.');
  return catalog;
}

export const catalogSources = (catalog, present) => Object.entries(catalog.sources).map(([id, s]) => ({ id, ...s, present: present(id) }));

/**
 * Macht aus gewählten ids einen Bauauftrag. In einer Gruppe "one" gilt ohne Auswahl die erste Option.
 * `ready` ist gesetzt, wenn die Auswahl nur aus einem fertigen Paket besteht.
 */
export function resolveSelection(catalog, ids) {
  const known = new Set(catalog.groups.flatMap((g) => g.options.map((o) => o.id)));
  const unknown = ids.filter((id) => !known.has(id));
  if (unknown.length) throw new Error(`Diese Karte gibt es nicht: ${unknown.join(', ')}. Zur Auswahl: ${[...known].join(', ')}.`);
  const options = catalog.groups.flatMap((g) => {
    const chosen = g.options.filter((o) => ids.includes(o.id));
    if (g.kind !== 'one') return chosen;
    if (chosen.length > 1) throw new Error(`${g.name}: nur eine davon wählen (${chosen.map((o) => o.id).join(', ')}).`);
    return chosen.length ? chosen : [g.options[0]];
  });
  for (const o of options) {
    const group = catalog.groups.find((g) => g.id === o.requires);
    if (group && !group.options.some((other) => options.includes(other))) throw new Error(`${o.name}: dazu mindestens eins wählen aus „${group.name}“.`);
  }
  return {
    ids: options.map((o) => o.id),
    name: options.map((o) => o.name).join(' + '),
    args: options.flatMap((o) => o.args),
    needs: [...new Set(options.flatMap((o) => o.needs))],
    sizeMb: options.reduce((sum, o) => sum + o.sizeMb, 0),
    ready: options.length === 1 ? options[0].ready : undefined,
  };
}

/**
 * Prüfsumme über Auswahl, Rohdaten und den Code, der daraus das Paket baut. Ändert sie sich, setzt `setup` das Paket neu
 * zusammen. Welche Teile es dabei wirklich neu rechnet, entscheiden die Schlüssel in map-parts.mjs.
 */
export function setupKey(root, choice, rawFiles) {
  const hash = createHash('sha256').update(JSON.stringify([choice.name, choice.args]));
  for (const f of rawFiles) {
    const s = statSync(f);
    hash.update(`${s.size}:${Math.floor(s.mtimeMs)}`);
  }
  const code = join(root, 'packages', 'core', 'dist', 'world');
  for (const f of readdirSync(code).filter((n) => n.endsWith('.js')).sort()) hash.update(readFileSync(join(code, f)));
  const water = join(root, 'world', 'waterways');
  for (const f of readdirSync(water).sort()) hash.update(readFileSync(join(water, f)));
  // Die groben Höhen kommen aus der Grundkarte
  for (const f of [['scripts', 'world-map.mjs'], ['scripts', 'lib', 'map-parts.mjs'], ['scripts', 'lib', 'map-worker.mjs'], ['world', 'world-base.bcsmap']]) hash.update(readFileSync(join(root, ...f)));
  return hash.digest('hex').slice(0, 16);
}

/** Freier Platz in Bytes, `null` wenn das System keine Auskunft gibt. */
export function freeBytes(dir) {
  try {
    const s = statfsSync(dir);
    return s.bavail * s.bsize;
  } catch {
    return null;
  }
}
