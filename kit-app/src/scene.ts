/** Bausätze in 3D: aus Modulen Häuser, aus Oberflächen des Spiels Materialien. */
import * as THREE from 'three';
import { SURFACE_SLOT, type ModuleMesh, type OwnMaterial, type PaintUse } from './kitFile.js';
import type { Part } from './layout.js';
import { applyPaint, PAINT_PREFIX, slotsOf } from './paint.js';

/**
 * Achsen: Im Spiel zeigt X aus der Front, Y nach rechts, Z nach oben, linkshändig und in cm. Hier zeigt die Front nach +Z.
 * Das Spiegeln dreht auch die Reihenfolge der Ecken so, wie three.js sie braucht.
 */
export const toScene = (x: number, y: number, z: number): [number, number, number] => [-y / 100, z / 100, x / 100];

/** Eigene Materialien nach Namen. Sie gehören nicht zum Bausatz und bleiben, wenn er geht. */
export type Painted = Map<string, { material: THREE.Material; /** Meter je Bild. */ size: number }>;

export interface Loaded {
  /** Oberflächen je Modul, wie sie aus Blender kommen. */
  slots: Map<string, string[]>;
  modules: Map<string, { geometry: THREE.BufferGeometry; materials: THREE.Material[]; triangles: number; size: [number, number, number] }>;
  dispose(): void;
}

