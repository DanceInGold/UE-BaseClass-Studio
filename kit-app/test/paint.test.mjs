/** Eigene Materialien: Dateien von Substance Painter erkennen, zuweisen, und in Unreal (paint.py) kommt dasselbe an wie in der Vorschau. */
import { spawnSync } from 'node:child_process';
import { mkdtempSync, readFileSync, rmSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import * as THREE from 'three';
import { expect, test } from 'vitest';
import { parseModules } from '../src/kitFile.ts';
import { applyPaint, choose, chosen, describeSlot, groupFiles, inMetres, readFileName, slotsOf } from '../src/paint.ts';
import { RULES } from '../src/rules.ts';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const python = ['python3', 'python'].find((command) => spawnSync(command, ['--version']).status === 0);
const read = (file) => { const data = readFileSync(file); return parseModules(data.buffer.slice(data.byteOffset, data.byteOffset + data.length)); };

test('erkennt die drei Bilder von Substance Painter am Namen', () => {
  expect(readFileName('Mk45_Barrel+Cradle_MK45BarrelMaterial_BaseColor.png')).toEqual({ material: 'Mk45_Barrel+Cradle_MK45BarrelMaterial', channel: 'color' });
  expect(readFileName('Mk45_OcclusionRoughnessMetallic.png').channel).toBe('orm');
  expect(readFileName('Mk45_Normal.png').channel).toBe('normal');
  expect(readFileName('mk45_base_color.PNG').channel).toBe('color');
  expect(readFileName('Mk45_Height.png')).toBe(null);
  const { sets, unknown } = groupFiles(['A+B_BaseColor.png', 'A+B_Normal.png', 'C_ORM.png', 'C_Normal.tga', 'Foto.png'].map((name) => ({ name })));
  expect([...sets].map(([name, set]) => [name, Object.keys(set)])).toEqual([['A_B', ['color', 'normal']], ['C', ['orm']]]);
  expect(unknown).toEqual(['C_Normal.tga', 'Foto.png']);
});

test('das einzelne Modul zählt mehr als das ganze Gebäude', () => {
  let uses = choose([], '', 'a', 'X');
  uses = choose(uses, 'Wall_A', 'a', '');
  expect([chosen(uses, 'Wall_A', 'a'), chosen(uses, 'Door_A', 'a'), chosen(uses, 'Door_A', 'b')]).toEqual(['', 'X', '']);
  expect(choose(uses, 'Wall_A', 'a', null)).toEqual([{ module: '', slot: 'a', material: 'X' }]);
  expect(choose(uses, '', 'a', 'Y').length).toBe(2);
});

test('jedes Teil hat seinen Namen, auch mit derselben Oberfläche', () => {
  expect(['BCS_Surface:1', 'M_Putz', 'BCS_Surface:22:Fensterrahmen'].map(describeSlot)).toEqual([{ label: 'Backstein', surface: '' }, { label: 'Putz', surface: '' }, { label: 'Fensterrahmen', surface: 'Weiß gestrichen' }]);
  expect(['BCS_Surface:1:Laibung', 'BCS_Surface:5', 'M_Putz'].map(inMetres)).toEqual([true, false, false]);
  const slots = (region) => read(join(root, 'kit-app', 'public', 'builtin', region, 'modules.bin')).flatMap(slotsOf);
  expect(slots('Hall')).toEqual(expect.arrayContaining(['BCS_Surface:9', 'BCS_Surface:9:Fensterrahmen', 'BCS_Surface:9:Laibung']));
  expect(slots('Modern')).toEqual(expect.arrayContaining(['BCS_Surface:10', 'BCS_Surface:10:Balkon']));
  // Ohne eigene Materialien bleibt ein Abschnitt je Modul, mit einem trägt es nur der Rahmen
  const window = read(join(root, 'kit-app', 'public', 'builtin', 'Hall', 'modules.bin')).find(({ name }) => name === 'Window_A');
  expect(applyPaint([window], [])[0].sections).toEqual([{ slot: 'BCS_Surface', triangles: window.indices.length / 3 }]);
  const frame = window.sections.find(({ part }) => part === 'Fensterrahmen');
  expect(applyPaint([window], choose([], '', 'BCS_Surface:9:Fensterrahmen', 'Weiss'))[0].sections[1]).toEqual({ slot: 'Paint_Weiss', triangles: frame.triangles });
});

test.skipIf(!python)('Unreal bekommt dieselben Module wie die Vorschau, jedes Bild steht aufrecht und ungespiegelt', () => {
  const work = mkdtempSync(join(tmpdir(), 'bcs-paint-'));
  for (const region of ['North', 'Modern', 'Hall', 'Quay']) {
    const file = join(root, 'kit-app', 'public', 'builtin', region, 'modules.bin');
    const meshes = read(file);
    const slots = [...new Set(meshes.flatMap(slotsOf))];
    // Alles bis auf die häufigste Oberfläche, dazu ein Modul mit Ausnahme
    const uses = slots.slice(1).map((slot, index) => ({ module: '', slot, material: index % 2 ? 'Eins' : 'Zwei' }));
    uses.push({ module: meshes[0].name, slot: slots[0], material: 'Drei' }, { module: meshes[1].name, slot: slots[1], material: '' });
    const result = join(work, 'modules.bin');
    const { status, stdout, stderr } = spawnSync(python, [join(root, 'scripts', 'test', 'building-kit-paint.py'), join(root, 'plugin', 'BcsLivingWorld', 'Content', 'Python', 'bcs_living_world'), file, JSON.stringify(uses), result], { encoding: 'utf8' });
    expect(status, stderr).toBe(0);
    const [game, shown] = [read(result), applyPaint(meshes, uses)];
    const told = JSON.parse(stdout);
    expect(told.chosen).toEqual(['', 'X']);
    expect(told.fill).toEqual(RULES.surfaces.filter((surface) => surface.fill).map((surface) => surface.kind));
    new THREE.Color('#e0785a').multiplyScalar(1.5).toArray().forEach((value, index) => expect(told.color[index]).toBeCloseTo(value, 4));
    expect(game.flatMap((mesh) => mesh.sections.map((section) => section.slot))).toEqual(expect.arrayContaining(['Paint_Eins', 'Paint_Zwei', 'Paint_Drei', 'BCS_Surface']));
    let checked = 0;
    game.forEach((mesh, index) => {
      expect(mesh.sections).toEqual(shown[index].sections);
      expect(Buffer.from(mesh.indices.buffer).equals(Buffer.from(shown[index].indices.buffer)), mesh.name).toBe(true);
      expect(Buffer.from(mesh.corners.buffer).equals(Buffer.from(shown[index].corners.buffer)), mesh.name).toBe(true);
      expect(mesh.indices.length).toBe(meshes[index].indices.length);
      let at = 0;
      for (const { slot, triangles } of mesh.sections) {
        for (let i = 0; i < triangles; i++, at += 3) {
          if (!slot.startsWith('Paint_')) continue;
          const [a, b, c] = [0, 1, 2].map((k) => mesh.corners.subarray(mesh.indices[at + k] * 12, mesh.indices[at + k] * 12 + 12));
          const [eu, ev, fu, fv] = [b[6] - a[6], b[7] - a[7], c[6] - a[6], c[7] - a[7]];
          const det = eu * fv - fu * ev;
          // Nur ebene Flächen: An Rundungen teilen sich Dreiecke ihre Ecken
          if (Math.abs(det) < 1e-6 || [3, 4, 5].some((k) => Math.abs(a[k] - b[k]) + Math.abs(a[k] - c[k]) > 1e-4)) continue;
          const down = [0, 1, 2].map((k) => ((c[k] - a[k]) * eu - (b[k] - a[k]) * fu) / det);
          const along = [0, 1, 2].map((k) => ((b[k] - a[k]) * fv - (c[k] - a[k]) * ev) / det);
          const size = Math.hypot(...down);
          if (down[2] > 0.06 * size) throw new Error(`${mesh.name}: steht auf dem Kopf`);
          const side = (along[1] * down[2] - along[2] * down[1]) * a[3] + (along[2] * down[0] - along[0] * down[2]) * a[4] + (along[0] * down[1] - along[1] * down[0]) * a[5];
          if (side < 0) throw new Error(`${mesh.name}: gespiegelt`);
          checked++;
        }
      }
    });
    expect(checked).toBeGreaterThan(10);
  }
  rmSync(work, { recursive: true, force: true });
});
