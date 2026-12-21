/**
 * Regel für Effekte (ADR 0008): Jeder Effekt eines Presets ist ein Blueprint-Actor. Kein Baustein hat eigene
 * Einstellungen oder Code für Niagara, Volumen (VDB) oder Cascade. Einstellbar bleibt nur, wie lange der Effekt
 * läuft (EffectActorLifeSpan) und nachläuft (EffectLingerTime), dazu Platz und Verhalten.
 */
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const dir = join(root, 'presets', 'bausteine');
const bausteine = readdirSync(dir)
  .filter((f) => f.endsWith('.baustein.json'))
  .map((f) => JSON.parse(readFileSync(join(dir, f), 'utf8')));

/** Kommentare zählen nicht, sie dürfen Niagara als Beispiel nennen. */
const withoutComments = (code) => code.replace(/\/\*[\s\S]*?\*\//g, '').replace(/\/\/.*$/gm, '');
const code = (value) => (typeof value === 'string' ? value : Object.values(value ?? {}).map(code).join('\n'));

const FORBIDDEN = /UNiagara\w*|Niagara\w*\.h|HeterogeneousVolume\w*|SparseVolumeTexture\w*|UParticleSystem\w*|ParticleSystem\w*\.h|SpawnEmitter\w*/;

test('kein Baustein spricht Niagara, Volumen oder Cascade direkt an', () => {
  for (const b of bausteine) {
    const hit = withoutComments(code(b.slots)).match(FORBIDDEN);
    assert.equal(hit, null, `${b.id}: ${hit?.[0]} gehört in den Effekt-Actor (FBcsEffect, siehe docs/presets/_gemeinsam/effekte.md)`);
  }
});

test('jeder Struct mit Effekt-Actor hat Laufzeit und Nachlaufzeit', () => {
  let found = 0;
  for (const b of bausteine) {
    for (const shared of b.slots.sharedTypes ?? []) {
      for (const [, name, body] of shared.code.matchAll(/^struct (?:\{\{Api\}\} )?(\S+)\n\{([\s\S]*?)^\};/gm)) {
        if (!/TSubclassOf<AActor> EffectActor;/.test(body)) continue;
        found++;
        for (const field of ['EffectActorLifeSpan', 'EffectLingerTime']) {
          assert.match(body, new RegExp(`float ${field} = `), `${b.id}: ${name} braucht ${field}`);
        }
      }
    }
  }
  assert.ok(found >= 3, 'FBcsEffect nicht gefunden');
});

test('FBcsEffect ist in allen Bausteinen gleich', () => {
  const all = bausteine.flatMap((b) => (b.slots.sharedTypes ?? []).filter((t) => t.key === 'FBcsEffect').map((t) => ({ id: b.id, t })));
  assert.ok(all.length > 0);
  for (const { id, t } of all) assert.deepEqual(t, all[0].t, `${id}: FBcsEffect weicht von ${all[0].id} ab`);
});

test('wer FBcsEffect benutzt, bringt ihn mit oder braucht einen Baustein, der es tut', () => {
  const providers = new Set(bausteine.filter((b) => (b.slots.sharedTypes ?? []).some((t) => t.key === 'FBcsEffect')).map((b) => b.id));
  for (const b of bausteine) {
    if (!/\bFBcsEffect\b|BcsEffects::/.test(code(b.slots))) continue;
    assert.ok(providers.has(b.id) || (b.benoetigt ?? []).some((id) => providers.has(id)), `${b.id}: FBcsEffect fehlt`);
  }
});
