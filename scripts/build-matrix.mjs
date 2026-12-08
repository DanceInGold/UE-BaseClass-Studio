#!/usr/bin/env node
/**
 * Build-Testmatrix (NFR-01): erzeugt alle Kombinationen und baut sie mit Unreal Engine.
 * Läuft unter Windows, macOS und Linux.
 *
 *   pnpm build:matrix --engine "<Ordner der Unreal-Installation>"
 *
 * Ablauf:
 *   1. Erzeugt mit @bcs/core alle Klassen der Testmatrix nach tests/matrix/Source/BcsMatrix/Matrix.
 *   2. Baut das Editor-Target von tests/matrix/BcsMatrix.uproject mit UnrealBuildTool.
 *   3. Schlägt fehl bei Compiler-Fehlern und bei Warnungen aus den erzeugten Dateien.
 *
 * Optionen:
 *   --engine <ordner>   Unreal-Installation. Sonst Umgebungsvariable UE_ROOT, sonst der Standardort
 *                       des Epic Games Launchers.
 *   --config <name>     Build-Konfiguration, Standard: Development
 *   --generate-only     Nur die Dateien erzeugen, nicht bauen (braucht kein Unreal)
 */
import { spawn } from 'node:child_process';
import { createWriteStream, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { parseArgs } from 'node:util';

const ENGINE_VERSION = '5.8';
const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const projectFile = join(root, 'tests', 'matrix', 'BcsMatrix.uproject');
const outDir = join(root, 'tests', 'matrix', 'Source', 'BcsMatrix', 'Matrix');
const logFile = join(root, 'tests', 'matrix', 'build.log');

const { values } = parseArgs({
  // pnpm reicht ein vorangestelltes "--" je nach Version mit durch
  args: process.argv.slice(2).filter((a) => a !== '--'),
  options: {
    engine: { type: 'string' },
    config: { type: 'string', default: 'Development' },
    'generate-only': { type: 'boolean', default: false },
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

/** Was je Betriebssystem anders ist: Standardort der Engine, Build-Skript und Zielplattform. */
const PLATFORMS = {
  win32: {
    name: 'Windows',
    target: 'Win64',
    script: ['Engine', 'Build', 'BatchFiles', 'Build.bat'],
    defaults: [`C:\\Program Files\\Epic Games\\UE_${ENGINE_VERSION}`],
  },
  darwin: {
    name: 'macOS',
    target: 'Mac',
    script: ['Engine', 'Build', 'BatchFiles', 'Mac', 'Build.sh'],
    defaults: [`/Users/Shared/Epic Games/UE_${ENGINE_VERSION}`],
  },
  linux: {
    name: 'Linux',
    target: 'Linux',
    script: ['Engine', 'Build', 'BatchFiles', 'Linux', 'Build.sh'],
    defaults: [],
  },
};

// ---- 1. Matrix erzeugen -------------------------------------------------------------------------

const coreDist = join(root, 'packages', 'core', 'dist');
if (!existsSync(join(coreDist, 'index.js'))) {
  fail('packages/core ist nicht gebaut. Erst: pnpm --filter @bcs/core build (oder gleich: pnpm build:matrix)', 2);
}
const core = await import(pathToFileURL(join(coreDist, 'index.js')).href);
const nodeCore = await import(pathToFileURL(join(coreDist, 'node.js')).href);

console.log('== Matrix erzeugen');
const { catalog, issues } = nodeCore.loadCatalogFromDirs([join(root, 'presets')]);
if (issues.some((i) => i.severity === 'error')) fail('Katalog ungültig. Erst: pnpm validate:presets', 2);

const project = core.buildMatrixProject(catalog, 'BcsMatrix');
const result = core.generateProject(catalog, project);
const errors = result.issues.filter((i) => i.severity === 'error');
if (errors.length) fail(`Generator meldet Fehler:\n${errors.map((e) => `  ${e.className ?? ''} ${e.message}`).join('\n')}`);

rmSync(outDir, { recursive: true, force: true });
mkdirSync(outDir, { recursive: true });
writeFileSync(join(outDir, 'matrix.bcsproj'), JSON.stringify(project, null, 2) + '\n');
// In der Matrix gehört alles dem Tool, auch die "eigenen" Klassen: jede Runde schreibt sie neu.
const report = nodeCore.writeFiles(outDir, result.files.map((f) => ({ ...f, owner: 'tool' })));
console.log(`${project.classes.length} Klassen, ${report.written.length} Dateien in ${outDir}`);

if (values['generate-only']) process.exit(0);

// ---- 2. Mit Unreal bauen ------------------------------------------------------------------------

const platform = PLATFORMS[process.platform];
if (!platform) fail(`Betriebssystem ${process.platform} wird nicht unterstützt.`, 2);

const candidates = [values.engine, process.env.UE_ROOT, ...platform.defaults].filter(Boolean);
const engineDir = candidates.find((dir) => existsSync(join(dir, ...platform.script)));
if (!engineDir) {
  fail(
    [
      `Unreal Engine ${ENGINE_VERSION} nicht gefunden (${platform.name}).`,
      candidates.length ? `Gesucht in:\n${candidates.map((c) => `  ${c}`).join('\n')}` : 'Kein Standardort für dieses Betriebssystem bekannt.',
      'Ordner der Installation angeben:',
      '  pnpm build:matrix --engine "<Ordner>"',
      'oder die Umgebungsvariable UE_ROOT setzen.',
    ].join('\n'),
    2,
  );
}
const buildScript = join(engineDir, ...platform.script);
const args = ['BcsMatrixEditor', platform.target, values.config, `-Project=${projectFile}`, '-WaitMutex', '-NoHotReload'];

console.log(`\n== Unreal-Build (${platform.name}, ${values.config})`);
console.log(`Engine: ${engineDir}`);

/** Startet das Build-Skript, zeigt die Ausgabe und schreibt sie zusätzlich ins Log. */
function runBuild() {
  return new Promise((resolve, reject) => {
    const quote = (s) => `"${s}"`;
    // .bat-Dateien startet Node unter Windows nur über cmd.exe. Unter macOS und Linux über bash,
    // damit es auch klappt, wenn dem Skript das Ausführungsrecht fehlt.
    const child = process.platform === 'win32'
      ? spawn('cmd.exe', ['/d', '/s', '/c', `"${[buildScript, ...args].map(quote).join(' ')}"`], { windowsVerbatimArguments: true })
      : spawn('bash', [buildScript, ...args]);
    const log = createWriteStream(logFile);
    let output = '';
    for (const stream of [child.stdout, child.stderr]) {
      stream.on('data', (chunk) => {
        process.stdout.write(chunk);
        log.write(chunk);
        output += chunk.toString();
      });
    }
    child.on('error', reject);
    child.on('close', (code) => log.end(() => resolve({ code: code ?? 1, output })));
  });
}

const { code, output } = await runBuild();

// ---- 3. Auswerten -------------------------------------------------------------------------------

const warnings = output.split(/\r?\n/).filter((line) => /Matrix[\\/].*\bwarning\b/i.test(line));
if (warnings.length) console.log(`\n== Warnungen in erzeugtem Code:\n${warnings.join('\n')}`);
if (code !== 0) fail(`Unreal-Build fehlgeschlagen (Exit ${code}). Log: ${logFile}`);
if (warnings.length) fail(`Build erfolgreich, aber mit ${warnings.length} Warnungen im erzeugten Code. Log: ${logFile}`);
console.log('\nAlle Kombinationen bauen ohne Fehler und Warnungen.');
