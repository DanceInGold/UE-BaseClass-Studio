#!/usr/bin/env node
/**
 * Bringt die lebendige Welt mit einem Befehl ins Spiel: Himmel, Wetter, Meer, Wälder, Städte, Häfen und Tiere.
 * Läuft unter Windows, macOS und Linux.
 *
 *   pnpm living-world                    Projekt vom letzten Aufruf (gemerkt von update-tool.mjs und pnpm unreal)
 *   pnpm living-world "<Projekt>"        Projektordner oder .uproject-Datei
 *   pnpm living-world --remove           Alles wieder entfernen, das Projekt ist danach wie vorher
 *
 * Ablauf:
 *   1. Modelle und Texturen ausrechnen (etwa 10 Sekunden)
 *   2. Editor schließen, falls er offen ist
 *   3. Plugin nach <Projekt>/Plugins/BcsLivingWorld kopieren. Liegt FluidNinja LIVE in einem Projekt daneben, kommen
 *      die nötigen Dateien davon nach <Projekt>/Content/FluidNinjaLive. Sonst ändert sich nichts am Projekt
 *   4. Projekt bauen
 *   5. Editor starten. Beim ersten Mal baut er die Materialien und Modelle, danach Play drücken, F10 öffnet das Testpanel
 *
 * Optionen:
 *   --remove            Plugin aus dem Projekt nehmen, bauen und starten
 *   --copy-only         Nur Schritt 1 bis 3, nicht bauen und nicht starten
 *   --ninja <projekt>   Projekt mit FluidNinja LIVE, falls es nicht neben dem Spiel liegt
 *   --no-ninja          Ohne FluidNinja LIVE
 *   --engine <ordner>   Unreal-Installation, wie bei pnpm unreal
 */
