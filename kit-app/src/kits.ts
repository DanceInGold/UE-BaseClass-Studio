/** Geladene Bausätze und ihre kleinen Bilder, einmal je Stand. */
import * as THREE from 'three';
import { backend, type Entry } from './backend.js';
import { parseKit, parseModules, type KitText, type OwnHouseText } from './kitFile.js';
import { isAbove, buildHouse, depths, hash01, pickKit, RowSteps, sizeHouse, type House, type Part } from './layout.js';
import { buildStructures, EXTRA } from './structure.js';
import { slotOf } from './rules.js';
import { materialStage, onPainted, paintedFor, wornBy } from './painted.js';
import { buildQuay, sampleShore } from './quay.js';
import { buildGroup, disposeGroup, frameOf, loadKit, makeStage, type Loaded, type PlacedPart } from './scene.js';

const loaded = new Map<string, { stamp: string; kit: Promise<Loaded> }>();
const redraw = new Set<(id: string | null) => void>();

/** Meldet, wenn eine Textur dieses Eintrags nachgeladen ist oder ein eigenes Material anders aussieht. */
export function onTextures(id: string, listener: () => void): () => void {
  const hear = (changed: string | null) => { if (changed === null || changed === id) listener(); };
  redraw.add(hear);
  return () => redraw.delete(hear);
}
onPainted(() => redraw.forEach((tell) => tell(null)));

/** Module und Materialien. Ein neuer Stand aus Blender hat einen neuen `stamp` und lädt neu. */
export function loadEntry(project: string, entry: Entry): Promise<Loaded> {
  const key = `${project}|${entry.id}`;
  const known = loaded.get(key);
  if (known?.stamp === entry.stamp) return known.kit;
  const text = entry.kind === 'material' ? null : (JSON.parse(entry.text) as KitText);
  const kit = !text ? Promise.resolve(materialStage(entry)) : backend.modules(project, entry.id).then((data) => loadKit(parseModules(data), text.materials ?? [], (name) => backend.texture(project, entry.id, name), () => redraw.forEach((tell) => tell(entry.id)), wornBy(entry), paintedFor(entry)));
  loaded.set(key, { stamp: entry.stamp, kit });
  // Beim nächsten Mal noch einmal versuchen, zum Beispiel mitten in einer Übergabe
  kit.catch(() => loaded.get(key)?.kit === kit && loaded.delete(key));
  // Alte Module erst wegwerfen, wenn sie niemand mehr zeigt
  if (known) setTimeout(() => void known.kit.then((old) => old.dispose()).catch(() => undefined), 5000);
  return kit;
}

const shades = (seed: number) => hash01(seed, 5, 77);
export const place = (parts: Part[], house: number): PlacedPart[] => parts.map((part) => ({ ...part, house }));

/** Was der Bausatz ungefähr in der Mitte seiner Grenzen baut: das Gesicht in der Übersicht. */
export function sampleHouse(kit: KitText): House {
  if (kit.type === 'structure') return { width: kit.width, height: kit.height, flat: false, wide: Math.min(20, 2 + 4 * (1 + kit.modules.filter((module) => slotOf(module) === EXTRA).length)), deep: 1, floors: 8, shop: false, seed: 1 };
  const middle = ([low, high]: [number, number]) => Math.round((low + Math.max(low, Math.min(high, low + 6))) / 2);
  const known = depths(kit);
  const hall = kit.kinds.length > 0 && kit.kinds.every((kind) => kind === 'Hall');
  return { width: kit.width, height: kit.height, flat: kit.flat, wide: kit.type === 'quay' ? 6 : middle(kit.wide), deep: known[known.length >> 1] ?? 0, floors: hall ? kit.floors[0] : middle(kit.floors), shop: kit.kinds.length === 1 && kit.kinds[0] === 'Shop', seed: 1 };
}

/** Ein Haus, ein Stück Kaimauer mit `wide` Modulen Länge oder alle Bauwerke des Bausatzes. */
export const houseParts = (kit: KitText, house: House): PlacedPart[] =>
  kit.type === 'structure' ? place(buildStructures(kit, house.wide, house.floors, house.seed), 0.35) : kit.type === 'quay' ? place(buildQuay(kit, sampleShore(kit.width, house.wide), house.seed), 0.35) : house.deep ? place(buildHouse(kit, house), shades(house.seed)) : [];

