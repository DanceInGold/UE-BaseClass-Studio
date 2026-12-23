#!/usr/bin/env node
/**
 * Baut das Unreal-Plugin BaseClass Studio und legt es auf Wunsch in ein Projekt.
 * Läuft unter Windows, macOS und Linux.
 *
 *   pnpm build:plugin --engine "<Ordner der Unreal-Installation>"
 *   pnpm build:plugin --install "<Projektordner oder .uproject>"
 *   pnpm build:plugin --install "<Projekt>" --test
 *
 * Ablauf:
 *   1. Baut plugin/BaseClassStudio mit Unreal (RunUAT BuildPlugin) nach out/plugin/BaseClassStudio.
 *      Das ist der Weg, auf dem Unreal Plugins auch für die Weitergabe baut: ohne Projekt, nur gegen die Engine.
 *      Dazu legt es das Kartenskript nach Resources/WorldMap, für das Fenster "Weltkarte installieren".
 *   2. Mit --install: kopiert das gebaute Plugin nach <Projekt>/Plugins/BaseClassStudio.
 *      Der Editor muss dafür geschlossen sein.
 *   3. Mit --test: startet den Editor ohne Fenster im Projekt und lässt die Tests des Plugins laufen.
 *
 * Optionen:
 *   --engine <ordner>    Unreal-Installation. Sonst Umgebungsvariable UE_ROOT, sonst der Standardort
 *                        des Epic Games Launchers.
 *   --install <projekt>  Projektordner oder .uproject-Datei, in die das Plugin gelegt wird
 *   --test               Nach dem Installieren die Automation-Tests "BaseClassStudio" ausführen
 *   --skip-build         Nicht bauen, nur die Quellen installieren. Für C++-Projekte: Unreal baut das Plugin
 *                        dann beim nächsten Build des Projekts mit. Braucht keine Engine.
 */
