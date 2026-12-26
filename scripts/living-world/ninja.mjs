/**
 * FluidNinja LIVE für die lebendige Welt. Das ist ein gekauftes Produkt, seine Dateien liegen nie in diesem Repo.
 * Hat der Rechner ein Projekt damit, kopiert `pnpm living-world` von dort nur die Dateien, die gebraucht werden.
 */
import { copyFileSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, rmdirSync, statSync, writeFileSync } from 'node:fs';
import { dirname, join, relative, sep } from 'node:path';

export const FOLDER = 'FluidNinjaLive';
/** Was die lebendige Welt direkt lädt (LivingNinja.cpp). Alles Weitere ergibt sich aus den Verweisen in den Dateien. */
export const WANTED = ['NinjaLive', 'NinjaLiveComponent', 'NS_PASSIVE_Rain_Translucent', 'MI_FVOL_PASSIVE_SeaFog_Stormy', 'SurfaceAlignedVolumes', 'MP_NinjaMaterialParamCollection01', 'T_maskframe_thicker_256', 'T_foam5'];
const NOTE = '.bcs-living-world.json';
const ASSET = /\.(uasset|umap)$/i;

const files = (dir) => readdirSync(dir, { withFileTypes: true }).flatMap((e) => (e.isDirectory() ? files(join(dir, e.name)) : [join(dir, e.name)]));
const isNinja = (content) => existsSync(join(content, FOLDER, 'NinjaLive.uasset'));

/** Engine-Version eines Projekts als Zahl, 5.8 wird 508. Unbekannt ist 0. */
function engineOf(dir) {
  try {
    const project = readdirSync(dir).find((n) => n.toLowerCase().endsWith('.uproject'));
    const [, major, minor] = /^(\d+)\.(\d+)/.exec(JSON.parse(readFileSync(join(dir, project), 'utf8')).EngineAssociation);
    return Number(major) * 100 + Number(minor);
  } catch {
    return 0;
  }
}

/**
 * Content-Ordner eines Projekts mit FluidNinja: der genannte oder einer neben dem Spielprojekt.
 * Liegen dort mehrere, gewinnt die neuere Engine, dann der höhere Name (FluidNinjaLIVE2 vor FluidNinjaLIVE).
 */
export function findNinja(projectDir, named) {
  if (named) {
    const dir = ASSET.test(named) || named.toLowerCase().endsWith('.uproject') ? dirname(named) : named;
    return [join(dir, 'Content'), dir, dirname(dir)].find(isNinja);
  }
  const parent = dirname(projectDir);
  let near = [];
  try {
    near = readdirSync(parent, { withFileTypes: true }).filter((e) => e.isDirectory()).map((e) => join(parent, e.name)).filter((d) => d !== projectDir);
  } catch {
    // Kein Zugriff auf den Ordner darüber
  }
  const [best] = near
    .filter((d) => isNinja(join(d, 'Content')))
    .map((dir) => ({ dir, engine: engineOf(dir) }))
    .sort((a, b) => b.engine - a.engine || b.dir.localeCompare(a.dir, 'en', { numeric: true }));
  return best && join(best.dir, 'Content');
}

/** Pfade unter /Game, die in einer Asset-Datei stehen. Unreal schreibt sie als Klartext in die Namenstabelle. */
export function references(buffer) {
  const text = buffer.toString('latin1');
  return new Set([...text.matchAll(/\/Game\/([\w\-+ ()/&]+)/g)].map((m) => m[1]));
}

/** Alle Dateien, die für WANTED nötig sind, relativ zum Content-Ordner. */
export function collect(content, wanted = WANTED) {
  const all = files(join(content, FOLDER)).filter((f) => ASSET.test(f));
  const byPath = new Map(all.map((f) => [relative(content, f).split(sep).join('/').replace(ASSET, '').toLowerCase(), f]));
  const byName = new Map([...byPath].map(([path, f]) => [path.split('/').at(-1), f]));
  const found = new Set();
  const open = wanted.map((name) => byName.get(name.toLowerCase())).filter(Boolean);
  while (open.length) {
    const file = open.pop();
    if (found.has(file)) continue;
    found.add(file);
    for (const path of references(readFileSync(file))) {
      const next = byPath.get(path.toLowerCase());
      // Karten verweisen auf alles, gebraucht wird keine
      if (next && !next.toLowerCase().endsWith('.umap')) open.push(next);
    }
  }
  const parts = [...found].flatMap((f) => [f, ...['.uexp', '.ubulk'].map((end) => f.replace(ASSET, end)).filter(existsSync)]);
  return parts.map((f) => relative(content, f)).sort();
}

/**
 * Kopiert FluidNinja ins Spielprojekt. Gibt { state, count, megabytes, from } zurück.
 * state: 'own' (lag schon dort, nicht von uns), 'copied', 'missing'
 */
export function installNinja(project, named) {
  const target = join(project, 'Content');
  const note = join(target, FOLDER, NOTE);
  if (existsSync(join(target, FOLDER)) && !existsSync(note)) return { state: 'own' };
  const from = findNinja(project, named);
  if (!from) return { state: existsSync(note) ? 'copied' : 'missing', count: 0, megabytes: 0 };
  // Aus einem anderen Projekt als beim letzten Mal: nichts von zwei Fassungen mischen
  const before = existsSync(note) ? JSON.parse(readFileSync(note, 'utf8')) : { from, files: [] };
  if (before.from !== from) removeNinja(project);
  const sizes = new Map(before.files);
  const list = collect(from);
  let bytes = 0;
  for (const file of list) {
    const { size, mtimeMs } = statSync(join(from, file));
    bytes += size;
    const to = join(target, file);
    if (existsSync(to)) {
      const there = statSync(to);
      const ours = sizes.get(file.split(sep).join('/'));
      // Im Spielprojekt geändert: bleibt, wie es ist
      if (ours !== undefined && there.size !== ours) continue;
      if (there.size === size && there.mtimeMs >= mtimeMs) continue;
    }
    mkdirSync(dirname(to), { recursive: true });
    copyFileSync(join(from, file), to);
  }
  writeFileSync(note, `${JSON.stringify({ from, files: list.map((f) => [f.split(sep).join('/'), statSync(join(from, f)).size]) }, null, 1)}\n`);
  return { state: 'copied', count: list.length, megabytes: bytes / 1048576, from };
}

/** Nimmt nur weg, was installNinja kopiert hat und seitdem gleich geblieben ist. Gibt die Zahl der Dateien zurück. */
export function removeNinja(project) {
  const target = join(project, 'Content');
  const note = join(target, FOLDER, NOTE);
  if (!existsSync(note)) return 0;
  const { files: list } = JSON.parse(readFileSync(note, 'utf8'));
  let count = 0;
  const folders = new Set();
  for (const [file, size] of list) {
    const path = join(target, ...file.split('/'));
    if (!existsSync(path) || statSync(path).size !== size) continue;
    rmSync(path);
    count += 1;
    for (let dir = dirname(path); dir.length > target.length; dir = dirname(dir)) folders.add(dir);
  }
  rmSync(note);
  for (const dir of [...folders].sort((a, b) => b.length - a.length)) {
    if (readdirSync(dir).length === 0) rmdirSync(dir);
  }
  return count;
}
