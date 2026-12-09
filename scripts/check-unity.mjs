#!/usr/bin/env node
/**
 * Unity-Build-Prüfung für die C++-Quellen des Plugins, ohne Unreal und ohne Compiler.
 *
 *   node scripts/check-unity.mjs [Ordner ...]
 *
 * Ohne Ordner wird plugin/BaseClassStudio/Source geprüft. Gemeldet wird:
 *   1. Hilfsfunktionen, Variablen oder Typen im anonymen Namespace oder mit "static", die in mehr als
 *      einer .cpp-Datei desselben Moduls vorkommen. Im Unity-Build von Unreal landen diese Dateien in
 *      einer Übersetzungseinheit, und der Name ist doppelt definiert (MSVC C2084 "hat bereits einen
 *      Funktionsrumpf", Clang "redefinition of").
 *   2. Aufrufe von FJsonObject::Set...Field mit weniger als zwei Argumenten (Feldname und Wert).
 *
 * Die generierten Klassen prüft scripts/check-cpp-syntax.mjs zusätzlich mit einem echten Unity-Compile.
 */
import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join, relative, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { findJsonSetterArity, findUnityCollisions, formatCollisions, groupByModule } from './lib/unity-check.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const dirs = process.argv.slice(2).filter((a) => a !== '--');
if (!dirs.length) dirs.push(join(root, 'plugin', 'BaseClassStudio', 'Source'));

function listSources(dir) {
  const out = [];
  for (const entry of readdirSync(dir)) {
    const full = join(dir, entry);
    if (statSync(full).isDirectory()) out.push(...listSources(full));
    else if (/\.(cpp|h)$/.test(entry)) out.push(full);
  }
  return out;
}

let failed = 0;
for (const dir of dirs) {
  const files = listSources(dir).map((p) => ({ path: relative(root, p).split('\\').join('/'), content: readFileSync(p, 'utf8') }));
  for (const [mod, group] of groupByModule(files)) {
    const collisions = findUnityCollisions(group);
    if (collisions.length) {
      failed += collisions.length;
      console.error(`Modul ${mod}: ${collisions.length} Name(n) wären im Unity-Build doppelt definiert:\n${formatCollisions(collisions)}`);
      console.error('  Abhilfe: Hilfsfunktion in einen gemeinsamen Header (inline, eigener Namespace) verschieben oder eindeutig benennen.');
    }
    const arity = group.flatMap((f) => findJsonSetterArity(f.path, f.content));
    if (arity.length) {
      failed += arity.length;
      console.error(`Modul ${mod}: falsche JSON-Aufrufe:\n${arity.join('\n')}`);
    }
    if (!collisions.length && !arity.length) console.log(`Modul ${mod}: ${group.filter((f) => f.path.endsWith('.cpp')).length} .cpp-Dateien, unity-sicher.`);
  }
}
process.exit(failed ? 1 : 0);
