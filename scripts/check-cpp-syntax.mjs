#!/usr/bin/env node
/**
 * Syntaxprüfung ohne Unreal: erzeugt alle Klassen der Testmatrix und das Beispielprojekt und
 * kompiliert jede .cpp mit clang++ (oder g++) gegen die Stubs in tests/cpp-stubs.
 *
 * Zusätzlich wie Unreals Unity-Build: Die .cpp-Dateien eines Moduls werden zu Sammeldateien
 * zusammengefasst und so noch einmal übersetzt, und Hilfsnamen im anonymen Namespace oder mit
 * "static" dürfen nur in einer Datei des Moduls vorkommen (scripts/lib/unity-check.mjs).
 * Einzeln übersetzt fällt eine doppelte Hilfsfunktion sonst nie auf.
 *
 * Dazu Namen, die Unreals Basisklassen schon benutzen (tests/cpp-stubs/EngineNames.h): Lokale Variablen findet
 * -Wshadow, Properties scripts/lib/engine-names.mjs.
 *
 *   node scripts/check-cpp-syntax.mjs [--keep] [--only matrix|example|shiptest]
 *
 * Voraussetzung: pnpm --filter @bcs/core build
 */
import { execFile } from 'node:child_process';
import { mkdtempSync, mkdirSync, writeFileSync, rmSync, readFileSync, existsSync } from 'node:fs';
import { tmpdir, cpus } from 'node:os';
import { join, dirname, basename } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { promisify } from 'node:util';
import { findUnityCollisions, formatCollisions } from './lib/unity-check.mjs';
import { findTakenNames, readEngineNames } from './lib/engine-names.mjs';

const run = promisify(execFile);
const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const coreDist = join(root, 'packages', 'core', 'dist');
if (!existsSync(join(coreDist, 'index.js'))) {
  console.error('packages/core ist nicht gebaut. Erst: pnpm --filter @bcs/core build');
  process.exit(2);
}
// Unter Windows braucht import() eine file://-URL statt eines Pfads mit Laufwerksbuchstaben.
const core = await import(pathToFileURL(join(coreDist, 'index.js')).href);
const nodeCore = await import(pathToFileURL(join(coreDist, 'node.js')).href);

const { catalog, issues } = nodeCore.loadCatalogFromDirs([join(root, 'presets')]);
if (issues.some((i) => i.severity === 'error')) {
  console.error('Katalog ungültig. Erst: pnpm validate:presets');
  process.exit(2);
}

/**
 * Sucht einen Compiler, der mit seiner eigenen Standardbibliothek zusammenpasst. Nur "ist installiert"
 * reicht nicht: Auf Windows-Runnern liegt ein clang++ neben einer MSVC-Standardbibliothek, die eine
 * neuere Clang-Version verlangt. Darum übersetzt jeder Kandidat erst eine Probe mit den Headern,
 * die auch die Stubs benutzen.
 */
async function findCompiler(probeDir) {
  const probe = join(probeDir, 'probe.cpp');
  writeFileSync(probe, '#include <cstdint>\n#include <cmath>\n#include <utility>\n#include <vector>\n#include <limits>\n#include <functional>\n#include <type_traits>\nint main() { std::vector<int> v; return static_cast<int>(v.size()); }\n');
  const rejected = [];
  for (const cxx of [process.env.CXX, 'g++', 'clang++'].filter(Boolean)) {
    try {
      await run(cxx, ['--version']);
    } catch {
      continue;
    }
    try {
      await run(cxx, ['-std=c++20', '-fsyntax-only', probe]);
      for (const r of rejected) console.log(`Hinweis: ${r.cxx} passt nicht zu seiner Standardbibliothek und wird übersprungen (${r.why}).`);
      return cxx;
    } catch (e) {
      const text = `${e.stderr ?? ''}${e.stdout ?? ''}`;
      const why = text.split('\n').find((l) => /error/i.test(l))?.trim() ?? 'Probe lässt sich nicht übersetzen';
      rejected.push({ cxx, why });
    }
  }
  if (rejected.length) {
    console.error(`Kein brauchbarer C++-Compiler. Gefunden, aber die Probe mit der Standardbibliothek scheitert:\n${rejected.map((r) => `  ${r.cxx}: ${r.why}`).join('\n')}`);
  } else {
    console.error('Kein C++-Compiler gefunden (clang++ oder g++).');
  }
  rmSync(probeDir, { recursive: true, force: true });
  process.exit(2);
}

