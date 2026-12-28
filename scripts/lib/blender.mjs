/**
 * Findet Blender unter Windows, macOS und Linux und packt das Blender-Plugin aus blender/bcs_building_kit.
 */
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { homedir } from 'node:os';
import { delimiter, join, relative, sep } from 'node:path';
import { builtinKits } from './builtin-kits.mjs';

/** Die neueste Version zuerst: "Blender 5.1" vor "Blender 4.10" vor "Blender 4.2". */
export function newestFirst(names) {
  const numbers = (name) => (name.match(/\d+/g) ?? []).map(Number);
  return [...names].sort((a, b) => {
    const [x, y] = [numbers(a), numbers(b)];
    for (let i = 0; i < Math.max(x.length, y.length); i++) if ((x[i] ?? 0) !== (y[i] ?? 0)) return (y[i] ?? 0) - (x[i] ?? 0);
    return 0;
  });
}

const list = (folder) => { try { return readdirSync(folder); } catch { return []; } };

/** Alle Stellen, an denen Blender liegen kann, die beste zuerst. */
export function blenderPlaces({ platform = process.platform, env = process.env, home = homedir() } = {}) {
  const onPath = (name) => (env.PATH ?? env.Path ?? '').split(delimiter).filter(Boolean).map((folder) => join(folder, name));
  if (platform === 'win32') {
    const roots = [env.ProgramFiles, env['ProgramFiles(x86)'], env.LOCALAPPDATA && join(env.LOCALAPPDATA, 'Programs')].filter(Boolean);
    return [
      ...roots.flatMap((root) => newestFirst(list(join(root, 'Blender Foundation'))).map((name) => join(root, 'Blender Foundation', name, 'blender.exe'))),
      ...roots.map((root) => join(root, 'Steam', 'steamapps', 'common', 'Blender', 'blender.exe')),
      ...onPath('blender.exe'),
    ];
  }
  if (platform === 'darwin') {
    const apps = ['/Applications', join(home, 'Applications')].flatMap((folder) => newestFirst(list(folder).filter((name) => /^blender.*\.app$/i.test(name))).map((name) => join(folder, name)));
    const steam = join(home, 'Library', 'Application Support', 'Steam', 'steamapps', 'common', 'Blender', 'Blender.app');
    return [...[...apps, steam].map((app) => join(app, 'Contents', 'MacOS', 'Blender')), ...onPath('blender')];
  }
  return onPath('blender');
}

/** given: Programm, .app oder Ordner mit Blender. Ohne Angabe wird gesucht. Null, wenn nichts da ist. */
export function findBlender(given, options = {}) {
  if (!given) return blenderPlaces(options).find((path) => existsSync(path)) ?? null;
  const inside = [join(given, 'Contents', 'MacOS', 'Blender'), join(given, 'blender.exe'), join(given, 'blender')];
  return inside.find((path) => existsSync(path)) ?? (existsSync(given) && !/\.app[\\/]?$/i.test(given) ? given : null);
}

/** Die Dateien des Plugins für createZip. project: Ordner des Unreal-Projekts, steht danach schon im Plugin. */
export function addonEntries(folder, project) {
  const files = readdirSync(folder, { recursive: true, withFileTypes: true })
    .filter((entry) => entry.isFile())
    .map((entry) => join(entry.parentPath ?? entry.path, entry.name))
    .map((path) => ({ path: relative(folder, path).split(sep).join('/'), from: path }))
    .filter(({ path }) => /\.(py|json|toml)$/.test(path) && path !== 'project.json' && !path.startsWith('builtin/'))
    .sort((a, b) => (a.path < b.path ? -1 : 1));
  const entries = files.map(({ path, from }) => ({ path, content: new Uint8Array(readFileSync(from)) }));
  entries.push(...builtinKits());
  if (project) entries.push({ path: 'project.json', content: `${JSON.stringify({ project })}\n` });
  return entries;
}
