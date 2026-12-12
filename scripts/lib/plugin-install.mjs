/**
 * Plugin in ein Projekt legen, ohne an einem offenen Editor halb kaputt zu gehen.
 * Läuft unter Windows, macOS und Linux.
 */
import { cpSync, existsSync, mkdirSync, readdirSync, readFileSync, renameSync, rmSync } from 'node:fs';
import { basename, join } from 'node:path';
import { createInterface } from 'node:readline/promises';

/** Was in einem Plugin-Ordner liegen darf. Ein Ordner nur mit diesen Einträgen gilt als Rest dieses Plugins. */
const PLUGIN_ENTRIES = new Set(['Binaries', 'Intermediate', 'Source', 'Resources', 'Content', 'Config', 'Shaders', 'Saved', 'README.md']);

/**
 * Gehört der vorhandene Ordner zu diesem Plugin? Ja, wenn die .uplugin-Datei da ist, oder wenn nur Reste
 * eines Plugins da sind. Das passiert, wenn ein früherer Versuch bei offenem Editor die freien Dateien schon
 * gelöscht hat und an den gesperrten DLLs hängen blieb. Fremde Ordner fasst das Skript weiter nicht an.
 */
export function isOwnPluginDir(dir, plugin) {
  if (!existsSync(dir)) return true;
  const entries = readdirSync(dir);
  if (entries.includes(`${plugin}.uplugin`)) return true;
  if (entries.some((e) => e.toLowerCase().endsWith('.uplugin'))) return false;
  return entries.every((e) => PLUGIN_ENTRIES.has(e));
}

/** Prozess-ID des Editors, der dieses Projekt gerade offen hat, sonst `undefined`. Liest die Sitzungsdatei des Plugins. */
export function runningEditorPid(projectDir, plugin) {
  const file = join(projectDir, 'Saved', plugin, 'session.json');
  if (!existsSync(file)) return undefined;
  let pid;
  try {
    pid = JSON.parse(readFileSync(file, 'utf8')).pid;
  } catch {
    return undefined;
  }
  if (!Number.isInteger(pid) || pid <= 0) return undefined;
  try {
    process.kill(pid, 0); // Signal 0 prüft nur, ob es den Prozess gibt. Geht auch unter Windows.
    return pid;
  } catch (error) {
    // EPERM: Prozess gibt es, er gehört nur einem anderen Benutzer.
    return error.code === 'EPERM' ? pid : undefined; // ESRCH: Sitzungsdatei vom Absturz übrig geblieben.
  }
}

/** Fehlercodes, mit denen das Betriebssystem eine Datei ablehnt, die ein anderes Programm offen hat. */
export const isLockError = (error) => ['EBUSY', 'EPERM', 'EACCES', 'ENOTEMPTY'].includes(error?.code);

/**
 * Ersetzt `dest` durch eine Kopie von `source`. Der alte Ordner wird zuerst als Ganzes nach `asideDir`
 * verschoben. Unter Windows scheitert das sofort, wenn der Editor eine Datei darin offen hat, und dann ist
 * noch nichts gelöscht. Wirft den Fehler des Betriebssystems weiter.
 */
export function replaceDir(source, dest, asideDir, skipped = new Set()) {
  let aside;
  if (existsSync(dest)) {
    mkdirSync(asideDir, { recursive: true });
    aside = join(asideDir, `${basename(dest)}-${Date.now()}`);
    renameSync(dest, aside);
  }
  try {
    cpSync(source, dest, { recursive: true, filter: (from) => !skipped.has(basename(from)) });
  } catch (error) {
    // Alten Stand zurücklegen, damit das Projekt nicht ohne Plugin dasteht.
    rmSync(dest, { recursive: true, force: true });
    if (aside) renameSync(aside, dest);
    throw error;
  }
  if (aside) rmSync(aside, { recursive: true, force: true });
}

/**
 * Fragt, ob es weitergehen soll. Enter oder y: ja, n: nein. Ohne Terminal (CI, Pipe) gibt es keine Antwort,
 * dann `false`.
 */
export async function askRetry(question, { input = process.stdin, output = process.stdout } = {}) {
  if (!input.isTTY) return false;
  const rl = createInterface({ input, output });
  try {
    const answer = (await rl.question(`${question} [Enter/y = weiter, n = abbrechen] `)).trim().toLowerCase();
    return ['', 'y', 'yes', 'j', 'ja'].includes(answer);
  } catch {
    return false; // Eingabe beendet (Strg+D, Strg+Z)
  } finally {
    rl.close();
  }
}
