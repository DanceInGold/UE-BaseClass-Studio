/**
 * Regel für Terminal-Inhalte: Jeder Inhalt hat wie die Klassen Schnittstellen, über die er Actors an andere
 * Bildschirme gibt und von ihnen nimmt (IBcsTerminalExchange in tc_core, Kanäle wie Selection oder Destination).
 * Der Test prüft, dass jeder Inhaltstyp (tc_*) daran teilnimmt und jeder Kanal dokumentiert ist.
 */
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const dir = join(root, 'presets', 'bausteine');
const doc = readFileSync(join(root, 'docs', 'presets', 'terminal_content', 'details', 'datenaustausch.md'), 'utf8');

/** Kein Inhalt: Gerüst und Konsole, dazu die Seekarte als Zusatz zur Kontaktkarte, deren Kanäle für beide gelten. */
const skip = new Set(['tc_core', 'tc_debug', 'tc_chart']);
/**
 * Inhalte, die nur die gemeinsamen Kanäle brauchen (Actor, Selection, HandedOver). Wer hier einen Typ einträgt,
 * begründet es: Er zeigt nur Werte des Actors und hat nichts Eigenes zu geben oder zu nehmen.
 */
const commonOnly = new Set(['tc_nav', 'tc_status', 'tc_helm', 'tc_camera', 'tc_values', 'tc_gauges']);

const load = (file) => JSON.parse(readFileSync(join(dir, file), 'utf8'));
const core = load('tc_core.baustein.json');
const coreDefs = core.slots.definitions ?? [];
const coreDef = (head) => coreDefs.find((d) => d.startsWith(head)) ?? '';

/** Kanalnamen aus FName(TEXT("…")) einer Definition. */
const channels = (code) => [...code.matchAll(/FName\(TEXT\("(\w+)"\)\)/g)].map((m) => m[1]);

test('tc_core: jeder Inhalt implementiert IBcsTerminalExchange', () => {
  assert.ok(core.slots.interfaces.includes('IBcsTerminalExchange'), 'tc_core › slots.interfaces braucht IBcsTerminalExchange');
  const shared = (core.slots.sharedTypes ?? []).find((t) => t.key === 'BcsTerminalExchange');
  assert.ok(shared, 'tc_core › sharedTypes braucht BcsTerminalExchange');
  for (const name of channels(shared.code)) {
    assert.ok(doc.includes(`\`${name}\``), `gemeinsamer Kanal ${name} fehlt in docs/presets/terminal_content/details/datenaustausch.md`);
  }
});

for (const file of readdirSync(dir).filter((f) => /^tc_.*\.baustein\.json$/.test(f))) {
  const baustein = load(file);
  if (skip.has(baustein.id)) continue;
  test(`Terminal-Inhalt ${baustein.id}: gibt und nimmt Actors über Kanäle`, () => {
    const defs = baustein.slots.definitions ?? [];
    const add = defs.find((d) => /^void \{\{Class\}\}::Add\w+Channels\(/.test(d));
    if (commonOnly.has(baustein.id)) {
      assert.equal(add, undefined, `${baustein.id} hat eigene Kanäle, bitte aus commonOnly in scripts/test/terminal-exchange.test.mjs streichen`);
      return;
    }
    assert.ok(add, `${baustein.id}: eigene Kanäle fehlen. Add<Typ>Channels, Get<Typ>Exchange und bei Eingängen Receive<Typ>Exchange anlegen und in tc_core einhängen, oder mit Begründung in commonOnly eintragen`);
    const type = add.match(/::Add(\w+)Channels\(/)[1];
    assert.match(coreDef('void {{Class}}::GetExchangeChannels('), new RegExp(`has\\.${baustein.id}\\}\\}\\s*Add${type}Channels\\(`), `tc_core › GetExchangeChannels ruft Add${type}Channels nicht auf`);
    assert.ok(defs.some((d) => d.includes(`::Get${type}Exchange(`)), `${baustein.id}: Get${type}Exchange fehlt`);
    assert.match(coreDef('TArray<AActor*> {{Class}}::GetExchangeActors('), new RegExp(`Get${type}Exchange\\(`), `tc_core › GetExchangeActors ruft Get${type}Exchange nicht auf`);
    if (/OutInputs\.Add/.test(add)) {
      assert.ok(defs.some((d) => d.includes(`::Receive${type}Exchange(`)), `${baustein.id} nimmt Kanäle, Receive${type}Exchange fehlt`);
      assert.match(coreDef('bool {{Class}}::ReceiveExchangeActor('), new RegExp(`Receive${type}Exchange\\(`), `tc_core › ReceiveExchangeActor ruft Receive${type}Exchange nicht auf`);
    }
    for (const name of channels(add)) {
      assert.ok(doc.includes(`\`${name}\``), `Kanal ${name} von ${baustein.id} fehlt in docs/presets/terminal_content/details/datenaustausch.md`);
    }
  });
}
