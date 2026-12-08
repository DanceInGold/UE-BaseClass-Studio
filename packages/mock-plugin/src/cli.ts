#!/usr/bin/env node
import { mkdtempSync, readFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import type { Workspace } from '@bcs/core';
import { DEV_ORIGINS } from '@bcs/protocol';
import { startMockPlugin } from './server.js';

const HELP = `Mock des Unreal-Plugins von UE BaseClass Studio

  pnpm mock [--project <ordner>] [--workspace <datei>] [--port <nummer>]

  --project    Ordner, der das Unreal-Projekt spielt. Standard: ein neuer Ordner im Temp-Verzeichnis.
  --workspace  Workspace-Schnappschuss. Standard: examples/spacegame/workspace.json
  --port       Standard: 38510, sonst der nächste freie

Die App im Browser (pnpm dev) verbindet sich über den Link, den der Mock ausgibt.
`;

const { values } = parseArgs({
  args: process.argv.slice(2).filter((a) => a !== '--'),
  options: { project: { type: 'string' }, workspace: { type: 'string' }, port: { type: 'string' }, help: { type: 'boolean', short: 'h' } },
});
if (values.help) {
  console.log(HELP);
  process.exit(0);
}

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..');
const workspaceFile = resolve(values.workspace ?? join(root, 'examples', 'spacegame', 'workspace.json'));
const workspace = JSON.parse(readFileSync(workspaceFile, 'utf8').replace(/^﻿/, '')) as Workspace;
const projectDir = values.project ? resolve(values.project) : mkdtempSync(join(tmpdir(), 'bcs-mock-project-'));

const mock = await startMockPlugin({
  projectDir,
  workspace,
  ...(values.port ? { port: Number(values.port) } : {}),
  extraOrigins: DEV_ORIGINS,
  // Die App im Browser kann die session.json nicht lesen, darum bleibt das Token hier gleich.
  rotateToken: false,
  log: (line) => console.log(`[mock] ${line}`),
});

console.log(`
Mock-Plugin läuft. Es spielt das Projekt "${workspace.project}" (UE ${workspace.engineVersion}).

  Projektordner   ${projectDir}
  Port            ${mock.port}
  Token           ${mock.token}

App im Browser verbinden (vorher in einem zweiten Terminal: pnpm dev):

  http://localhost:1420/#connect=${mock.port}:${mock.token}

Beenden mit Strg+C.
`);

const stop = () => {
  void mock.close().then(() => process.exit(0));
};
process.on('SIGINT', stop);
process.on('SIGTERM', stop);
