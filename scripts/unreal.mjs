#!/usr/bin/env node
/**
 * Unreal-Projekt aus der Kommandozeile bauen und starten. Läuft unter Windows, macOS und Linux.
 *
 *   pnpm unreal <befehl> [projekt] [optionen]
 *
 *   pnpm unreal all "C:\Unreal\ShipTest\ShipTest.uproject"
 *   pnpm unreal build                                         Projekt vom letzten Aufruf
 *   pnpm unreal start
 *
 * Befehle:
 *   info          Zeigt Projekt, Engine, Editor-Target und ob der Editor läuft
 *   projectfiles  Projektdateien für die IDE erzeugen (Visual Studio unter Windows, Xcode unter macOS)
 *   build         Editor-Target bauen (<Projekt>Editor Win64|Mac Development), Log in out/unreal/
 *   start         Editor mit dem Projekt starten, losgelöst vom Skript
 *   stop          Editor über das Plugin schließen und warten, bis er weg ist
 *   all           stop, projectfiles, build, start: alles bis zum offenen Editor
 *
 * Argumente:
 *   projekt       Projektordner oder .uproject-Datei. Wird in out/update-tool.json gemerkt (dieselbe Datei
 *                 wie bei update-tool.mjs) und beim nächsten Aufruf ohne Projekt wieder benutzt.
 *
 * Optionen:
 *   --engine <ordner>   Unreal-Installation. Sonst Umgebungsvariable UE_ROOT, sonst die Engine aus der
 *                       EngineAssociation der .uproject (Epic Games Launcher oder selbst gebaut).
 *   --config <name>     Build-Konfiguration, Standard: Development
 *   --no-projectfiles   Bei "all" keine Projektdateien erzeugen (spart ein paar Sekunden)
 *
 * Beendet sich mit 0 bei Erfolg, 1 bei einem fehlgeschlagenen Build, 2 bei falscher Einrichtung.
 */
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { parseArgs } from 'node:util';
import { askRetry, runningEditorPid } from './lib/plugin-install.mjs';
import { blockedByLiveCoding, buildArgs, findEngine, findProjectFile, projectFilesArgs, readProject, runLogged, startEditor, UnrealSetupError } from './lib/unreal.mjs';

const PLUGIN = 'BaseClassStudio';
const COMMANDS = ['info', 'projectfiles', 'build', 'start', 'stop', 'all'];
const root = join(dirname(fileURLToPath(import.meta.url)), '..');
// BCS_OUT nur für Tests: dann bleiben Merkdatei und Logs des Benutzers unberührt.
const outDir = process.env.BCS_OUT || join(root, 'out');
const memoryFile = join(outDir, 'update-tool.json');

const { values, positionals } = parseArgs({
  // pnpm reicht ein vorangestelltes "--" je nach Version mit durch
  args: process.argv.slice(2).filter((a) => a !== '--'),
  allowPositionals: true,
  options: {
    engine: { type: 'string' },
    config: { type: 'string', default: 'Development' },
    'no-projectfiles': { type: 'boolean', default: false },
    help: { type: 'boolean', short: 'h', default: false },
  },
});

function fail(message, code = 1) {
  console.error(`\nAbgebrochen: ${message}`);
  process.exit(code);
}

