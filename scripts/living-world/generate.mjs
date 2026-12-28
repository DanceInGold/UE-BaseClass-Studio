#!/usr/bin/env node
/**
 * Erzeugt Modelle und Texturen der lebendigen Welt. Alles ist berechnet und immer gleich, darum liegt es nicht im Repo.
 *
 *   node scripts/living-world/generate.mjs [Zielordner]
 */
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { writeMeshes } from './mesh.mjs';
import { trees } from './trees.mjs';
import { buildings } from './buildings.mjs';
import { harbor } from './harbor.mjs';
import { quays } from './quays.mjs';
import { animals } from './animals.mjs';
import { misc } from './misc.mjs';
import { textures, writeTextures } from './textures.mjs';

const here = dirname(fileURLToPath(import.meta.url));

export const allMeshes = () => [...trees(), ...buildings(), ...harbor(), ...quays(), ...animals(), ...misc()];

/** Schreibt models.bin und textures.bin. Liefert Zahlen für die Ausgabe. */
export function generate(target) {
  mkdirSync(target, { recursive: true });
  const meshes = allMeshes();
  const models = writeMeshes(meshes);
  writeFileSync(join(target, 'models.bin'), models);
  const stars = JSON.parse(readFileSync(join(here, 'data', 'stars.json'), 'utf8')).sterne;
  const images = writeTextures(textures(stars));
  writeFileSync(join(target, 'textures.bin'), images);
  return { meshes: meshes.length, triangles: meshes.reduce((n, m) => n + m.mesh.triangleCount, 0), megabytes: (models.length + images.length) / 1048576 };
}

if (process.argv[1] && import.meta.url === pathToFileURL(resolve(process.argv[1])).href) {
  const target = resolve(process.argv[2] ?? join(here, '..', '..', 'out', 'living-world'));
  const result = generate(target);
  console.log(`${result.meshes} Modelle mit ${result.triangles.toLocaleString('de-DE')} Dreiecken und die Texturen: ${target} (${result.megabytes.toFixed(0)} MB)`);
}
