/**
 * Übersetzt die Kamera des Hauptmenüs (BcsMenuMath im Baustein mm_core) wirklich und rechnet nach: Das ganze Schiff ist
 * im Bild und lässt links Platz für das Menü, die Kamerafahrt beginnt und endet ohne Sprung.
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
const { slots, parameter } = JSON.parse(readFileSync(join(here, '..', '..', 'presets', 'bausteine', 'mm_core.baustein.json'), 'utf8'));
const standard = Object.fromEntries(parameter.map((p) => [p.key, p.standard]));
const fov = 50;
const work = mkdtempSync(join(tmpdir(), 'bcs-menu-'));
after(() => rmSync(work, { recursive: true, force: true }));

function build() {
  writeFileSync(join(work, 'BcsMenuMath.h'), `#pragma once\n${slots.sharedTypes.find((s) => s.key === 'BcsMenuMath').code}\n`);
  copyFileSync(join(here, 'world-math', 'unreal-mini.h'), join(work, 'unreal-mini.h'));
  // "view": Ort und Richtung der Kamera, dann die Winkel der vier Ecken im Bild. "flight": Weg der Kamerafahrt.
  writeFileSync(join(work, 'main.cpp'), `#include "unreal-mini.h"
#include "BcsMenuMath.h"
int main(int, char** Arg)
{
	auto V = [&](int I) { return std::atof(Arg[I]); };
	if (Arg[1][0] == 'v')
	{
		const FVector Min(-V(2) * 0.5, -V(3) * 0.5, -500.0);
		const FVector Max(V(2) * 0.5, V(3) * 0.5, 2500.0);
		const FVector Place = BcsMenuMath::ViewPlace(Min, Max, V(4), V(5), V(6));
		const double Yaw = BcsMenuMath::ViewYaw(Min, Max, Place, V(7));
		std::printf("%f %f %f %f\\n", Place.X, Place.Y, Place.Z, Yaw);
		for (const double X : { Min.X, Max.X })
		{
			for (const double Y : { Min.Y, Max.Y })
			{
				const FVector Seen = BcsMenuMath::Turn(FVector(X - Place.X, Y - Place.Y, 0.0), -Yaw);
				std::printf("%f\\n", std::atan2(Seen.Y, Seen.X) / BcsMenuMath::DegToRad);
			}
		}
		return 0;
	}
	for (int Step = 0; Step <= 200; ++Step)
	{
		const FVector At = BcsMenuMath::Curve(FVector(0.0, 0.0, 0.0), FVector(0.0, 0.0, 1500.0), FVector(9000.0, 7000.0, 1500.0), FVector(10000.0, 10000.0, 500.0), BcsMenuMath::Ease(Step / 200.0));
		std::printf("%f %f %f\\n", At.X, At.Y, At.Z);
	}
}
`);
  const exe = join(work, process.platform === 'win32' ? 'menu.exe' : 'menu');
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
  if (errors.length) throw new Error(`BcsMenuMath lässt sich nicht übersetzen.\n${errors.join('\n')}`);
  return null;
}
const exe = build();
const skip = exe ? false : 'kein C++-Compiler';
const run = (...args) => execFileSync(exe, args.map(String), { encoding: 'utf8' }).trim().split(/\r?\n/).map((l) => l.split(' ').map(Number));

for (const [name, length, beam] of [['Boot', 1200, 400], ['Zerstörer', 15000, 2000], ['Frachter', 40000, 6000]]) {
  for (const angle of [standard.viewAngle, -standard.viewAngle, 180 - standard.viewAngle, standard.viewAngle - 180]) {
    test(`${name}, Blick aus ${angle} Grad: das ganze Schiff im Bild, links bleibt Platz`, { skip }, () => {
      const [[x, y, z], ...corners] = run('view', length, beam, angle, standard.viewDistance, standard.viewHeight, fov);
      assert.ok(Math.abs(Math.hypot(x, y) - length * standard.viewDistance) < 1);
      assert.ok(z > 0, 'Kamera über dem Wasser');
      const sides = corners.flat();
      assert.ok(Math.max(...sides) < fov / 2, `rechts abgeschnitten: ${Math.max(...sides)}`);
      // Der längste Knopf endet bei etwa 590 von 1920 Pixeln, das sind -10 Grad
      assert.ok((Math.max(...sides) + Math.min(...sides)) / 2 > 4, `Schiff nicht rechts der Mitte: ${sides}`);
      assert.ok(Math.min(...sides) > -10, `Schiff hinter dem Menü: ${Math.min(...sides)}`);
    });
  }
}

test('Kamerafahrt beginnt und endet ohne Sprung am richtigen Ort', { skip }, () => {
  const way = run('flight');
  assert.deepEqual(way[0].map(Math.abs), [0, 0, 0]);
  assert.deepEqual(way.at(-1), [10000, 10000, 500]);
  const steps = way.slice(1).map((p, i) => Math.hypot(...p.map((v, k) => v - way[i][k])));
  assert.ok(steps[0] < 1 && steps.at(-1) < 1, 'steht am Anfang und am Ende');
  assert.ok(Math.max(...steps) < 250, 'kein Sprung unterwegs');
});