import { spawnSync } from 'node:child_process';
import { cpSync, existsSync, mkdirSync, readFileSync, renameSync, rmSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { isLockError, isOwnPluginDir, replaceDir } from './lib/plugin-install.mjs';
import { findProjectFile, readProject, UnrealSetupError } from './lib/unreal.mjs';
import { generate } from './living-world/generate.mjs';
import { installNinja, removeNinja } from './living-world/ninja.mjs';

const PLUGIN = 'BcsLivingWorld';
const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const outDir = process.env.BCS_OUT || join(root, 'out');
const source = join(root, 'plugin', PLUGIN);

const { values, positionals } = parseArgs({
  args: process.argv.slice(2).filter((a) => a !== '--'),
  allowPositionals: true,
  options: {
    remove: { type: 'boolean', default: false },
    'copy-only': { type: 'boolean', default: false },
    engine: { type: 'string' },
    ninja: { type: 'string' },
    'no-ninja': { type: 'boolean', default: false },
    help: { type: 'boolean', short: 'h', default: false },
  },
});

function fail(message, code = 1) {
  console.error(`\nAbgebrochen: ${message}`);
  process.exit(code);
}

if (values.help) {
  console.log(readFileSync(fileURLToPath(import.meta.url), 'utf8').split('*/')[0].replace(/^#!.*\n\/\*\*\n?/, '').replace(/^ \* ?/gm, ''));
  process.exit(0);
}

let input = positionals[0];
if (!input) {
  try {
    input = JSON.parse(readFileSync(join(outDir, 'update-tool.json'), 'utf8')).project;
  } catch {
    // Noch nie ein Projekt genannt
  }
}
if (!input) fail('Kein Projekt angegeben. Beispiel:\n  pnpm living-world "<Pfad>/ShipTest/ShipTest.uproject"', 2);

let project;
try {
  project = readProject(findProjectFile(input));
} catch (error) {
  if (error instanceof UnrealSetupError) fail(error.message, 2);
  throw error;
}
console.log(`Projekt: ${project.file}`);
if (!project.editorTarget) fail('Das Projekt hat keinen C++-Code. Das Plugin lässt sich nur in einem C++-Projekt bauen.', 2);

const target = join(project.dir, 'Plugins', PLUGIN);
if (!isOwnPluginDir(target, PLUGIN)) fail(`${target} gibt es schon, ist aber nicht dieses Plugin. Das Skript fasst den Ordner nicht an.`, 2);

/** Ruft pnpm unreal auf, damit Schließen, Bauen und Starten überall gleich gehen. */
function unreal(command) {
  const args = [join(root, 'scripts', 'unreal.mjs'), command, project.file, ...(values.engine ? ['--engine', values.engine] : [])];
  const { status } = spawnSync(process.execPath, args, { stdio: 'inherit' });
  if (status !== 0) process.exit(status ?? 1);
}

/** Kopiert das Plugin. Was der Editor schon gebaut hat (Content/Generated), bleibt liegen und muss nicht noch einmal gebaut werden. */
function install() {
  const made = join(target, 'Content', 'Generated');
  const keep = join(project.dir, 'Saved', PLUGIN, 'Generated');
  if (existsSync(made)) {
    rmSync(keep, { recursive: true, force: true });
    mkdirSync(dirname(keep), { recursive: true });
    renameSync(made, keep);
  }
  try {
    mkdirSync(dirname(target), { recursive: true });
    replaceDir(source, target, join(project.dir, 'Saved', PLUGIN, 'old'), new Set(['Binaries', 'Intermediate', 'Saved', '__pycache__', 'Generated']));
  } finally {
    if (existsSync(keep) && existsSync(target)) {
      cpSync(keep, made, { recursive: true });
      rmSync(keep, { recursive: true, force: true });
    }
  }
}

function guarded(work) {
  try {
    work();
  } catch (error) {
    if (isLockError(error)) fail(`Eine Datei in ${target} ist noch offen. Bitte den Editor schließen und den Befehl noch einmal ausführen.`);
    throw error;
  }
}

if (values.remove) {
  if (!existsSync(target)) {
    console.log('Die lebendige Welt ist nicht installiert, nichts zu tun.');
    process.exit(0);
  }
  unreal('stop');
  guarded(() => rmSync(target, { recursive: true, force: true }));
  rmSync(join(project.dir, 'Saved', PLUGIN), { recursive: true, force: true });
  console.log(`\nEntfernt: ${target}`);
  const gone = removeNinja(project.dir);
  if (gone) console.log(`Entfernt: ${gone} kopierte Dateien von FluidNinja LIVE`);
} else {
  console.log('\n== Modelle und Texturen ausrechnen');
  const made = generate(join(source, 'Resources'));
  console.log(`${made.meshes} Modelle mit ${made.triangles.toLocaleString('de-DE')} Dreiecken, ${made.megabytes.toFixed(0)} MB`);
  if (!values['copy-only']) unreal('stop');
  guarded(install);
  console.log(`\nPlugin kopiert: ${target}`);
  if (!values['no-ninja']) {
    let ninja;
    guarded(() => { ninja = installNinja(project.dir, values.ninja); });
    if (ninja.state === 'missing' && values.ninja) fail(`In ${values.ninja} liegt kein FluidNinja LIVE.`, 2);
    if (ninja.state === 'missing') console.log('FluidNinja LIVE nicht gefunden. Die lebendige Welt läuft auch ohne.');
    if (ninja.state === 'own') console.log('FluidNinja LIVE liegt schon im Projekt und wird benutzt.');
    if (ninja.count) console.log(`FluidNinja LIVE: ${ninja.count} Dateien, ${ninja.megabytes.toFixed(0)} MB aus ${ninja.from}`);
  }
}

if (!values['copy-only']) {
  unreal('build');
  unreal('start');
  if (!values.remove) {
    console.log('\nSo geht es weiter:');
    console.log('  1. Warten, bis der Editor offen ist. Beim ersten Mal baut er die Materialien und Modelle, das dauert ein paar Minuten.');
    console.log('  2. Play drücken. Die lebendige Welt startet von selbst.');
    console.log('  3. F10 öffnet das Testpanel für Uhrzeit, Wetter, Region und Tiere.');
    console.log('  Wieder weg damit: pnpm living-world --remove');
  }
}