/** Eine kurze Fassung von building.hlsl: Farbe, Fugen und Ziegel, ohne Wetter und Nacht. */
const SURFACE_GLSL = /* glsl */ `
float lwHash(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float lwNoise(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f); return mix(mix(lwHash(i), lwHash(i + vec2(1, 0)), f.x), mix(lwHash(i + vec2(0, 1)), lwHash(i + vec2(1, 1)), f.x), f.y); }
vec3 lwSurface(int kind, vec2 uv, vec2 part, float house, out float rough, out float metal) {
  rough = 0.85; metal = 0.0;
  if (kind == 26) kind = house < 0.4 ? 0 : 1;
  vec2 size = vec2(0.0); float shift = 0.0, gap = 0.008;
  if (kind == 1) { size = vec2(0.24, 0.075); shift = 0.5; gap = 0.006; }
  else if (kind == 2 || kind == 20) { size = vec2(0.62, 0.31); shift = 0.37; gap = 0.012; }
  else if (kind == 3) { size = vec2(3.7, 0.17); shift = 0.31; }
  else if (kind == 7) size = vec2(0.23, 0.34);
  else if (kind == 8) { size = vec2(0.26, 0.21); shift = 0.5; }
  else if (kind == 13) size = vec2(0.27, 0.36);
  else if (kind == 18) size = vec2(8.0, 0.055);
  else if (kind == 9) size = vec2(0.45, 40.0);
  else if (kind == 10) { size = vec2(2.4, 1.2); gap = 0.006; }
  float rnd = 0.5, groove = 0.0;
  if (size.x > 0.0) {
    vec2 q = uv / size; q.x += floor(q.y) * shift;
    vec2 cell = floor(q), f = fract(q), edge = min(f, 1.0 - f) * size;
    // Aus der Ferne ist eine Fuge schmaler als ein Pixel und verschwindet, statt zu flimmern
    vec2 w = fwidth(uv); float blur = max(w.x, w.y), seen = clamp(1.0 - blur / (min(size.x, size.y) * 0.7), 0.0, 1.0);
    rnd = mix(0.5, lwHash(cell + 17.0), seen);
    groove = (1.0 - smoothstep(0.0, gap + blur, min(edge.x, edge.y))) * seen;
    if (kind == 7 || kind == 13) groove = max(smoothstep(0.82, 1.0, f.y) * 0.8, smoothstep(0.75, 1.0, abs(f.x - 0.5) * 2.0) * 0.6) * seen;
  }
  float fine = lwNoise(uv * 9.0 + house * 7.0), large = lwNoise(uv * 0.7 + house * 31.0);
  vec3 render = house < 0.22 ? vec3(0.80, 0.77, 0.70) : house < 0.42 ? vec3(0.76, 0.66, 0.48) : house < 0.56 ? vec3(0.70, 0.49, 0.27) : house < 0.68 ? vec3(0.66, 0.39, 0.29) : house < 0.84 ? vec3(0.82, 0.80, 0.76) : vec3(0.70, 0.62, 0.50);
  vec3 paint = house < 0.30 ? vec3(0.30, 0.055, 0.035) : house < 0.44 ? vec3(0.62, 0.40, 0.13) : house < 0.66 ? vec3(0.74, 0.73, 0.69) : house < 0.78 ? vec3(0.16, 0.25, 0.30) : house < 0.90 ? vec3(0.13, 0.20, 0.14) : vec3(0.50, 0.55, 0.55);
  vec3 accent = house < 0.2 ? vec3(0.05, 0.13, 0.10) : house < 0.4 ? vec3(0.05, 0.10, 0.18) : house < 0.6 ? vec3(0.22, 0.05, 0.04) : house < 0.8 ? vec3(0.18, 0.10, 0.05) : vec3(0.09, 0.17, 0.20);
  vec3 c = render * mix(0.86, 1.05, fine);
  if (kind == 1) c = mix(mix(vec3(0.30, 0.095, 0.055), vec3(0.46, 0.19, 0.11), rnd) * (0.75 + 0.4 * fine), vec3(0.50, 0.47, 0.42), groove);
  else if (kind == 2 || kind == 20) c = mix(vec3(0.36, 0.33, 0.28), vec3(0.52, 0.48, 0.41), rnd) * (0.72 + 0.5 * fine) * (1.0 - 0.45 * groove) * (kind == 20 ? 0.72 : 1.0);
  else if (kind == 3) { c = paint * (0.86 + 0.24 * rnd) * (1.0 - 0.55 * groove); rough = 0.7; }
  else if (kind == 4) { c = vec3(0.085, 0.052, 0.033) * (0.7 + 0.7 * lwNoise(uv * vec2(3.0, 30.0))); rough = 0.75; }
  else if (kind == 5) { c = vec3(0.02, 0.03, 0.04); rough = 0.07; }
  else if (kind == 6) { c = vec3(0.66, 0.64, 0.59); rough = 0.6; }
  else if (kind == 7) c = mix(vec3(0.38, 0.12, 0.055), vec3(0.58, 0.25, 0.13), rnd) * (0.7 + 0.5 * fine) * (1.0 - 0.6 * groove);
  else if (kind == 8) { c = mix(vec3(0.055, 0.062, 0.072), vec3(0.14, 0.15, 0.165), rnd) * (1.0 - 0.5 * groove); rough = 0.5; }
  else if (kind == 9) { c = house < 0.4 ? vec3(0.42, 0.43, 0.44) : house < 0.7 ? vec3(0.28, 0.08, 0.05) : vec3(0.12, 0.22, 0.20); c *= 1.0 - 0.4 * groove; rough = 0.42; metal = house < 0.4 ? 0.8 : 0.0; }
  else if (kind == 10) c = mix(vec3(0.40, 0.39, 0.37), vec3(0.50, 0.49, 0.46), large) * (0.85 + 0.25 * fine) * (1.0 - 0.4 * groove);
  else if (kind == 11) { c = vec3(0.23, 0.22, 0.21) * (0.7 + 0.6 * fine); rough = 0.95; }
  else if (kind == 12) { vec2 p = abs(fract(uv * vec2(2.0, 3.0)) - 0.5); c = accent * (1.15 - 0.5 * smoothstep(0.36, 0.42, max(p.x, p.y))); rough = 0.45; }
  else if (kind == 13) { c = mix(house > 0.72 ? vec3(0.03, 0.12, 0.11) : vec3(0.085, 0.09, 0.10), vec3(0.16, 0.17, 0.18), rnd * 0.5) * (1.0 - 0.5 * groove); rough = 0.28; }
  else if (kind == 14) { c = vec3(0.74, 0.69, 0.58); rough = 0.9; }
  else if (kind == 15) { vec2 e = min(fract(uv / vec2(1.5, 3.4)), 1.0 - fract(uv / vec2(1.5, 3.4))) * vec2(1.5, 3.4); float frame = 1.0 - smoothstep(0.03, 0.05, min(e.x, e.y)); c = mix(vec3(0.025, 0.05, 0.065), vec3(0.32), frame); rough = mix(0.06, 0.4, frame); }
  else if (kind == 16) { c = house < 0.45 ? vec3(0.55, 0.36, 0.03) : vec3(0.05, 0.13, 0.30); rough = 0.5; }
  else if (kind == 17) { float t = fract(part.x * 7.0 + house * 5.0); c = t < 0.2 ? vec3(0.42, 0.06, 0.04) : t < 0.4 ? vec3(0.03, 0.13, 0.30) : t < 0.55 ? vec3(0.50, 0.24, 0.03) : t < 0.7 ? vec3(0.03, 0.22, 0.14) : t < 0.85 ? vec3(0.42, 0.43, 0.43) : vec3(0.10, 0.10, 0.12); c *= 0.85 + 0.3 * fine; rough = 0.55; }
  else if (kind == 18) { c = accent * 1.6 * (1.0 - 0.6 * groove); rough = 0.6; }
  else if (kind == 19) { c = mix(vec3(0.78, 0.75, 0.68), house < 0.5 ? vec3(0.55, 0.05, 0.04) : vec3(0.04, 0.16, 0.22), step(0.5, fract(uv.x * 4.0))); rough = 0.9; }
  else if (kind == 21) c = vec3(0.8, 0.6, 0.4);
  else if (kind == 22) { c = vec3(0.80, 0.80, 0.78); rough = 0.5; }
  else if (kind == 23) { c = fract(uv.y / 7.0) < 0.5 ? vec3(0.55, 0.035, 0.03) : vec3(0.80, 0.79, 0.76); rough = 0.45; }
  else if (kind == 24) { c = house < 0.5 ? vec3(0.16, 0.38, 0.30) : vec3(0.75, 0.52, 0.16); metal = house < 0.5 ? 0.0 : 0.9; rough = 0.5; }
  else if (kind == 25) { c = house < 0.25 ? vec3(0.72, 0.72, 0.70) : house < 0.5 ? vec3(0.03, 0.12, 0.28) : house < 0.7 ? vec3(0.38, 0.05, 0.035) : house < 0.85 ? vec3(0.03, 0.20, 0.15) : vec3(0.20, 0.10, 0.05); rough = 0.4; }
  if (kind != 5 && kind != 15) c *= mix(0.9, 1.05, large);
  return c * mix(0.45, 1.0, part.y);
}`;

