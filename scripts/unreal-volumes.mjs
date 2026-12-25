#!/usr/bin/env node
/**
 * Volumen (VDB) in Unreal auch weit weg vom Weltursprung sauber zeichnen. Läuft unter Windows, macOS und Linux.
 *
 *   pnpm unreal:volumes <befehl> [projekt] [optionen]
 *
 * Befehle:
 *   status        Zeigt, ob die Shader der Engine angepasst sind
 *   apply         Passt vier Shader-Dateien der Engine an und legt die Originale als Sicherung daneben
 *   restore       Stellt die Originale wieder her
 *
 * Die Anpassung gilt für alle Projekte dieser Engine auf diesem Rechner. Ein Update der Engine überschreibt
 * sie, danach apply wiederholen. Den Editor vorher schließen: Er übersetzt die Shader beim nächsten Start neu.
 *
 * Argumente:
 *   projekt       Projektordner oder .uproject-Datei, nur um die passende Engine zu finden. Ohne Angabe das
 *                 Projekt vom letzten Aufruf von "pnpm unreal", sonst der Standardort der Engine.
 *
 * Optionen:
 *   --engine <ordner>   Unreal-Installation. Sonst Umgebungsvariable UE_ROOT, sonst die Engine des Projekts.
 *
 * Beendet sich mit 0 bei Erfolg, 2 bei falscher Einrichtung oder wenn die Shader nicht passen.
 */
import { existsSync, readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { findEngine, findProjectFile, readProject, UnrealSetupError } from './lib/unreal.mjs';
import { applyVolumeShader, restoreVolumeShader, shaderDir, volumeShaderStatus } from './lib/volume-shader.mjs';

const COMMANDS = ['status', 'apply', 'restore'];
const STATUS = {
  original: 'Original von Epic, nicht angepasst',
  applied: 'angepasst',
  outdated: 'angepasst mit einem älteren Stand, bitte "pnpm unreal:volumes apply" wiederholen',
  partial: 'nur teilweise angepasst, z. B. nach einem Update der Engine, bitte "pnpm unreal:volumes apply" wiederholen',
};
// BCS_OUT nur für Tests, wie bei unreal.mjs.
const outDir = process.env.BCS_OUT || join(dirname(fileURLToPath(import.meta.url)), '..', 'out');

const { values, positionals } = parseArgs({
  // pnpm reicht ein vorangestelltes "--" je nach Version mit durch
  args: process.argv.slice(2).filter((a) => a !== '--'),
  allowPositionals: true,
  options: { engine: { type: 'string' }, help: { type: 'boolean', short: 'h', default: false } },
});

function fail(message) {
  console.error(`\nAbgebrochen: ${message}`);
  process.exit(2);
}

const [command, projectArg] = positionals;
if (values.help || !command) {
  console.log(readFileSync(fileURLToPath(import.meta.url), 'utf8').split('*/')[0].replace(/^#!.*\n\/\*\*\n?/, '').replace(/^ \* ?/gm, ''));
  process.exit(values.help ? 0 : 2);
}
if (!COMMANDS.includes(command)) fail(`Unbekannter Befehl "${command}". Möglich: ${COMMANDS.join(', ')}.`);

/** EngineAssociation des Projekts. Ein gemerktes Projekt, das es nicht mehr gibt, zählt nicht. */
function association() {
  if (projectArg) return readProject(findProjectFile(projectArg)).engineAssociation;
  try {
    return readProject(findProjectFile(JSON.parse(readFileSync(join(outDir, 'update-tool.json'), 'utf8')).project)).engineAssociation;
  } catch {
    return undefined;
  }
}

let engineDir;
try {
  // Ein falsch getippter Ordner darf nicht dazu führen, dass eine andere Engine geändert wird.
  if (values.engine && !existsSync(shaderDir(values.engine))) fail(`Keine Unreal-Installation mit Volumen-Shadern: ${values.engine}`);
  engineDir = values.engine ?? findEngine(undefined, `pnpm unreal:volumes ${command}`, { association: association() }).engineDir;
  console.log(`Engine:  ${engineDir}`);

  if (command === 'apply') {
    if (volumeShaderStatus(engineDir) === 'applied') console.log('Die Shader sind schon angepasst.');
    else {
      for (const file of applyVolumeShader(engineDir)) console.log(`  angepasst: ${file}`);
      console.log('\nEditor jetzt neu starten. Der erste Start übersetzt die Volumen-Shader neu und dauert länger.');
    }
  } else if (command === 'restore') {
    const files = restoreVolumeShader(engineDir);
    for (const file of files) console.log(`  wiederhergestellt: ${file}`);
    console.log(files.length ? '\nEditor jetzt neu starten.' : 'Die Shader waren nicht angepasst.');
  }
  console.log(`Shader:  ${STATUS[volumeShaderStatus(engineDir)]}`);
} catch (error) {
  if (error instanceof UnrealSetupError) {
    fail(/Mal gefunden/.test(error.message) ? `Diese Engine hat andere Shader als 5.8.0 bis 5.8.4. Nichts wurde geändert.\n${error.message}` : error.message);
  }
  if (['EACCES', 'EPERM', 'EROFS'].includes(error.code)) {
    const how = process.platform === 'win32' ? 'Terminal mit "Als Administrator ausführen" öffnen' : 'Dem eigenen Benutzer Schreibrechte auf den Ordner geben';
    fail(`Keine Schreibrechte: ${error.path}\n${how} und den Befehl wiederholen.`);
  }
  throw error;
}