import { existsSync, readdirSync, readFileSync, statSync } from 'node:fs';
import { spawnSync } from 'node:child_process';
import { basename, dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { findEngine, readProject, runLogged, UnrealSetupError } from './lib/unreal.mjs';
import { copyMapTool } from './lib/map-tool.mjs';
import { askRetry, isLockError, isOwnPluginDir, replaceDir, runningEditorPid } from './lib/plugin-install.mjs';

const PLUGIN = 'BaseClassStudio';
const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const pluginDir = join(root, 'plugin', PLUGIN);
const pluginFile = join(pluginDir, `${PLUGIN}.uplugin`);
const packageDir = join(root, 'out', 'plugin', PLUGIN);
const buildLog = join(root, 'out', 'plugin', 'build.log');
const testLog = join(root, 'out', 'plugin', 'test.log');

const { values } = parseArgs({
  // pnpm reicht ein vorangestelltes "--" je nach Version mit durch
  args: process.argv.slice(2).filter((a) => a !== '--'),
  options: {
    engine: { type: 'string' },
    install: { type: 'string' },
    test: { type: 'boolean', default: false },
    'skip-build': { type: 'boolean', default: false },
    help: { type: 'boolean', short: 'h', default: false },
  },
});

function fail(message, code = 1) {
  console.error(`\n${message}`);
  process.exit(code);
}

if (values.help) {
  console.log(readFileSync(fileURLToPath(import.meta.url), 'utf8').split('*/')[0].replace(/^#!.*\n\/\*\*\n?/, '').replace(/^ \* ?/gm, ''));
  process.exit(0);
}
if (values.test && !values.install) fail('--test braucht ein Projekt: pnpm build:plugin --install "<Projekt>" --test', 2);
if (values.test && values['skip-build']) fail('--test braucht das gebaute Plugin und geht nicht zusammen mit --skip-build.', 2);
if (values['skip-build'] && !values.install) fail('--skip-build ergibt nur mit --install einen Sinn.', 2);

/** Findet die .uproject-Datei zu einem Projektordner oder prüft die angegebene Datei. */
function findProject(input) {
  const path = resolve(input);
  if (!existsSync(path)) fail(`Projekt nicht gefunden: ${path}`, 2);
  if (statSync(path).isFile()) {
    if (!path.toLowerCase().endsWith('.uproject')) fail(`Keine .uproject-Datei: ${path}`, 2);
    return path;
  }
  const projects = readdirSync(path).filter((name) => name.toLowerCase().endsWith('.uproject'));
  if (projects.length !== 1) {
    fail(projects.length ? `Mehrere .uproject-Dateien in ${path}. Bitte die Datei selbst angeben.` : `Keine .uproject-Datei in ${path}.`, 2);
  }
  return join(path, projects[0]);
}

// Erst alles prüfen, was ohne Unreal geht. Der Build dauert Minuten und soll nicht an einem Tippfehler scheitern.
const projectFile = values.install ? findProject(values.install) : undefined;
const installDir = projectFile ? join(dirname(projectFile), 'Plugins', PLUGIN) : undefined;
if (installDir && !isOwnPluginDir(installDir, PLUGIN)) {
  fail(`${installDir} gibt es schon, ist aber nicht dieses Plugin. Das Skript fasst den Ordner nicht an.`, 2);
}

/**
 * Wartet, bis der Editor dieses Projekt geschlossen hat. Im Terminal fragt das Skript nach, statt abzubrechen.
 * Ohne Terminal (CI, Pipe) bricht es wie bisher ab.
 */
async function waitForEditorClosed() {
  const projectDir = dirname(projectFile);
  for (let pid = runningEditorPid(projectDir, PLUGIN); pid; pid = runningEditorPid(projectDir, PLUGIN)) {
    console.log(`\nDer Unreal-Editor hat das Projekt noch offen (Prozess ${pid}). Bitte den Editor schließen.`);
    if (!(await askRetry('Editor geschlossen?'))) fail('Abgebrochen, der Editor läuft noch. Editor schließen und den Befehl erneut ausführen.');
  }
}

if (installDir) await waitForEditorClosed();

// Unreal fasst die .cpp-Dateien beim Bauen im Projekt zu Sammeldateien zusammen (Unity-Build).
// Doppelte Hilfsfunktionen fallen dann erst beim Kompilieren des Projekts auf, nicht bei BuildPlugin,
// weil Unreal gerade geänderte Dateien dort einzeln übersetzt. Darum vorher prüfen.
{
  const check = spawnSync(process.execPath, [join(root, 'scripts', 'check-unity.mjs'), join(pluginDir, 'Source')], { stdio: 'inherit' });
  if (check.status !== 0) fail('Die Quellen des Plugins sind nicht unity-sicher (siehe oben). Erst beheben, dann bauen.');
}

// Das Fenster "Weltkarte installieren" braucht das Kartenskript im Plugin.
if (!existsSync(join(root, 'packages', 'core', 'dist', 'world', 'index.js'))) fail('packages/core ist nicht gebaut. Erst: pnpm build:packages', 2);

let engine;
if (!values['skip-build']) {
  try {
    // Mit Projekt die Engine, zu der das Projekt gehört (EngineAssociation).
    engine = findEngine(values.engine, 'pnpm build:plugin', { association: projectFile ? readProject(projectFile).engineAssociation : undefined });
  } catch (error) {
    if (error instanceof UnrealSetupError) fail(error.message, 2);
    throw error;
  }
}

// ---- 1. Bauen -----------------------------------------------------------------------------------

if (engine) {
  console.log(`== Plugin bauen (${engine.platformName})`);
  console.log(`Engine: ${engine.engineDir}`);
  // UAT legt den Zielordner selbst neu an.
  const { code } = await runLogged(
    engine.uatScript,
    ['BuildPlugin', `-Plugin=${pluginFile}`, `-Package=${packageDir}`, `-TargetPlatforms=${engine.target}`],
    buildLog,
  );
  if (code !== 0) fail(`Der Build des Plugins ist fehlgeschlagen (Exit ${code}). Log: ${buildLog}`);
  copyMapTool(root, packageDir);
  console.log(`\nPlugin gebaut: ${packageDir}`);
}

// ---- 2. Installieren ----------------------------------------------------------------------------

if (installDir) {
  console.log(`\n== Plugin installieren nach ${installDir}`);
  // Der Build dauert Minuten. Wer den Editor in der Zeit wieder geöffnet hat, wird hier noch einmal gefragt.
  await waitForEditorClosed();
  const source = engine ? packageDir : pluginDir;
  // Zwischenstände des Builds braucht das Projekt nicht.
  const skipped = new Set(['Intermediate', 'HostProject', 'Saved']);
  // Der alte Stand wird erst beiseitegelegt, nicht Datei für Datei gelöscht. Hält ein Programm eine Datei
  // fest, bleibt der Ordner so vollständig. Saved/ statt Plugins/, damit Unreal dort kein zweites Plugin findet.
  const asideDir = join(dirname(projectFile), 'Saved', PLUGIN, 'old-plugin');
  for (;;) {
    try {
      replaceDir(source, installDir, asideDir, skipped);
      break;
    } catch (error) {
      if (!isLockError(error)) fail(`Das Plugin lässt sich nicht kopieren (${error.code ?? error.message}).`);
      console.log(`\nDas Plugin lässt sich nicht ersetzen (${error.code}): Ein Programm hält Dateien im Ordner fest, meist der Unreal-Editor, manchmal ein Explorer- oder Finder-Fenster oder die IDE. Bitte schließen.`);
      if (!(await askRetry('Nochmal versuchen?'))) fail('Abgebrochen. Den alten Stand des Plugins hat das Skript nicht angefasst.');
    }
  }
  if (!engine) copyMapTool(root, installDir);
  console.log(
    engine
      ? 'Fertig. Beim nächsten Start des Editors ist das Plugin geladen: Menü Tools, Eintrag BaseClass Studio.'
      : 'Quellen kopiert. Unreal baut das Plugin beim nächsten Build des Projekts mit.',
  );
}

// ---- 3. Tests -----------------------------------------------------------------------------------

if (values.test) {
  console.log('\n== Tests des Plugins im Editor');
  if (!existsSync(engine.editorCmd)) fail(`Editor nicht gefunden: ${engine.editorCmd}`, 2);
  const { code, output } = await runLogged(
    engine.editorCmd,
    [projectFile, '-ExecCmds=Automation RunTests BaseClassStudio; Quit', '-TestExit=Automation Test Queue Empty', '-unattended', '-nopause', '-nosplash', '-nullrhi', '-stdout', '-FullStdOutLogOutput'],
    testLog,
  );
  const results = [...output.matchAll(/Test Completed\. Result=\{(\w+)\} Name=\{([^}]*)\} Path=\{([^}]*)\}/g)].map((m) => ({ result: m[1], path: m[3] }));
  const failed = results.filter((r) => !/^(Success|Passed)$/i.test(r.result));
  console.log(`\n${results.length} Tests gelaufen, ${failed.length} fehlgeschlagen.`);
  for (const r of failed) console.log(`  ${r.path}: ${r.result}`);
  if (results.length === 0) fail(`Kein Test ist gelaufen (Exit ${code}). Ist das Plugin im Projekt geladen? Log: ${testLog}`);
  if (failed.length || code !== 0) fail(`Tests fehlgeschlagen (Exit ${code}). Log: ${testLog}`);
  console.log('Alle Tests des Plugins bestanden.');
}