/** Oberflächen des Spiels, alle in einem Material. `aHouse` verschiebt die Farbe je Haus. */
export function surfaceMaterial(): THREE.MeshStandardMaterial {
  const material = new THREE.MeshStandardMaterial({ side: THREE.FrontSide });
  material.onBeforeCompile = (shader) => {
    shader.vertexShader = shader.vertexShader
      .replace('#include <common>', '#include <common>\nattribute vec4 aInfo;\n#ifdef USE_INSTANCING\nattribute float aHouse;\n#endif\nvarying vec4 vInfo;\nvarying vec2 vPlace;\nvarying float vHouse;')
      .replace('#include <begin_vertex>', '#include <begin_vertex>\nvInfo = aInfo; vPlace = uv;\n#ifdef USE_INSTANCING\nvHouse = aHouse;\n#else\nvHouse = 0.1;\n#endif');
    shader.fragmentShader = shader.fragmentShader
      .replace('#include <common>', `#include <common>\nvarying vec4 vInfo;\nvarying vec2 vPlace;\nvarying float vHouse;\n${SURFACE_GLSL}`)
      .replace('#include <color_fragment>', '#include <color_fragment>\nfloat lwRough, lwMetal;\ndiffuseColor.rgb = lwSurface(int(vInfo.x + 0.5), vPlace, vInfo.zw, vHouse, lwRough, lwMetal);')
      .replace('#include <roughnessmap_fragment>', 'float roughnessFactor = lwRough;')
      .replace('#include <metalnessmap_fragment>', 'float metalnessFactor = lwMetal;');
  };
  material.customProgramCacheKey = () => 'bcs-surface';
  return material;
}

async function ownMaterial(entry: OwnMaterial, texture: (name: string) => Promise<string>, changed: () => void): Promise<THREE.MeshStandardMaterial> {
  const emission = new THREE.Color().setRGB(entry.emission[0]!, entry.emission[1]!, entry.emission[2]!);
  const material = new THREE.MeshStandardMaterial({ color: new THREE.Color().setRGB(entry.color[0]!, entry.color[1]!, entry.color[2]!), roughness: entry.roughness, metalness: entry.metallic, emissive: emission });
  const load = async (name: string | undefined, color: boolean) => {
    if (!name) return null;
    const url = await texture(name);
    const map = await new THREE.TextureLoader().loadAsync(url).finally(() => URL.revokeObjectURL(url));
    map.wrapS = map.wrapT = THREE.RepeatWrapping;
    // Die UVs in modules.bin zählen schon von oben
    map.flipY = false;
    map.colorSpace = color ? THREE.SRGBColorSpace : THREE.NoColorSpace;
    map.anisotropy = 8;
    return map;
  };
  // Fehlt eine Textur, bleibt die Farbe
  void Promise.allSettled([load(entry.textures.color, true), load(entry.textures.roughness, false), load(entry.textures.metallic, false), load(entry.textures.normal, false), load(entry.textures.emission, true)]).then((all) => {
    const [map, rough, metal, normal, glow] = all.map((one) => (one.status === 'fulfilled' ? one.value : null));
    if (map) { material.map = map; material.color.set(0xffffff); }
    if (rough) { material.roughnessMap = rough; material.roughness = 1; }
    if (metal) { material.metalnessMap = metal; material.metalness = 1; }
    if (normal) {
      material.normalMap = normal;
      // Blender zählt nach oben, die gedrehten UVs nach unten
      material.normalScale.set(1, -1);
    }
    if (glow) { material.emissiveMap = glow; material.emissive.set(0xffffff); }
    material.needsUpdate = true;
    changed();
  });
  return material;
}

