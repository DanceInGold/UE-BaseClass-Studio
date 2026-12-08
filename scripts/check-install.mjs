#!/usr/bin/env node
/**
 * Prüft vor dem Start der App, ob die installierten Pakete zu diesem Rechner passen.
 *
 * Vite baut mit rolldown, und rolldown bringt pro Betriebssystem und Prozessor ein eigenes natives
 * Paket mit. Fehlt das passende, bricht Vite mit einem langen Stacktrace ab ("Cannot find native
 * binding"). Dieses Skript fängt das ab und sagt, was zu tun ist.
 *
 *   node scripts/check-install.mjs
 */
import { existsSync } from 'node:fs';
import { createRequire } from 'node:module';
import { dirname, join } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const here = `${process.platform} ${process.arch}`;

function fail(lines) {
  console.error(`\n${lines.join('\n')}\n`);
  process.exit(1);
}

const repair = [
  'So behebst du es:',
  '  1. pnpm install',
  '  2. Hilft das nicht: den Ordner node_modules im Projektordner löschen und pnpm install erneut ausführen.',
];

if (!existsSync(join(root, 'node_modules')) || !existsSync(join(root, 'app', 'node_modules'))) {
  fail(['Die Pakete sind noch nicht installiert.', 'Bitte zuerst im Projektordner ausführen: pnpm install']);
}

/** Der Prozessor, unter dem pnpm selbst läuft, steht im User-Agent, z. B. "pnpm/10.28.0 npm/? node/v22.1.0 darwin x64". */
function pnpmArch() {
  const m = /\bnode\/\S+ (\S+) (\S+)/.exec(process.env.npm_config_user_agent ?? '');
  return m ? { platform: m[1], arch: m[2] } : undefined;
}

let rolldownEntry;
try {
  const fromApp = createRequire(join(root, 'app', 'package.json'));
  const fromVite = createRequire(fromApp.resolve('vite/package.json'));
  rolldownEntry = fromVite.resolve('rolldown');
} catch {
  fail(['Vite oder rolldown ist nicht installiert.', ...repair]);
}

try {
  await import(pathToFileURL(rolldownEntry).href);
} catch (e) {
  const text = String(e?.message ?? e);
  if (!/native binding/i.test(text)) throw e;
  const pnpm = pnpmArch();
  const mismatch = pnpm && pnpm.arch !== process.arch
    ? [
        `Ursache: pnpm läuft hier als ${pnpm.platform} ${pnpm.arch}, Node aber als ${here}.`,
        'Das passiert zum Beispiel, wenn das Terminal oder pnpm über Rosetta gestartet wurde.',
      ]
    : ['Mögliche Ursache: pnpm install lief unter einem anderen Prozessor als Node (z. B. Rosetta) oder wurde abgebrochen.'];
  fail([
    `Das native Paket von rolldown für diesen Rechner (${here}) fehlt in node_modules.`,
    ...mismatch,
    ...repair,
  ]);
}
