// Tests für die Unity-Build-Prüfung. Laufen mit "node --test scripts/test/" (Teil von pnpm test).
import { test } from 'node:test';
import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { fileLocalNames, findJsonSetterArity, findUnityCollisions } from '../lib/unity-check.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');

const helper = `namespace\n{\n\tTArray<TSharedPtr<FJsonValue>> ToJsonArray(const TArray<FString>& Values)\n\t{\n\t\treturn {};\n\t}\n}\n`;

test('meldet dieselbe Hilfsfunktion im anonymen Namespace in zwei Dateien (der Fehler aus UE 5.8)', () => {
  const found = findUnityCollisions([
    { path: 'Source/M/Private/A.cpp', content: `#include "A.h"\n${helper}void A() { J->SetArrayField(TEXT("x"), ToJsonArray(V)); }\n` },
    { path: 'Source/M/Private/B.cpp', content: `#include "B.h"\n${helper}` },
  ]);
  assert.deepEqual(found.map((c) => c.name), ['ToJsonArray']);
  assert.equal(found[0].files[0].line, 4);
});

test('erkennt static-Funktionen, Variablen und Typen, aber keine Klassenmember', () => {
  const names = fileLocalNames([
    'static int32 Counter = 0;',
    'static TAutoConsoleVariable<int32> CVarXDebug(\n\tTEXT("bcs.X.Debug"),\n\t0,\n\tTEXT("a; b { c"));',
    'namespace\n{\n\tstruct FHelper { int32 A; };\n\ttemplate <typename F>\n\tvoid ForEachX(UWorld* W, F&& Body) { if (W) { Body(); } }\n\tconstexpr float Speed = 1.f;\n}',
    'namespace BcsJson\n{\n\tinline void Shared() {}\n}',
    'class UFoo\n{\n\tstatic UClass* StaticClass() { return nullptr; }\n};',
    'void UFoo::Tick() { static int32 Local = 0; }',
  ].join('\n'));
  assert.deepEqual([...names.keys()].sort(), ['CVarXDebug', 'Counter', 'FHelper', 'ForEachX', 'Speed']);
});

test('unterschiedliche Module stören sich nicht, gleiche Namen in Headern auch nicht', () => {
  assert.deepEqual(findUnityCollisions([
    { path: 'Source/M/A.cpp', content: helper },
    { path: 'Source/M/A.h', content: helper },
  ]), []);
});

test('meldet Set...Field mit nur einem Argument', () => {
  const bad = findJsonSetterArity('X.cpp', 'void F() { J->SetArrayField(ToJsonArray(V)); J->SetStringField(TEXT("a,b"), Make(1, 2)); }');
  assert.equal(bad.length, 1);
  assert.match(bad[0], /SetArrayField mit 1 Argument/);
});

test('die Quellen des Plugins sind unity-sicher', () => {
  const dir = join(root, 'plugin', 'BaseClassStudio', 'Source', 'BaseClassStudio');
  const files = readdirSync(dir, { recursive: true })
    .map(String)
    .filter((f) => f.endsWith('.cpp'))
    .map((f) => ({ path: f, content: readFileSync(join(dir, f), 'utf8') }));
  assert.ok(files.length >= 5);
  assert.deepEqual(findUnityCollisions(files), []);
  assert.deepEqual(files.flatMap((f) => findJsonSetterArity(f.path, f.content)), []);
});
