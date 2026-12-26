#!/usr/bin/env node
/**
 * Syntaxprüfung für plugin/BcsLivingWorld ohne Unreal, wie scripts/check-cpp-syntax.mjs für die erzeugten Klassen:
 * jede .cpp des Laufzeit-Moduls einzeln und alle zusammen als Unity-Datei gegen die Stubs. Das Editor-Modul benutzt zu
 * viel von Unreal, das sich nicht sinnvoll nachbilden lässt, und wird nur in Unreal übersetzt.
 *
 *   node scripts/check-living-world-cpp.mjs
 */
import { execFile } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { basename, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { promisify } from 'node:util';

const run = promisify(execFile);
const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const source = join(root, 'plugin', 'BcsLivingWorld', 'Source', 'BcsLivingWorld');
const work = mkdtempSync(join(tmpdir(), 'bcs-living-'));

const emulateUht = (text) => text.replace(/class (\w+_API )?(\w+) : public (\w+)\n\{\n\tGENERATED_BODY\(\)/g,
  (_m, api, name, base) => `class ${name} : public ${base}\n{\npublic:\n\ttypedef ${base} Super;\n\ttypedef ${name} ThisClass;\n\tstatic UClass* StaticClass() { return nullptr; }\nprivate:`);

const cpps = [];
for (const part of ['Public', 'Private']) {
  mkdirSync(join(work, part), { recursive: true });
  for (const file of readdirSync(join(source, part))) {
    writeFileSync(join(work, part, file), emulateUht(readFileSync(join(source, part, file), 'utf8')));
    if (file.endsWith('.h')) writeFileSync(join(work, 'Public', file.replace(/\.h$/, '.generated.h')), '#pragma once\n');
    if (file.endsWith('.cpp')) cpps.push(join(work, part, file));
  }
}
const unity = join(work, 'Module.unity.cpp');
writeFileSync(unity, cpps.map((c) => `#include "${c.split('\\').join('/')}"\n`).join(''));

let cxx;
for (const candidate of [process.env.CXX, 'g++', 'clang++'].filter(Boolean)) {
  try { await run(candidate, ['--version']); cxx = candidate; break; } catch { /* nächster */ }
}
if (!cxx) {
  console.error('Kein C++-Compiler gefunden (clang++ oder g++).');
  process.exit(2);
}
const flags = ['-std=c++20', '-fsyntax-only', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-Wno-unused-parameter', '-Wno-unused-variable', '-Wno-null-dereference', '-Wno-missing-field-initializers', '-Wno-unknown-warning-option', '-DBCSLIVINGWORLD_API=', '-DWITH_EDITORONLY_DATA=1',
  '-I', join(root, 'tests', 'cpp-stubs-living'), '-I', join(root, 'tests', 'cpp-stubs'), '-I', join(work, 'Public')];
let failed = 0;
await Promise.all([...cpps, unity].map(async (file) => {
  try {
    await run(cxx, [...flags, file], { maxBuffer: 1 << 26 });
  } catch (e) {
    failed++;
    console.error(`\n--- ${basename(file)}\n${String(e.stderr || e.message).split('\n').slice(0, Number(process.env.LINES_MAX ?? 40)).join('\n')}`);
  }
}));
rmSync(work, { recursive: true, force: true });
console.log(failed ? `\n${failed} von ${cpps.length + 1} Dateien der lebendigen Welt mit Fehlern.` : `Lebendige Welt: alle ${cpps.length + 1} Dateien kompilieren gegen die Stubs (${cxx}).`);
process.exit(failed ? 1 : 0);