/** Geometrie und Materialien aller Module eines Bausatzes. */
export async function loadKit(meshes: ModuleMesh[], own: OwnMaterial[], texture: (name: string) => Promise<string>, changed: () => void = () => {}, uses: PaintUse[] = [], painted: Painted = new Map()): Promise<Loaded> {
  const surface = surfaceMaterial();
  const materials = new Map<string, THREE.Material>([[SURFACE_SLOT, surface]]);
  for (const entry of own) materials.set(entry.name, await ownMaterial(entry, texture, changed));
  const modules: Loaded['modules'] = new Map();
  for (const mesh of applyPaint(meshes, uses)) {
    const count = mesh.corners.length / 12;
    const [position, normal, uv, info] = [new Float32Array(count * 3), new Float32Array(count * 3), new Float32Array(count * 2), new Float32Array(count * 4)];
    for (let i = 0; i < count; i++) {
      const c = mesh.corners.subarray(i * 12, i * 12 + 12);
      position.set(toScene(c[0]!, c[1]!, c[2]!), i * 3);
      normal.set([-c[4]!, c[5]!, c[3]!], i * 3);
      uv.set([c[6]!, c[7]!], i * 2);
      info.set([c[8]!, c[9]!, c[10]!, c[11]!], i * 4);
    }
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute('position', new THREE.BufferAttribute(position, 3));
    geometry.setAttribute('normal', new THREE.BufferAttribute(normal, 3));
    geometry.setAttribute('uv', new THREE.BufferAttribute(uv, 2));
    geometry.setAttribute('aInfo', new THREE.BufferAttribute(info, 4));
    geometry.setIndex(new THREE.BufferAttribute(mesh.indices, 1));
    let start = 0;
    const scaled = new Set<number>();
    const used: THREE.Material[] = [];
    for (const section of mesh.sections) {
      geometry.addGroup(start, section.triangles * 3, used.length);
      const paint = section.slot.startsWith(PAINT_PREFIX) ? painted.get(section.slot.slice(PAINT_PREFIX.length)) : undefined;
      used.push(paint?.material ?? materials.get(section.slot) ?? surface);
      for (const corner of paint ? mesh.indices.subarray(start, start + section.triangles * 3) : []) {
        if (scaled.has(corner) || !info[corner * 4]) continue;
        scaled.add(corner);
        uv[corner * 2]! /= paint!.size;
        uv[corner * 2 + 1]! /= paint!.size;
      }
      start += section.triangles * 3;
    }
    geometry.computeBoundingBox();
    const box = geometry.boundingBox!.getSize(new THREE.Vector3());
    modules.set(mesh.name, { geometry, materials: used, triangles: mesh.indices.length / 3, size: [box.x, box.z, box.y] });
  }
  return {
    modules,
    slots: new Map(meshes.map((mesh) => [mesh.name, slotsOf(mesh)])),
    dispose() {
      for (const { geometry } of modules.values()) geometry.dispose();
      for (const material of materials.values()) {
        if (material instanceof THREE.MeshStandardMaterial) for (const map of [material.map, material.roughnessMap, material.metalnessMap, material.normalMap, material.emissiveMap]) map?.dispose();
        material.dispose();
      }
    },
  };
}

export interface PlacedPart extends Part {
  /** 0 bis 1, dieselbe Zahl für alle Teile eines Hauses. */
  house: number;
}