/** Ersetzt GENERATED_BODY() durch das, was UHT sonst erzeugt: die Typedefs und StaticClass(). */
function emulateUht(content) {
  return content.replace(/class (\w+_API )?(\w+) : public (\w+)((?:, public \w+)*)\n\{\n\tGENERATED_BODY\(\)/g,
    (_m, api, name, base, more) => `class ${api ?? ''}${name} : public ${base}${more}\n{\npublic:\n\ttypedef ${base} Super;\n\ttypedef ${name} ThisClass;\n\tstatic UClass* StaticClass() { return nullptr; }\nprivate:`);
}

function writeProject(dir, files, workspace) {
  const genDir = join(dir, '_uht');
  mkdirSync(genDir, { recursive: true });
  const cpps = [];
  for (const f of files) {
    const target = join(dir, ...f.path.split('/'));
    mkdirSync(dirname(target), { recursive: true });
    writeFileSync(target, emulateUht(f.content));
    if (f.path.endsWith('.h')) writeFileSync(join(genDir, basename(f.path).replace(/\.h$/, '.generated.h')), '#pragma once\n');
    if (f.path.endsWith('.cpp')) cpps.push(target);
  }
  // Vorhandene C++-Klassen aus dem Workspace als Header nachbilden
  for (const c of workspace?.cppClasses ?? []) {
    const parent = { Pawn: ['APawn', 'GameFramework/Pawn.h'], Character: ['APawn', 'GameFramework/Pawn.h'], Actor: ['AActor', 'GameFramework/Actor.h'], ActorComponent: ['UActorComponent', 'Components/ActorComponent.h'], SceneComponent: ['USceneComponent', 'Components/SceneComponent.h'] }[c.kind];
    if (!parent) continue;
    const props = c.properties.map((p) => `\t${p.type} ${p.name}{};`).join('\n');
    writeFileSync(join(dir, c.include), `#pragma once\n#include "${parent[1]}"\nclass ${c.name} : public ${parent[0]}\n{\npublic:\n${props}\n};\n`);
  }
  return cpps;
}

/**
 * Fasst die .cpp-Dateien zu Unity-Sammeldateien zusammen, so wie Unreal es beim Bauen tut.
 * Unreal packt je nach Größe viele Dateien in eine Sammeldatei; chunk begrenzt die Zahl pro Datei,
 * damit die Matrix mit hunderten Klassen in vertretbarer Zeit durchläuft.
 */
function writeUnityFiles(dir, cpps, chunk) {
  const out = [];
  for (let i = 0; i < cpps.length; i += chunk) {
    const file = join(dir, `Module.${out.length + 1}.unity.cpp`);
    writeFileSync(file, cpps.slice(i, i + chunk).map((c) => `#include "${c.split('\\').join('/')}"\n`).join(''));
    out.push(file);
  }
  return out;
}

async function pool(items, size, fn) {
  const results = [];
  let i = 0;
  await Promise.all(Array.from({ length: size }, async () => {
    while (i < items.length) {
      const item = items[i++];
      results.push(await fn(item));
    }
  }));
  return results;
}

const keep = process.argv.includes('--keep');
const work = mkdtempSync(join(tmpdir(), 'bcs-cpp-'));
const cxx = await findCompiler(work);
const stubs = join(root, 'tests', 'cpp-stubs');
const engineNames = readEngineNames(join(stubs, 'EngineNames.h'));

const workspace = JSON.parse(readFileSync(join(root, 'examples', 'spacegame', 'workspace.json'), 'utf8'));
const example = JSON.parse(readFileSync(join(root, 'examples', 'spacegame', 'spacegame.bcsproj'), 'utf8'));
const shiptest = JSON.parse(readFileSync(join(root, 'examples', 'shiptest', 'shiptest.bcsproj'), 'utf8'));
const only = process.argv.includes('--only') ? process.argv[process.argv.indexOf('--only') + 1] : null;
const projects = [
  { id: 'matrix', project: core.buildMatrixProject(catalog), workspace: undefined },
  { id: 'example', project: example, workspace },
  { id: 'shiptest', project: shiptest, workspace: undefined },
].filter((p) => !only || p.id === only);

let failed = 0;
let total = 0;
for (const { id, project, workspace: ws } of projects) {
  const result = core.generateProject(catalog, project, ws);
  const errs = result.issues.filter((i) => i.severity === 'error');
  if (errs.length) {
    console.error(`${id}: Generator meldet Fehler:\n${errs.map((e) => `  ${e.className ?? ''} ${e.message}`).join('\n')}`);
    failed++;
    continue;
  }
  const dir = join(work, id);
  const cpps = writeProject(dir, result.files, ws);
  const collisions = findUnityCollisions(result.files);
  if (collisions.length) {
    console.error(`${id}: ${collisions.length} Name(n) wären im Unity-Build doppelt definiert:\n${formatCollisions(collisions)}`);
    failed += collisions.length;
  }
  const taken = findTakenNames(result.files, engineNames);
  if (taken.length) {
    console.error(`${id}: ${taken.length} Property(s) heißen wie ein Member der Unreal-Basisklasse:\n${taken.slice(0, 20).map((t) => `  ${t.path}: ${t.cls}::${t.member} gibt es schon in ${t.owner}`).join('\n')}`);
    failed += taken.length;
  }
  const flags = [
    '-std=c++20', '-fsyntax-only', '-Wall', '-Wextra', '-Werror',
    // Unreal baut mit MSVC und meldet verdeckte Namen (C4456, C4457, C4458) als Fehler, z. B. eine lokale
    // Variable State in einer Klasse mit Member State. -Wshadow fängt dieselben Fälle mit clang und g++.
    '-Wshadow',
    '-Wno-unused-parameter', '-Wno-unused-variable', '-Wno-unused-private-field', '-Wno-unknown-warning-option',
    `-D${project.module.toUpperCase()}_API=`,
    '-I', stubs, '-I', dir, '-I', join(dir, 'Generated'), '-I', join(dir, '_uht'),
  ];
  // Einzeln wie mit bUseUnity=false und zusammengefasst wie im normalen Unreal-Build
  const unity = writeUnityFiles(dir, cpps, id === 'matrix' ? 64 : cpps.length);
  const outcomes = await pool([...cpps, ...unity], Math.max(2, cpus().length), async (file) => {
    try {
      await run(cxx, [...flags, file], { maxBuffer: 1 << 24 });
      return { file, ok: true };
    } catch (e) {
      return { file, ok: false, out: String(e.stderr || e.message) };
    }
  });
  const bad = outcomes.filter((o) => !o.ok);
  total += outcomes.length;
  failed += bad.length;
  for (const b of bad.slice(0, 10)) console.error(`\n--- ${b.file.slice(work.length + 1)}\n${b.out.split('\n').slice(0, 30).join('\n')}`);
  const badUnity = bad.filter((b) => unity.includes(b.file)).length;
  console.log(`${id}: ${outcomes.length - bad.length}/${outcomes.length} Dateien ohne Fehler, davon ${unity.length - badUnity}/${unity.length} Unity-Sammeldateien (${project.classes.length} Klassen)`);
}

if (keep) console.log(`Dateien liegen in ${work}`);
else rmSync(work, { recursive: true, force: true });
console.log(failed ? `\n${failed} Fehler.` : `\nAlle ${total} Dateien kompilieren gegen die Stubs (${cxx}).`);
process.exit(failed ? 1 : 0);