/** Eine Straße mit diesem Bausatz, wie in Blender. Lücken sind Plätze, an denen das Spiel andere Häuser baut. */
export function streetParts(kit: KitText, region: string, kind: string, count: number, seed: number): { parts: PlacedPart[]; houses: number } {
  const row: { house: House; x: number; y: number }[] = [];
  const steps = new RowSteps();
  let [along, joined] = [0, false];
  for (let index = 0; index < count; index++) {
    const random = Array.from({ length: 6 }, (_, number) => hash01(index, number, seed + 77));
    if (pickKit([kit], region, kind, random[0]!) < 0) {
      along += 1000;
      joined = false;
      continue;
    }
    const house = sizeHouse(kit, random[1]!, random[2]!, 1 + Math.trunc(random[3]! * 4), kind === 'Shop', Math.trunc(random[4]! * 1000));
    const half = house.wide * house.width * 0.5;
    // Wand an Wand mit dem Haus davor: Nur das höhere Dach ragt dort über die Wand
    house.freeLeft = !joined;
    const x = 1200 - house.deep * house.width * 0.5 + steps.next(kit.step, kit.step_houses, joined);
    if (joined) {
      const last = row.at(-1)!;
      last.house.freeRight = false;
      last.house.lowRight = isAbove(last.house, house, x - last.x);
      house.lowLeft = isAbove(house, last.house, last.x - x);
    }
    row.push({ house, x, y: along + half });
    joined = random[5]! <= 0.6;
    along += half * 2 + 30 + (joined ? 0 : random[5]! * 600);
  }
  const parts = row.flatMap(({ house, x, y }) => houseParts(kit, house).map((part) => ({ ...part, x: part.x + x, y: part.y + y })));
  return { parts: parts.map((part) => ({ ...part, y: part.y - along / 2 })), houses: row.length };
}

export const singlePart = (module: string): PlacedPart[] => [{ module, x: 0, y: 0, z: 0, yaw: 0, house: 0.1 }];

/** Was eine Kachel zeigt: ein Haus, ein einzelnes Modul oder ein ganzes Modell. */
export function entryParts(entry: Entry): PlacedPart[] {
  if (entry.kind === 'material') return singlePart('Ball');
  if (entry.kind === 'house' || entry.kind === 'known') return (JSON.parse(entry.text) as OwnHouseText).modules.flatMap(singlePart);
  const kit = parseKit(entry.text);
  const parts = houseParts(kit, sampleHouse(kit));
  return parts.length ? parts : kit.modules.slice(0, 1).flatMap(singlePart);
}

// Kleine Bilder: eine Grafikkarte für alle Kacheln

let painter: { renderer: THREE.WebGLRenderer; scene: THREE.Scene; camera: THREE.PerspectiveCamera } | null = null;
function getPainter() {
  if (!painter) {
    const renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true, preserveDrawingBuffer: true });
    renderer.toneMapping = THREE.NeutralToneMapping;
    renderer.setClearColor(0, 0);
    painter = { renderer, scene: makeStage(renderer, false).scene, camera: new THREE.PerspectiveCamera(28, 1, 0.05, 2000) };
  }
  return painter;
}

export interface Portrait {
  draw(target: HTMLCanvasElement, angle: number): void;
  dispose(): void;
}
export const REST_ANGLE = -0.62;

export function makePortrait(kit: Loaded, parts: PlacedPart[]): Portrait {
  const group = buildGroup(kit, parts);
  const { center, radius } = frameOf(group);
  // Sockel reichen 9 m in den Boden. Zu sehen ist nur, was darüber steht, außer es ist der Sockel allein
  const ground = parts.length > 1 ? [new THREE.Plane(new THREE.Vector3(0, 1, 0), 0.05)] : [];
  return {
    draw(target, angle) {
      const { renderer, scene, camera } = getPainter();
      const [width, height] = [target.width, target.height];
      if (!width || !height) return;
      const size = renderer.getSize(new THREE.Vector2());
      if (size.x !== width || size.y !== height) renderer.setSize(width, height, false);
      camera.aspect = width / height;
      const far = (radius * 1.04) / Math.sin((camera.fov * Math.PI) / 360) / Math.min(1, camera.aspect);
      camera.position.set(center.x + Math.sin(angle) * far * 0.93, center.y + far * 0.36, center.z + Math.cos(angle) * far * 0.93);
      camera.near = far / 50;
      camera.far = far * 3;
      camera.lookAt(center);
      camera.updateProjectionMatrix();
      renderer.clippingPlanes = ground;
      scene.add(group);
      renderer.render(scene, camera);
      scene.remove(group);
      const context = target.getContext('2d')!;
      context.clearRect(0, 0, width, height);
      context.drawImage(renderer.domElement, 0, 0);
    },
    dispose: () => disposeGroup(group),
  };
}