const [command, projectArg] = positionals;
if (values.help || !command) {
  console.log(readFileSync(fileURLToPath(import.meta.url), 'utf8').split('*/')[0].replace(/^#!.*\n\/\*\*\n?/, '').replace(/^ \* ?/gm, ''));
  process.exit(command || values.help ? 0 : 2);
}
if (!COMMANDS.includes(command)) fail(`Unbekannter Befehl "${command}". Möglich: ${COMMANDS.join(', ')}.`, 2);

// ---- Projekt und Engine -------------------------------------------------------------------------

let input = projectArg;
if (!input && existsSync(memoryFile)) {
  try {
    input = JSON.parse(readFileSync(memoryFile, 'utf8')).project;
    if (input) console.log(`Projekt vom letzten Aufruf: ${input}`);
  } catch {
    // Kaputte Merkdatei: so behandeln, als gäbe es keine.
  }
}
if (!input) fail(`Kein Projekt angegeben. Beispiel:\n  pnpm unreal ${command} "<Pfad>/ShipTest/ShipTest.uproject"`, 2);

let project;
let engine;
try {
  project = readProject(findProjectFile(input));
  // stop braucht keine Engine. So klappt es auch, wenn die Engine woanders liegt als gedacht.
  if (command !== 'stop') engine = findEngine(values.engine, `pnpm unreal ${command}`, { association: project.engineAssociation });
} catch (error) {
  // info zeigt, was es weiß, auch ohne Engine.
  if (command === 'info' && project && error instanceof UnrealSetupError) console.log(`${error.message}\n`);
  else if (error instanceof UnrealSetupError) fail(error.message, 2);
  else throw error;
}
mkdirSync(dirname(memoryFile), { recursive: true });
writeFileSync(memoryFile, `${JSON.stringify({ project: project.file }, null, 2)}\n`, 'utf8');

const logDir = join(outDir, 'unreal');
const editorPid = () => runningEditorPid(project.dir, PLUGIN);

// ---- Schritte -----------------------------------------------------------------------------------

function info() {
  console.log(`Projekt:        ${project.file}`);
  console.log(`Engine-Version: ${project.engineAssociation || '(nicht gesetzt)'}`);
  if (engine) console.log(`Engine:         ${engine.engineDir} (${engine.platformName}, ${engine.target})`);
  console.log(`Editor-Target:  ${project.editorTarget ?? '(keins, reines Blueprint-Projekt)'}`);
  const pid = editorPid();
  console.log(`Editor:         ${pid ? `läuft (Prozess ${pid})` : 'läuft nicht'}`);
}

async function projectFiles() {
  if (!project.editorTarget) return console.log('\n== Projektdateien: übersprungen, das Projekt hat keinen C++-Code.');
  console.log(`\n== Projektdateien erzeugen (${engine.platformName === 'macOS' ? 'Xcode' : engine.platformName === 'Windows' ? 'Visual Studio' : 'IDE'})`);
  const logFile = join(logDir, `${project.name}-projectfiles.log`);
  const { code } = await runLogged(engine.buildScript, projectFilesArgs(project.file), logFile);
  if (code !== 0) fail(`Projektdateien ließen sich nicht erzeugen (Exit ${code}). Log: ${logFile}`);
}

async function summarize(output) {
  // Der Parser liegt in @bcs/core. Ist das Paket nicht gebaut, gibt es eben keine Zusammenfassung.
  const coreIndex = join(root, 'packages', 'core', 'dist', 'index.js');
  if (!existsSync(coreIndex)) return;
  const { parseBuildOutput } = await import(pathToFileURL(coreIndex).href);
  const messages = parseBuildOutput(output);
  const errors = messages.filter((m) => m.severity === 'error');
  if (!errors.length) return;
  console.log(`\n== ${errors.length} Fehler`);
  for (const m of errors.slice(0, 20)) console.log(`  ${m.file ? `${m.file}${m.line ? `:${m.line}` : ''}  ` : ''}${m.code ? `${m.code} ` : ''}${m.message}`);
  if (errors.length > 20) console.log(`  … und ${errors.length - 20} weitere`);
}

async function build() {
  if (!project.editorTarget) return console.log('\n== Build: übersprungen, das Projekt hat keinen C++-Code.');
  const pid = editorPid();
  if (pid) console.log(`\nHinweis: Der Editor läuft (Prozess ${pid}). Ist Live Coding an, lehnt Unreal den Build ab. Dann erst "pnpm unreal stop".`);
  console.log(`\n== Build ${project.editorTarget} (${engine.target}, ${values.config})`);
  console.log(`Engine: ${engine.engineDir}`);
  const logFile = join(logDir, `${project.name}-build.log`);
  let { code, output } = await runLogged(engine.buildScript, buildArgs(project, engine, values.config), logFile);
  while (code !== 0 && blockedByLiveCoding(output)) {
    console.log('\nUnreal baut nicht, solange ein Editor mit Live Coding offen ist. Das gilt auch für ein anderes Projekt mit derselben Engine.');
    console.log('Bitte alle Unreal-Editoren schließen.');
    if (!(await askRetry('Alle Editoren geschlossen?'))) break;
    ({ code, output } = await runLogged(engine.buildScript, buildArgs(project, engine, values.config), logFile));
  }
  await summarize(output);
  if (code !== 0) fail(`Build fehlgeschlagen (Exit ${code}). Log: ${logFile}`);
  console.log(`\nBuild erfolgreich. Log: ${logFile}`);
}

function start() {
  const pid = editorPid();
  if (pid) return console.log(`\n== Editor läuft schon (Prozess ${pid}).`);
  console.log('\n== Editor starten');
  try {
    const started = startEditor(engine, project.file);
    console.log(`Editor gestartet (Prozess ${started}). Die App verbindet sich von selbst, sobald das Plugin bereit ist.`);
  } catch (error) {
    if (error instanceof UnrealSetupError) fail(error.message, 2);
    throw error;
  }
}

/** Fragt das Plugin über die Brücke, ob es den Editor schließt. `false`, wenn das nicht geht. */
async function requestClose() {
  const protocolIndex = join(root, 'packages', 'protocol', 'dist', 'index.js');
  const sessionFile = join(project.dir, 'Saved', PLUGIN, 'session.json');
  if (!existsSync(protocolIndex) || !existsSync(sessionFile) || typeof WebSocket === 'undefined') return false;
  const { BridgeClient } = await import(pathToFileURL(protocolIndex).href);
  const client = new BridgeClient({
    appVersion: 'pnpm unreal',
    reconnect: false,
    credentials: () => {
      const { port, token } = JSON.parse(readFileSync(sessionFile, 'utf8').replace(/^\uFEFF/, ''));
      return { port, token };
    },
  });
  try {
    await client.connect();
    const { accepted } = await client.request('editor.requestRestart', { reason: 'pnpm unreal' });
    return accepted;
  } catch (error) {
    console.log(`Das Plugin hat abgelehnt: ${error.message}`);
    return false;
  } finally {
    client.close();
  }
}

async function stop() {
  let pid = editorPid();
  if (!pid) return console.log('\n== Editor läuft nicht.');
  console.log(`\n== Editor schließen (Prozess ${pid})`);
  const asked = await requestClose();
  if (asked) console.log('Das Plugin schließt den Editor. Ungespeicherte Änderungen fragt der Editor ab.');
  // Bis zu drei Minuten warten. Der Editor fragt vielleicht nach ungespeicherten Änderungen.
  const until = Date.now() + 180_000;
  while (asked && pid && Date.now() < until) {
    await new Promise((r) => setTimeout(r, 1000));
    pid = editorPid();
  }
  while (pid) {
    console.log(`\nDer Editor läuft noch (Prozess ${pid}). Bitte selbst schließen.`);
    if (!(await askRetry('Editor geschlossen?'))) fail('Der Editor läuft noch.');
    pid = editorPid();
  }
  console.log('Editor geschlossen.');
}

// ---- Ablauf -------------------------------------------------------------------------------------

if (command === 'info') info();
if (command === 'projectfiles') await projectFiles();
if (command === 'build') await build();
if (command === 'start') start();
if (command === 'stop') await stop();
if (command === 'all') {
  await stop();
  if (!values['no-projectfiles']) await projectFiles();
  await build();
  start();
}
