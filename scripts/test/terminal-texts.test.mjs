/**
 * Regel für Terminal-Inhalte: Alles, was ein Inhalt auf den Bildschirm schreibt und einen Namen hat
 * (Überschriften, Knöpfe, Zustände, Hinweise), kommt aus einer FText-Property unter "<Kategorie>|Texts".
 * Der Test sucht in den Funktionen der Inhalte (tc_*) nach Text-Literalen mit Wörtern. Erlaubt sind
 * Log-Ausgaben, Namen für die Suche (FName, Funktionen, Metadaten) und reine Einheiten.
 */
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const dir = join(root, 'presets', 'bausteine');
/** Kein Inhalt, nur Gerüst und Konsole. */
const skip = new Set(['tc_core', 'tc_debug']);
/** Zeilen, die nichts anzeigen: Log, Vergleiche, Suche nach Namen, Metadaten, Schrift. */
const notShown = /UE_LOG|FName\(|TEXT\("\/Engine|FindFunction|CallFunction|FindPropertyByName|MetaData|"Regular"|[=!]= TEXT\(|Contains\(TEXT|ReadText|ReadNumber|FindField|Arguments\.Add|Replace\(TEXT/;
/** Einheiten und Platzhalter, die keine Namen sind. */
const units = /%[-+ 0#]*\d*(\.\d+)?l*[dfsiu%]|\{\w+\}|\b(m\/s|deg\/s|deg|kn|m|s|x)\b|\\n/g;

function shownLiterals(definition) {
  const found = [];
  // Log-Funktionen schreiben nur ins Output Log, Describe…() beschreibt Einstellungen für Log und Fehlersuche
  // …Name() mit const TCHAR* liefert englische Namen fürs Log und als Ersatz, wenn ein Text fehlt
  const head = definition.split('\n')[0];
  if (/^\S.*::(Log|Describe)\w*\(/.test(head) || /^const TCHAR\* .*::\w+Name\(/.test(head)) return found;
  // Konsolenbefehle: Name und Hilfe stehen nur in der Konsole
  if (/^#if !UE_BUILD_SHIPPING\nstatic FAuto/.test(definition)) return found;
  let inLog = false;
  for (const line of definition.split('\n')) {
    // UE_LOG über mehrere Zeilen: bis zum Semikolon am Zeilenende
    if (/UE_LOG/.test(line)) inLog = true;
    const skipLine = inLog || notShown.test(line);
    if (inLog && /\);\s*$/.test(line)) inLog = false;
    if (skipLine) continue;
    for (const m of line.matchAll(/TEXT\("((?:[^"\\]|\\.)*)"\)/g)) {
      if (/[A-Za-z]{2,}/.test(m[1].replace(units, ' '))) found.push(`${m[1]}  ←  ${line.trim()}`);
    }
  }
  return found;
}

for (const file of readdirSync(dir).filter((f) => /^tc_.*\.baustein\.json$/.test(f))) {
  const baustein = JSON.parse(readFileSync(join(dir, file), 'utf8'));
  if (skip.has(baustein.id)) continue;
  test(`Terminal-Inhalt ${baustein.id}: angezeigte Texte sind einstellbar (Kategorie …|Texts)`, () => {
    const found = (baustein.slots.definitions ?? []).flatMap(shownLiterals);
    assert.deepEqual(found, [], `Feste Texte auf dem Bildschirm, bitte als FText-Property unter "<Kategorie>|Texts":\n${found.join('\n')}`);
    const texts = (baustein.slots.publicProperties ?? []).filter((p) => /Category="[^"|]+\|Texts"/.test(p));
    const draws = (baustein.slots.definitions ?? []).some((d) => /NativePaint|SetText\(/.test(d));
    if (draws) assert.ok(texts.length > 0, `${baustein.id} zeigt Text an, hat aber keine Property unter "<Kategorie>|Texts"`);
  });
}
