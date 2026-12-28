#!/usr/bin/env node
/**
 * Holt einen Stand des Tools und legt das Plugin in ein Unreal-Projekt. Läuft unter Windows, macOS und Linux.
 *
 *   node update-tool.mjs [branch] [projekt] [optionen für build:plugin]
 *
 *   node update-tool.mjs main "C:\Unreal\ShipTest\ShipTest.uproject"
 *   node update-tool.mjs claude/project-thread-abc123 "/Users/name/Unreal/ShipTest/ShipTest.uproject"
 *   node update-tool.mjs claude/project-thread-abc123          Projekt vom letzten Aufruf
 *   node update-tool.mjs                                       main und Projekt vom letzten Aufruf
 *
 * Ablauf, bricht beim ersten Fehler ab:
 *   1. git fetch origin, auf den Branch wechseln und auf den Stand von GitHub bringen
 *   2. pnpm install
 *   3. pnpm build:packages
 *   4. pnpm build:plugin --install "<projekt>"   (Editor vorher schließen)
 *      Liegt die lebendige Welt (Plugins/BcsLivingWorld) im Projekt, kommt auch ihr neuer Stand mit. Zum ersten Mal: --living-world
 *   5. Desktop-App neu bauen (pnpm desktop:build ohne Installer), damit neue Presets darin auftauchen,
 *      dazu das Gebäude-Studio (pnpm kits:build), wenn die lebendige Welt im Projekt liegt.
 *      Braucht Rust (cargo). Fehlt es, wird der Schritt mit Hinweis übersprungen. Beide Apps vorher schließen.
 *   6. mit --build: pnpm unreal build "<projekt>"  (Projekt bauen, schließt vorher den Editor)
 *   7. mit --start: pnpm unreal start "<projekt>"  (Editor öffnen)
 *
 *   node update-tool.mjs main "<projekt>" --build --start    alles bis zum offenen Editor
 *   node update-tool.mjs --build --start                     dasselbe mit main und dem Projekt vom letzten Aufruf
 *
 * Argumente:
 *   branch    Branch auf GitHub, Standard: main
 *   projekt   Projektordner oder .uproject-Datei. Wird in out/update-tool.json gemerkt und beim nächsten
 *             Aufruf ohne Projekt wieder benutzt.
 *
 * Alles ab dem dritten Argument geht an build:plugin, z. B. --engine "<Ordner>", --skip-build oder --test.
 * Mit --no-plugin entfällt Schritt 4, mit --no-desktop Schritt 5. --build, --start und --no-desktop gehen nicht
 * an build:plugin, ebenso --living-world (lebendige Welt dazunehmen) und --no-living-world (ihren Stand lassen, wie er ist).
 *
 * Fehlt diese Datei auf einem älteren Branch, erst "git switch main" ausführen und dann das Skript starten.
 */
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = dirname(fileURLToPath(import.meta.url));
const memoryFile = join(root, 'out', 'update-tool.json');
const isWindows = process.platform === 'win32';

function fail(message) {
  console.error(`\nAbgebrochen: ${message}`);
  process.exit(1);
}

/** Startet ein Programm im Repo-Ordner und gibt die Ausgabe direkt weiter. */
function run(label, command, args, { capture = false, shell = false, hint = '' } = {}) {
  if (label) console.log(`\n== ${label}\n> ${[command, ...args].join(' ')}`);
  const result = spawnSync(command, args, { cwd: root, stdio: capture ? ['ignore', 'pipe', 'inherit'] : 'inherit', encoding: 'utf8', shell });
  if (result.error) fail(`${command} ließ sich nicht starten (${result.error.code ?? result.error.message}). Ist es installiert und im PATH?`);
  if (result.status !== 0) fail(`${[command, ...args].join(' ')} ist fehlgeschlagen (Exit ${result.status}).${hint ? `\n${hint}` : ''}`);
  return capture ? result.stdout.trim() : '';
}

const git = (args, opts) => run(opts?.quiet ? '' : `git ${args[0]}`, 'git', args, { capture: opts?.capture });
// pnpm ist unter Windows eine .cmd-Datei und braucht dort die Shell. Die Argumente enthalten keine Leerzeichen.
const pnpm = (args, opts) => run(`pnpm ${args.join(' ')}`, 'pnpm', args, { shell: isWindows, ...opts });

// ---- Argumente ----------------------------------------------------------------------------------

