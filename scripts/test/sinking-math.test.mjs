/**
 * Übersetzt die Sinkkurven (BcsSinkMath im Baustein si_core) wirklich und fährt jede mitgelieferte Variante durch:
 * Start ohne Sprung, nie wieder nach oben, am Ende liegt das ganze Schiff unter Wasser.
 * Braucht g++ oder clang++. Ohne Compiler wird der Test übersprungen, die CI hat einen.
 */
import { test, after } from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { copyFileSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const here = dirname(fileURLToPath(import.meta.url));
const { slots } = JSON.parse(readFileSync(join(here, '..', '..', 'presets', 'bausteine', 'si_core.baustein.json'), 'utf8'));
const work = mkdtempSync(join(tmpdir(), 'bcs-sink-'));
after(() => rmSync(work, { recursive: true, force: true }));

const variants = [...slots.ctor.join('\n').matchAll(/FBcsSinkVariant\(TEXT\("(\w+)"\), ([^)]*)\)/g)].map(([, name, values]) => {
  const [weight, roll, rollFrom, rollTo, pitch, pitchFrom, pitchTo, sinkFrom] = values.split(',').map(parseFloat);
  return { name, weight, roll, rollFrom, rollTo, pitch, pitchFrom, pitchTo, sinkFrom };
});

function build() {
  writeFileSync(join(work, 'BcsSinkMath.h'), `#pragma once\n${slots.sharedTypes.find((s) => s.key === 'BcsSinkMath').code}\n`);
  copyFileSync(join(here, 'world-math', 'unreal-mini.h'), join(work, 'unreal-mini.h'));
  // Rumpf 150 x 20 m, 6 m Tiefgang, Aufbauten 30 m hoch. Gibt je Schritt Tiefe, Rollen, Stampfen und den höchsten Punkt über Wasser aus.
  writeFileSync(join(work, 'main.cpp'), `#include "unreal-mini.h"
#include "BcsSinkMath.h"
int main(int, char** Arg)
{
	auto V = [&](int I) { return std::atof(Arg[I]); };
	const FVector Min(-7500.0, -1000.0, -600.0);
	const FVector Max(7500.0, 1000.0, 3000.0);
	const double Down = BcsSinkMath::HighestPoint(Min, Max, V(1), V(4)) + 500.0;
	for (int Step = 0; Step <= 1000; ++Step)
	{
		const double Share = Step / 1000.0;
		const double Roll = V(1) * BcsSinkMath::Blend(Share, V(2), V(3));
		const double Pitch = V(4) * BcsSinkMath::Blend(Share, V(5), V(6));
		const double Depth = Down * BcsSinkMath::Depth(Share, V(7));
		std::printf("%f %f %f %f\\n", Depth, Roll, Pitch, BcsSinkMath::HighestPoint(Min, Max, Roll, Pitch) - Depth);
	}
}
`);
  const exe = join(work, process.platform === 'win32' ? 'sink.exe' : 'sink');
  const errors = [];
  for (const cxx of [process.env.CXX, 'g++', 'clang++'].filter(Boolean)) {
    try {
      execFileSync(cxx, ['--version'], { stdio: 'ignore' });
      execFileSync(cxx, ['-std=c++20', '-fsyntax-only', '-include', 'vector', '-x', 'c++', join(work, 'unreal-mini.h')], { stdio: 'ignore' });
    } catch {
      continue;
    }
    try {
      execFileSync(cxx, ['-std=c++20', '-O1', '-Wall', '-Wextra', '-Werror', '-Wshadow', '-I', work, join(work, 'main.cpp'), '-o', exe], { stdio: 'pipe' });
      return exe;
    } catch (e) {
      errors.push(`${cxx}:\n${e.stderr}`);
    }
  }
  if (errors.length) throw new Error(`BcsSinkMath lässt sich nicht übersetzen.\n${errors.join('\n')}`);
  return null;
}
const exe = build();
const skip = exe ? false : 'kein C++-Compiler';

test('mehrere Varianten mit eigenem Namen', () => {
  assert.ok(variants.length >= 3);
  assert.equal(new Set(variants.map((v) => v.name)).size, variants.length);
});

for (const v of variants) {
  test(`${v.name}: beginnt sanft, taucht nie wieder auf und liegt am Ende ganz unter Wasser`, { skip }, () => {
    const args = [v.roll, v.rollFrom, v.rollTo, v.pitch, v.pitchFrom, v.pitchTo, v.sinkFrom].map(String);
    const steps = execFileSync(exe, args, { encoding: 'utf8' }).trim().split(/\r?\n/).map((l) => l.split(' ').map(Number));
    assert.deepEqual(steps[0].slice(0, 3).map(Math.abs), [0, 0, 0]);
    for (let i = 1; i < steps.length; i++) {
      assert.ok(steps[i][0] >= steps[i - 1][0] - 1e-6, `taucht bei Schritt ${i} wieder auf`);
      assert.ok(Math.abs(steps[i][1] - steps[i - 1][1]) < 1, `Rollen springt bei Schritt ${i}`);
      assert.ok(Math.abs(steps[i][2] - steps[i - 1][2]) < 1, `Stampfen springt bei Schritt ${i}`);
    }
    const [, roll, pitch, top] = steps.at(-1);
    assert.ok(Math.abs(roll - v.roll) < 1e-3 && Math.abs(pitch - v.pitch) < 1e-3, 'Endlage erreicht');
    assert.ok(Math.abs(top + 500) < 1e-3, `höchster Punkt ${top} statt 5 m unter Wasser`);
    assert.ok(steps[800][3] > 0, 'nach 80 % der Zeit ist noch etwas zu sehen');
    console.log(v.name, [250, 500, 750, 900].map((s) => steps[s].map((x) => Math.round(x)).join('/')).join('  '));
  });
}
