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
	// Winkel des Menüs, Platz des Spielers auf dem Deck, seine Blickrichtung, wie steil es am Ende hinab geht
	const FVector From = BcsMenuMath::Turn(FVector(22500.0, 0.0, 1800.0), V(2));
	const FVector Goal(V(3), 300.0, 2200.0);
	const double FromYaw = V(2) + 180.0 - 8.0;
	const double Side = BcsMenuMath::FlightSide(From, Goal, V(4));
	for (int Step = 0; Step <= 240; ++Step)
	{
		FVector At;
		double Yaw = 0.0, Pitch = 0.0, Turned = 0.0;
		BcsMenuMath::Flight(From, FromYaw, -3.0, Goal, V(4), -5.0, Side, static_cast<int>(V(5)), Step / 240.0, At, Yaw, Pitch, Turned);
		// Am nächsten zur Bildmitte: der Teil des Rumpfs, den die Kamera am besten sieht
		double Seen = 180.0;
		for (const double Along : { -7500.0, -3750.0, 0.0, 3750.0, 7500.0 })
		{
			Seen = std::min(Seen, std::fabs(BcsMenuMath::Wrap(std::atan2(-At.Y, Along - At.X) / BcsMenuMath::DegToRad - Yaw)));
		}
		std::printf("%f %f %f %f %f %f %f\\n", At.X, At.Y, At.Z, BcsMenuMath::Wrap(Yaw), Pitch, Seen, Turned);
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

test('Kamerafahrt: ohne Sprung von der Menü-Kamera in die Augen des Spielers, das Schiff bleibt im Bild', { skip }, () => {
  const turn = (a, b) => Math.abs(((a - b + 540) % 360) - 180);
  for (const angle of [35, -35, 145, -145]) {
    for (const place of [-5000, 0, 5000]) {
      for (let view = -180; view < 180; view += 30) {
        for (const descent of [0, 1, 2, 3]) {
          const what = `Menü ${angle} Grad, Platz ${place}, Blick ${view} Grad, Weg ${descent}`;
          const way = run('flight', angle, place, view, descent);
          const [first, last] = [way[0], way.at(-1)];
          assert.ok(turn(first[3], angle + 172) < 0.01 && Math.abs(first[4] + 3) < 0.01, `${what}: beginnt mit dem Blick des Menüs`);
          assert.ok(Math.hypot(last[0] - place, last[1] - 300, last[2] - 2200) < 0.01, `${what}: endet beim Spieler`);
          assert.ok(turn(last[3], view) < 0.01 && Math.abs(last[4] + 5) < 0.01 && last[6] === 1, `${what}: endet mit seinem Blick`);
          const steps = way.slice(1).map((p, i) => [Math.hypot(p[0] - way[i][0], p[1] - way[i][1], p[2] - way[i][2]), turn(p[3], way[i][3]) * Math.cos((p[4] * Math.PI) / 180)]);
          assert.ok(steps[0][0] < 1 && steps.at(-1)[0] < 1, `${what}: steht am Anfang und am Ende`);
          assert.ok(Math.max(...steps.map((d) => d[0])) < 600, `${what}: kein Sprung`);
          assert.ok(Math.max(...steps.map((d) => d[1])) < 2.5, `${what}: dreht sich nicht ruckartig`);
          // 60 Bilder je Sekunde. Dicht am Spieler füllt das Deck das Bild ohnehin
          const lost = way.filter((p) => p[5] > 38 && Math.hypot(p[0] - place, p[1] - 300) > 1800).length;
          assert.ok(lost < 18, `${what}: ${lost} Bilder ohne Schiff`);
        }
      }
    }
  }
});