/** Alle Teile, je Modul ein Aufruf an die Grafikkarte. `userData.module` nennt das Modul. */
export function buildGroup(kit: Loaded, parts: PlacedPart[]): THREE.Group {
  const group = new THREE.Group();
  const by = new Map<string, PlacedPart[]>();
  for (const part of parts) by.set(part.module, [...(by.get(part.module) ?? []), part]);
  const matrix = new THREE.Matrix4();
  const turn = new THREE.Quaternion();
  const up = new THREE.Vector3(0, 1, 0);
  const size = new THREE.Vector3();
  for (const [name, list] of by) {
    const known = kit.modules.get(name);
    if (!known) continue;
    // Eigene Hülle um die Geometrie: aHouse gehört zu dieser Gruppe, der Rest wird geteilt
    const geometry = new THREE.BufferGeometry();
    for (const [key, value] of Object.entries(known.geometry.attributes)) geometry.setAttribute(key, value);
    geometry.setIndex(known.geometry.index);
    for (const { start, count, materialIndex } of known.geometry.groups) geometry.addGroup(start, count, materialIndex);
    geometry.setAttribute('aHouse', new THREE.InstancedBufferAttribute(new Float32Array(list.map((part) => part.house)), 1));
    const mesh = new THREE.InstancedMesh(geometry, known.materials, list.length);
    list.forEach((part, index) => {
      const at = new THREE.Vector3(...toScene(part.x, part.y, part.z));
      mesh.setMatrixAt(index, matrix.compose(at, turn.setFromAxisAngle(up, (-part.yaw * Math.PI) / 180), size.set(part.along ?? 1, 1, part.depth ?? 1)));
    });
    mesh.castShadow = mesh.receiveShadow = true;
    mesh.userData.module = name;
    group.add(mesh);
  }
  return group;
}

export function disposeGroup(group: THREE.Group): void {
  // Die Geometrie der Module teilen sich viele Gruppen, sie bleibt
  for (const child of group.children) if (child instanceof THREE.InstancedMesh) child.dispose();
}

/** Sonne, Himmel und Spiegelungen für Vorschau und Ansicht. */
export function makeStage(renderer: THREE.WebGLRenderer, shadows: boolean): { scene: THREE.Scene; sun: THREE.DirectionalLight } {
  const scene = new THREE.Scene();
  const sky = new THREE.Scene();
  const dome = new THREE.Mesh(
    new THREE.SphereGeometry(50, 32, 16),
    new THREE.ShaderMaterial({
      side: THREE.BackSide,
      vertexShader: 'varying vec3 vDir; void main() { vDir = position; gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }',
      fragmentShader: 'varying vec3 vDir; void main() { float h = normalize(vDir).y; vec3 c = h > 0.0 ? mix(vec3(0.85, 0.9, 0.95), vec3(0.25, 0.42, 0.72), pow(h, 0.5)) : mix(vec3(0.55, 0.55, 0.52), vec3(0.2, 0.2, 0.19), min(1.0, -h * 3.0)); gl_FragColor = vec4(c, 1.0); }',
    }),
  );
  sky.add(dome);
  const pmrem = new THREE.PMREMGenerator(renderer);
  scene.environment = pmrem.fromScene(sky, 0.02).texture;
  scene.environmentIntensity = 0.75;
  pmrem.dispose();
  dome.geometry.dispose();
  (dome.material as THREE.Material).dispose();
  const sun = new THREE.DirectionalLight(0xfff1dc, 2.6);
  sun.position.set(-6, 9, 8);
  if (shadows) {
    sun.castShadow = true;
    sun.shadow.mapSize.set(2048, 2048);
    sun.shadow.normalBias = 0.05;
  }
  scene.add(sun, sun.target);
  return { scene, sun };
}

/** Mitte und Umkreis dessen, was über dem Boden steht: Sockel reichen 9 m tief. */
export function frameOf(group: THREE.Object3D, ground = true): { center: THREE.Vector3; radius: number } {
  group.updateMatrixWorld(true);
  const box = new THREE.Box3();
  for (const child of group.children) {
    if (!(child instanceof THREE.InstancedMesh)) continue;
    child.computeBoundingBox();
    box.union(child.boundingBox!.clone().applyMatrix4(child.matrixWorld));
  }
  if (box.isEmpty()) return { center: new THREE.Vector3(), radius: 1 };
  if (ground && box.max.y > 0) box.min.y = Math.max(box.min.y, 0);
  const sphere = box.getBoundingSphere(new THREE.Sphere());
  return { center: sphere.center, radius: Math.max(sphere.radius, 0.3) };
}
