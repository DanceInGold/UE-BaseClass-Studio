// Regeln für die Lebensdauer der WebSocket-Verbindungen im Bridge-Server des Plugins.
// Ohne Unreal lässt sich der Server nicht starten, darum prüft der Test die Quelle.
// Hintergrund: libwebsockets hält bis zum Ende einer Verbindung einen Zeiger auf den Socket und ruft ihn
// in Server->Tick() auf. Ein vorher gelöschter Socket führte zum Absturz in UnrealEditor-WebSocketNetworking
// (EXCEPTION_ACCESS_VIOLATION reading 0xffffffffffffffff, aufgerufen aus FBcsBridgeServer::Tick).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const source = readFileSync(join(root, 'plugin', 'BaseClassStudio', 'Source', 'BaseClassStudio', 'Private', 'BcsBridgeServer.cpp'), 'utf8')
  .replace(/\/\/.*$/gm, '')
  .replace(/\/\*[\s\S]*?\*\//g, '');

/** Rumpf einer Methode von FBcsBridgeServer, gefunden über die geschweiften Klammern. */
function body(name) {
  const start = source.search(new RegExp(`\\bFBcsBridgeServer::${name}\\(`));
  assert.notEqual(start, -1, `${name} fehlt`);
  const open = source.indexOf('{', start);
  let depth = 0;
  for (let i = open; i < source.length; i++) {
    if (source[i] === '{') depth++;
    else if (source[i] === '}' && --depth === 0) return source.slice(open, i + 1);
  }
  throw new Error(`${name}: Klammern unausgeglichen`);
}

test('Tick löscht einen Socket nur, wenn die Verbindung schon beendet ist', () => {
  const tick = body('Tick');
  const deletes = [...tick.matchAll(/delete\s+(\w+)(?:\.|->)Socket/g)];
  assert.ok(deletes.length > 0, 'Tick räumt beendete Verbindungen nicht mehr auf');
  for (const d of deletes) {
    const before = tick.slice(0, d.index);
    const branch = before.slice(before.lastIndexOf('if ('));
    assert.match(branch, /^if \(\w+(?:\.|->)bClosedByPeer\)/, `delete in Tick steht nicht unter if (...bClosedByPeer): ${branch.split('\n')[0]}`);
  }
  assert.doesNotMatch(tick, /bCloseRequested\s*\|\|/, 'bCloseRequested darf in Tick nicht zum Löschen führen');
});

test('Stop beendet erst den Server und löscht danach die Sockets', () => {
  const stop = body('Stop');
  const reset = stop.indexOf('Server.Reset()');
  const firstDelete = stop.search(/delete\s+\w+(?:\.|->)Socket/);
  assert.notEqual(reset, -1, 'Stop setzt den Server nicht zurück');
  assert.notEqual(firstDelete, -1, 'Stop löscht die Sockets nicht');
  assert.ok(reset < firstDelete, 'Sockets werden gelöscht, solange der Server noch läuft');
});

test('nach dem Server-Tick wird kein Socket außerhalb von Tick und Stop gelöscht', () => {
  const all = [...source.matchAll(/delete\s+\w+(?:\.|->)Socket/g)].length;
  const inTickAndStop = [...body('Tick').matchAll(/delete\s+\w+(?:\.|->)Socket/g)].length + [...body('Stop').matchAll(/delete\s+\w+(?:\.|->)Socket/g)].length;
  assert.equal(all, inTickAndStop);
});