const args = process.argv.slice(2).filter((a) => a !== '--');
if (args.includes('-h') || args.includes('--help')) {
  console.log(readFileSync(fileURLToPath(import.meta.url), 'utf8').split('*/')[0].replace(/^#!.*\n\/\*\*\n?/, '').replace(/^ \* ?/gm, ''));
  process.exit(0);
}
const noPlugin = args.includes('--no-plugin');
const noDesktop = args.includes('--no-desktop');
const doBuild = args.includes('--build');
const doStart = args.includes('--start');
const wantsLivingWorld = args.includes('--living-world');
const noLivingWorld = args.includes('--no-living-world');
const positional = [];
while (args.length && !args[0].startsWith('--') && positional.length < 2) positional.push(args.shift());
const OWN = new Set(['--no-plugin', '--no-desktop', '--build', '--start', '--living-world', '--no-living-world']);
const pluginArgs = args.filter((a) => !OWN.has(a));
// --engine gilt auch für pnpm unreal.
const engineAt = pluginArgs.indexOf('--engine');
const engineArgs = engineAt >= 0 && pluginArgs[engineAt + 1] ? ['--engine', pluginArgs[engineAt + 1]] : [];

const branch = positional[0] || 'main';
let project = positional[1];
if (!project && existsSync(memoryFile)) {
  try {
    project = JSON.parse(readFileSync(memoryFile, 'utf8')).project;
    if (project && !noPlugin) console.log(`Projekt vom letzten Aufruf: ${project}`);
  } catch {
    // Kaputte Merkdatei: so behandeln, als gäbe es keine.
  }
}
if (!project && (doBuild || doStart)) fail('--build und --start brauchen ein Projekt.');
if (!project && !noPlugin) {
  fail('Kein Projekt angegeben. Beispiel:\n  node update-tool.mjs main "<Pfad>/ShipTest/ShipTest.uproject"');
}
if (project && (!noPlugin || doBuild || doStart || wantsLivingWorld)) {
  project = resolve(project);
  if (!existsSync(project)) fail(`Projekt nicht gefunden: ${project}`);
}

// ---- 1. Git ---------------------------------------------------------------------------------------

const dirty = git(['status', '--porcelain', '--untracked-files=no'], { capture: true, quiet: true });
if (dirty) {
  fail(`Im Repo gibt es ungespeicherte Änderungen:\n${dirty}\nErst "git stash" ausführen (später "git stash pop") oder die Änderungen verwerfen.`);
}

const before = git(['rev-parse', 'HEAD'], { capture: true, quiet: true });
git(['fetch', 'origin']);
const remoteRef = `refs/remotes/origin/${branch}`;
if (spawnSync('git', ['show-ref', '--verify', '--quiet', remoteRef], { cwd: root }).status !== 0) {
  fail(`Den Branch "${branch}" gibt es auf GitHub nicht. Namen aus dem PR genau übernehmen.`);
}
// switch legt beim ersten Mal einen lokalen Branch an, der origin/<branch> folgt.
git(['switch', branch]);
// Statt "git pull": funktioniert auch, wenn der lokale Branch noch keinem Branch auf GitHub folgt.
git(['branch', '--quiet', `--set-upstream-to=origin/${branch}`], { quiet: true });
git(['merge', '--ff-only', `origin/${branch}`]);
const after = git(['rev-parse', 'HEAD'], { capture: true, quiet: true });

// ---- 2. bis 4. pnpm --------------------------------------------------------------------------------

// Mit --build ist der Editor vorher zu: Er hält sonst die Dateien der Plugins fest.
if (doBuild) run('Editor schließen', process.execPath, [join(root, 'scripts', 'unreal.mjs'), 'stop', project, ...engineArgs]);
pnpm(['install']);
pnpm(['build:packages']);
if (!noPlugin) {
  mkdirSync(dirname(memoryFile), { recursive: true });
  writeFileSync(memoryFile, `${JSON.stringify({ project }, null, 2)}\n`, 'utf8');
  // Direkt mit Node statt über pnpm, damit Pfade mit Leerzeichen unter Windows nicht an der Shell scheitern.
  run(`pnpm build:plugin --install "${project}"${pluginArgs.length ? ' ' + pluginArgs.join(' ') : ''}`, process.execPath, [join(root, 'scripts', 'build-plugin.mjs'), '--install', project, ...pluginArgs]);
}
const projectDir = project && (project.endsWith('.uproject') ? dirname(project) : project);
const livingWorld = !noLivingWorld && (wantsLivingWorld || (!noPlugin && existsSync(join(projectDir, 'Plugins', 'BcsLivingWorld'))));
if (livingWorld) {
  if (!project) fail('--living-world braucht ein Projekt.');
  // Nur kopieren, gebaut und gestartet wird unten zusammen mit allem anderen
  run(`pnpm living-world "${project}" --copy-only`, process.execPath, [join(root, 'scripts', 'living-world.mjs'), project, '--copy-only']);
}

// ---- 5. Desktop-App ------------------------------------------------------------------------------
// Die Presets sind beim Bauen fest in die App eingebaut. Ohne neuen Build zeigt die Desktop-App den alten Stand.

/** Ist Rust installiert? Ohne cargo lässt sich die Desktop-App nicht bauen. */
function hasCargo() {
  const result = spawnSync('cargo', ['--version'], { stdio: 'ignore' });
  return !result.error && result.status === 0;
}

let desktop = noDesktop ? 'abgewählt' : 'gebaut';
if (!noDesktop) {
  if (!hasCargo()) {
    desktop = 'übersprungen';
    console.log('\n== Desktop-App übersprungen: Rust (cargo) fehlt.');
    console.log('   Die Desktop-App zeigt neue Presets erst nach einem neuen Build. Rust installieren: https://rustup.rs');
    console.log('   Danach erneut aufrufen, oder mit --no-desktop diesen Schritt abwählen. Im Browser (pnpm dev) gibt es die Presets sofort.');
  } else {
    // Ohne Installer, das spart Zeit und Downloads. Unter macOS das .app-Paket, das "App öffnen" im Editor startet.
    const bundle = process.platform === 'darwin' ? ['--bundles', 'app'] : ['--no-bundle'];
    pnpm(['--filter', '@bcs/app', 'tauri', 'build', ...bundle], {
      hint: 'Läuft die Desktop-App noch? Erst schließen und erneut aufrufen. Mit --no-desktop lässt sich der Schritt abwählen.',
    });
    if (livingWorld) {
      pnpm(['--filter', '@bcs/kit-app', 'tauri', 'build', ...bundle], {
        hint: 'Läuft das Gebäude-Studio noch? Erst schließen und erneut aufrufen. Mit --no-desktop lässt sich der Schritt abwählen.',
      });
    }
  }
}

// ---- 6. und 7. Bauen und Starten ------------------------------------------------------------------

const unreal = (command) => run(`pnpm unreal ${command} "${project}"`, process.execPath, [join(root, 'scripts', 'unreal.mjs'), command, project, ...engineArgs]);
if (doBuild) unreal('build');
if (doStart) unreal('start');

// ---- Zusammenfassung -------------------------------------------------------------------------------

console.log(`\n== Fertig: ${branch} (${after.slice(0, 7)})`);
const changed = before === after ? [] : git(['diff', '--name-only', before, after], { capture: true, quiet: true }).split('\n').filter(Boolean);
if (before === after) {
  console.log('Der Stand hat sich seit dem letzten Mal nicht geändert.');
} else {
  console.log(`${changed.length} Dateien geändert seit ${before.slice(0, 7)}.`);
  if (changed.some((f) => f.startsWith('presets/') || f.startsWith('packages/core/'))) {
    console.log('Presets oder Generator haben sich geändert: Code neu erzeugen (App "In Projekt schreiben" oder pnpm bcs generate), dann das Projekt bauen.');
  }
}
if (livingWorld) console.log('Lebendige Welt aktualisiert: Neue Modelle und Materialien baut der Editor beim nächsten Start selbst.');
if (desktop === 'gebaut') console.log('Desktop-App neu gebaut: "App öffnen" im Editor oder pnpm desktop startet sie mit den neuen Presets.');
else if (desktop === 'übersprungen') console.log('Desktop-App nicht neu gebaut (Rust fehlt): Sie zeigt noch den alten Stand der Presets.');
if (livingWorld && desktop === 'gebaut') console.log('Gebäude-Studio neu gebaut: pnpm kits startet es mit diesem Projekt.');
if (!doBuild) console.log(`Nächste Schritte: pnpm unreal all "${project ?? '<projekt>'}" (bauen und Editor öffnen), dann die App verbinden.`);
else if (!doStart) console.log('Nächster Schritt: pnpm unreal start, dann die App verbinden.');
