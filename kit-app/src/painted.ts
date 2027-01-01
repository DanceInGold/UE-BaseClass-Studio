/** Eigene Materialien in 3D. Jedes gibt es einmal, alle Bausätze und Kacheln teilen es sich. */
import * as THREE from 'three';
import { backend, type Entry } from './backend.js';
import { materialName, parseMaterial, usesOf, type MaterialText } from './paint.js';
import type { Loaded, Painted } from './scene.js';

/** Größer braucht es die Vorschau nicht, und eine 4K-Textur belegt sonst 85 MB. */
const MOST = 2048;
const shelf = new Map<string, { project: string; entry: Entry; text: MaterialText }>();
const made = new Map<string, { stamp: string; material: THREE.MeshStandardMaterial }>();
let tell: () => void = () => undefined;
/** Meldet, wenn sich eine Textur oder Farbe geändert hat. */
export const onPainted = (listener: () => void): void => { tell = listener; };

async function picture(url: string, color: boolean): Promise<THREE.Texture> {
  const image = await new THREE.ImageLoader().loadAsync(url).finally(() => URL.revokeObjectURL(url));
  const scale = Math.min(1, MOST / Math.max(image.width, image.height));
  const canvas = document.createElement('canvas');
  canvas.width = Math.max(1, Math.round(image.width * scale));
  canvas.height = Math.max(1, Math.round(image.height * scale));
  canvas.getContext('2d')!.drawImage(image, 0, 0, canvas.width, canvas.height);
  const map = new THREE.CanvasTexture(canvas);
  map.wrapS = map.wrapT = THREE.RepeatWrapping;
  // Die UVs in modules.bin zählen von oben
  map.flipY = false;
  map.colorSpace = color ? THREE.SRGBColorSpace : THREE.NoColorSpace;
  map.anisotropy = 8;
  return map;
}

function drop(material: THREE.MeshStandardMaterial) {
  for (const map of [material.map, material.normalMap, material.roughnessMap]) map?.dispose();
  material.dispose();
}

const colorUp = (material: THREE.MeshStandardMaterial, text: MaterialText) => material.color.set(text.tint).multiplyScalar(text.brightness);

/** Oberflächen in Metern bekommen ihre Lage aus dem Haus statt aus dem Modul, sonst beginnt das Muster an jedem Modul neu. Achsen wie in painted_uv.hlsl. */
export const PLACE_GLSL = /* glsl */ `
#include <uv_vertex>
#if defined(USE_INSTANCING) && defined(USE_MAPS_IN_METRES)
if (aInfo.x > 0.5) {
  mat3 pTurn = mat3(instanceMatrix);
  vec3 pPlace = (instanceMatrix * vec4(position, 1.0)).xyz;
  vec3 pNormal = normalize(pTurn * (normal / vec3(dot(pTurn[0], pTurn[0]), dot(pTurn[1], pTurn[1]), dot(pTurn[2], pTurn[2]))));
  // Achsen des Spiels: X aus der Front, Y nach rechts, Z nach oben
  vec3 pWorld = vec3(pPlace.z, -pPlace.x, pPlace.y), pN = vec3(pNormal.z, -pNormal.x, pNormal.y);
  vec3 pAlong = abs(pN.z) > 0.97 ? vec3(1.0, 0.0, 0.0) : normalize(cross(vec3(0.0, 0.0, 1.0), pN));
  vec2 pUv = -vec2(dot(pWorld, pAlong), dot(pWorld, cross(pN, pAlong))) / pSize;
  #ifdef USE_MAP
    vMapUv = pUv;
  #endif
  #ifdef USE_NORMALMAP
    vNormalMapUv = pUv;
  #endif
  #ifdef USE_AOMAP
    vAoMapUv = pUv;
  #endif
  #ifdef USE_ROUGHNESSMAP
    vRoughnessMapUv = pUv;
  #endif
  #ifdef USE_METALNESSMAP
    vMetalnessMapUv = pUv;
  #endif
}
#endif`;

function throughout(material: THREE.MeshStandardMaterial, size: number) {
  material.defines = { ...material.defines, USE_MAPS_IN_METRES: '' };
  material.userData.size = { value: size };
  material.onBeforeCompile = (shader) => {
    shader.uniforms.pSize = material.userData.size as { value: number };
    shader.vertexShader = shader.vertexShader.replace('#include <common>', '#include <common>\nattribute vec4 aInfo;\nuniform float pSize;').replace('#include <uv_vertex>', PLACE_GLSL);
  };
  material.customProgramCacheKey = () => 'bcs-painted';
}

