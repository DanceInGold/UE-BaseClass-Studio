#!/usr/bin/env node
/**
 * Startet das Gebäude-Studio, die App für alle Bausätze, Module und Häuser. Windows, macOS und Linux.
 *
 *   pnpm kits                                        Projekt vom letzten Aufruf
 *   pnpm kits "C:\Unreal\ShipTest\ShipTest.uproject"
 *   pnpm kits:build                                  nur neu bauen
 *
 *   projekt    Projektordner oder .uproject-Datei. Dort liegt die Bibliothek (BuildingLibrary).
 *   --build    Neu bauen und nicht starten
 *
 * Beim ersten Mal baut das Skript die App, das dauert einige Minuten und braucht Rust (https://rustup.rs).
 */
import { spawn, spawnSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { findProjectFile } from './lib/unreal.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const { values, positionals } = parseArgs({
  args: process.argv.slice(2).filter((a) => a !== '--'),
  allowPositionals: true,
  options: { build: { type: 'boolean', default: false }, help: { type: 'boolean', short: 'h', default: false } },
});
if (values.help) {
  console.log(readFileSync(fileURLToPath(import.meta.url), 'utf8').split('*/')[0].replace(/^#!.*\n\/\*\*\n?/, '').replace(/^ \* ?/gm, ''));
  process.exit(0);
}

const release = join(root, 'app', 'src-tauri', 'target', 'release');
const program = {
  win32: join(release, 'bcs-kits.exe'),
  darwin: join(release, 'bundle', 'macos', 'BCS Gebaeude-Studio.app', 'Contents', 'MacOS', 'bcs-kits'),
}[process.platform] ?? join(release, 'bcs-kits');

let args = [];
if (positionals[0]) {
  try {
    args = ['--project', dirname(findProjectFile(positionals[0]))];
  } catch (error) {
    console.error(`\nAbgebrochen: ${error.message}`);
    process.exit(2);
  }
}

if (values.build || !existsSync(program)) {
  // pnpm ist unter Windows eine .cmd-Datei und braucht dort die Shell. Die Argumente enthalten keine Leerzeichen.
  const run = (...command) => {
    const result = spawnSync('pnpm', command, { cwd: root, stdio: 'inherit', shell: process.platform === 'win32' });
    if (result.error || result.status !== 0) {
      console.error('\nDas Gebäude-Studio ließ sich nicht bauen. Ist Rust installiert (https://rustup.rs) und die App geschlossen?');
      process.exit(1);
    }
  };
  run('build:packages');
  run('--filter', '@bcs/kit-app', 'tauri', 'build', ...(process.platform === 'darwin' ? ['--bundles', 'app'] : ['--no-bundle']));
}
if (!values.build) {
  spawn(program, args, { detached: true, stdio: 'ignore' }).unref();
  console.log('Gebäude-Studio gestartet.');
}
