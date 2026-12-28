#!/usr/bin/env node
/**
 * Baut das Blender-Plugin "BCS Gebäude-Bausatz" und installiert es in Blender. Windows und macOS.
 *
 *   pnpm blender                                        Projekt vom letzten Aufruf
 *   pnpm blender "C:\Unreal\ShipTest\ShipTest.uproject"
 *   pnpm blender "/Users/name/Unreal/ShipTest" --blender "/Applications/Blender.app"
 *
 *   projekt        Projektordner oder .uproject-Datei. Steht danach im Plugin, dorthin gehen die Bausätze.
 *   --blender      Wo Blender liegt, wenn es nicht von allein gefunden wird
 *   --zip-only     Nur die Zip-Datei bauen (out/blender/), nicht installieren
 *
 * Braucht Blender 4.2 oder neuer. Blender vorher schließen.
 */
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { createZip } from '../packages/core/dist/index.js';
import { addonEntries, findBlender } from './lib/blender.mjs';
import { findProjectFile, readProject } from './lib/unreal.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const outDir = process.env.BCS_OUT || join(root, 'out');
const { values, positionals } = parseArgs({
  args: process.argv.slice(2).filter((a) => a !== '--'),
  allowPositionals: true,
  options: { blender: { type: 'string' }, 'zip-only': { type: 'boolean', default: false }, help: { type: 'boolean', short: 'h', default: false } },
});
if (values.help) {
  console.log(readFileSync(fileURLToPath(import.meta.url), 'utf8').split('*/')[0].replace(/^#!.*\n\/\*\*\n?/, '').replace(/^ \* ?/gm, ''));
  process.exit(0);
}

let input = positionals[0];
if (!input) {
  try {
    input = JSON.parse(readFileSync(join(outDir, 'update-tool.json'), 'utf8')).project;
  } catch {
    // Noch kein Aufruf oder kaputte Merkdatei: dann fragt das Plugin in Blender nach dem Projekt
  }
}
let project = null;
if (input) {
  try {
    project = readProject(findProjectFile(input)).dir;
    console.log(`Unreal-Projekt: ${project}`);
  } catch (error) {
    if (positionals[0]) {
      console.error(`\nAbgebrochen: ${error.message}`);
      process.exit(2);
    }
  }
}
if (!project) console.log('Kein Unreal-Projekt bekannt. In Blender unter "Übergeben" auswählen.');

const zip = join(outDir, 'blender', 'bcs_building_kit.zip');
mkdirSync(dirname(zip), { recursive: true });
writeFileSync(zip, createZip(addonEntries(join(root, 'blender', 'bcs_building_kit'), project)));
console.log(`Blender-Plugin gebaut: ${zip}`);
if (values['zip-only']) process.exit(0);

const byHand = 'Von Hand: die Zip-Datei mit der Maus in das offene Blender-Fenster ziehen und bestätigen.';
const blender = findBlender(values.blender);
if (!blender) {
  console.error(`\nBlender nicht gefunden${values.blender && !existsSync(values.blender) ? `: ${values.blender}` : ''}. Mit --blender "<Pfad>" angeben.\n${byHand}`);
  process.exit(1);
}
console.log(`Blender: ${blender}`);
const result = spawnSync(blender, ['--command', 'extension', 'install-file', '-r', 'user_default', '-e', zip], { encoding: 'utf8' });
const output = `${result.stdout ?? ''}${result.stderr ?? ''}`.trim();
if (result.error || result.status !== 0) {
  console.error(`${output}\n\nBlender hat das Plugin nicht angenommen${result.error ? ` (${result.error.message})` : ''}. Es braucht Blender 4.2 oder neuer.\n${byHand}`);
  process.exit(1);
}
console.log(`${output}\n\nFertig. In Blender: Taste N im 3D-Fenster, Reiter "BCS", dann "Beispiel einfügen".`);