function materialOf(name: string): THREE.MeshStandardMaterial {
  const { project, entry, text } = shelf.get(name)!;
  const known = made.get(name);
  if (known?.stamp === entry.stamp) {
    (known.material.userData.size as { value: number }).value = text.size;
    return known.material;
  }
  const material = new THREE.MeshStandardMaterial({ roughness: 0.8, metalness: 0 });
  colorUp(material, text);
  throughout(material, text.size);
  made.set(name, { stamp: entry.stamp, material });
  if (known) setTimeout(() => drop(known.material), 5000);
  const load = async (file: string | undefined, color: boolean) => (file ? picture(await backend.texture(project, entry.id, file), color) : null);
  // Fehlt ein Bild, gilt dafür dasselbe wie in Unreal: weiß, glatt, matt
  void Promise.allSettled([load(text.textures.color, true), load(text.textures.normal, false), load(text.textures.orm, false)]).then((all) => {
    const [map, normal, orm] = all.map((one) => (one.status === 'fulfilled' ? one.value : null));
    material.map = map ?? null;
    // DirectX zählt nach unten, genau wie die UVs hier
    material.normalMap = normal ?? null;
    if (orm) {
      material.aoMap = material.roughnessMap = material.metalnessMap = orm;
      material.roughness = material.metalness = 1;
    }
    material.needsUpdate = true;
    tell();
  });
  return material;
}

/** Der neue Stand aller Materialien. Farben wirken sofort. */
export function shelve(project: string, entries: Entry[]): void {
  const before = new Map(shelf);
  shelf.clear();
  for (const entry of entries) {
    const name = materialName(entry.id);
    const text = parseMaterial(entry.text);
    shelf.set(name, { project, entry, text });
    // Nur was sich auf der Platte geändert hat: Wer gerade am Regler zieht, ist schon weiter
    if (before.get(name)?.entry.text !== entry.text) recolor(name, text);
  }
}

/** Die Wand in der Ansicht eines Materials, nach seinem Namen. */
const walls = new Map<string, { geometry: THREE.BufferGeometry; size: number }>();

/** Zeigt Farbe und Größe, noch bevor sie gespeichert sind. */
export function recolor(name: string, text: MaterialText): void {
  const known = made.get(name);
  if (!known) return;
  const before = known.material.color.clone();
  colorUp(known.material, text);
  const wall = walls.get(name);
  const resized = wall !== undefined && wall.size !== text.size;
  if (resized) {
    wall.size = text.size;
    inMetres(wall.geometry, text.size);
  }
  if (resized || !before.equals(known.material.color)) tell();
}

/** Ein Bild deckt `size` Meter. */
function inMetres(wall: THREE.BufferGeometry, size: number) {
  const [flat, place, normal] = [wall.getAttribute('uv'), wall.getAttribute('position'), wall.getAttribute('normal')];
  for (let i = 0; i < flat.count; i++) {
    const side = Math.abs(normal.getX(i)) > 0.5;
    const top = Math.abs(normal.getY(i)) > 0.5;
    flat.setXY(i, (side ? place.getZ(i) : place.getX(i)) / size, (top ? place.getZ(i) : -place.getY(i)) / size);
  }
  flat.needsUpdate = true;
}

/** Was ein Gebäude trägt. Materialien, die es nicht mehr gibt, zählen nicht. */
export const wornBy = (entry: Entry) => usesOf(entry).filter((use) => !use.material || shelf.has(use.material));

/** Ändert sich, wenn das Gebäude mit seinen Materialien neu gebaut werden muss. */
export function lookOf(entry: Entry): string {
  const uses = wornBy(entry);
  if (!uses.length) return entry.stamp;
  const names = [...new Set(uses.map((use) => use.material))].filter(Boolean);
  return [entry.stamp, JSON.stringify(uses), ...names.map((name) => `${shelf.get(name)!.entry.stamp}/${shelf.get(name)!.text.size}`)].join('|');
}

export function paintedFor(entry: Entry): Painted {
  return new Map([...new Set(wornBy(entry).map((use) => use.material))].filter(Boolean).map((name) => [name, { material: materialOf(name), size: shelf.get(name)!.text.size }]));
}

/** Ein Material allein: auf einer Kugel mit den UVs des Bildes und auf einer Wand in Metern. */
export function materialStage(entry: Entry): Loaded {
  const name = materialName(entry.id);
  const { size } = shelf.get(name)!.text;
  const material = materialOf(name);
  const ball = new THREE.SphereGeometry(1, 96, 64);
  ball.translate(0, 1, 0);
  const uv = ball.getAttribute('uv');
  for (let i = 0; i < uv.count; i++) uv.setXY(i, uv.getX(i) * 2, 1 - uv.getY(i));
  const wall = new THREE.BoxGeometry(6, 3, 0.2);
  wall.translate(0, 1.5, 0);
  inMetres(wall, size);
  walls.set(name, { geometry: wall, size });
  const modules: Loaded['modules'] = new Map();
  for (const [id, geometry] of [['Ball', ball], ['Wall', wall]] as const) {
    geometry.clearGroups();
    geometry.addGroup(0, geometry.index!.count, 0);
    modules.set(id, { geometry, materials: [material], triangles: geometry.index!.count / 3, size: [0, 0, 0] });
  }
  return { modules, slots: new Map(), dispose: () => [ball, wall].forEach((geometry) => geometry.dispose()) };
}
