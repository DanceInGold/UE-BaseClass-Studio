/**
 * Kaimauer aus Modulen. Wie bei allen Bausätzen: vorn ist +X (das Wasser), Y läuft an der Mauer entlang, Z = 0 ist die Oberkante.
 * Breite und Höhe über dem Wasser stehen auch in BuiltInQuay (QuayLayout.h).
 */
import { KIND, Mesh } from './mesh.mjs';

export const QUAY_WIDTH = 800;
export const QUAY_HEIGHT = 320;
const HALF = QUAY_WIDTH / 2;
/** Bis unter das tiefste Hafenbecken. */
const FOOT = -3000;

/** Backstein bis unter das Wasser, darüber ein Balken aus Granit, der etwas vorsteht. */
function wall() {
  const m = new Mesh();
  m.box([-60, -HALF, FOOT], [0, HALF, -480], { kind: KIND.concrete, skip: '-x-y+y-z+z' });
  m.box([-60, -HALF, -480], [4, HALF, -50], { kind: KIND.brick, skip: '-x-y+y-z+z' });
  m.box([-70, -HALF, -50], [14, HALF, 0], { kind: KIND.stone, skip: '-x-y+y' });
  m.box([-70, -HALF, 0], [-30, HALF, 14], { kind: KIND.stone, skip: '-y+y-z' });
  for (const y of [-HALF + 100, HALF - 100]) m.box([4, y - 16, -620], [34, y + 16, -58], { kind: KIND.beam, skip: '-x' });
  return m;
}

function ladder() {
  const m = wall();
  for (const y of [-24, 24]) m.tube([[26, y, -600], [26, y, 6], [-30, y, 60]], [3, 3, 3], { sides: 6, kind: KIND.metal });
  for (let z = -580; z < -10; z += 30) m.tube([[26, -24, z], [26, 24, z]], [2, 2], { sides: 5, kind: KIND.metal });
  // Fender aus Holz links und rechts der Leiter
  for (const z of [-140, -330]) m.box([34, -HALF + 80, z - 14], [54, -60, z + 14], { kind: KIND.beam, skip: '-x' });
  for (const z of [-140, -330]) m.box([34, 60, z - 14], [54, HALF - 80, z + 14], { kind: KIND.beam, skip: '-x' });
  return m;
}

function corner() {
  const m = new Mesh();
  m.tube([[-14, 0, FOOT], [-14, 0, -52]], [52, 52], { sides: 14, kind: KIND.stone });
  m.tube([[-14, 0, -52], [-14, 0, 18]], [60, 60], { sides: 14, kind: KIND.stone, cap: true });
  return m;
}

/** Pflaster, mit einer Kante nach hinten und zu den Seiten, damit nirgends ein Spalt zum Gelände bleibt. */
function deck() {
  const m = new Mesh();
  m.box([-QUAY_WIDTH, -HALF, -120], [0, HALF, 0], { kind: KIND.concrete, topKind: KIND.stone, skip: '-z+x' });
  return m;
}

function bollard() {
  const m = new Mesh();
  m.box([-150, -26, 0], [-98, 26, 6], { kind: KIND.metal, skip: '-z' });
  m.revolve([[15, 6], [13, 34], [24, 42], [23, 52], [0, 57]], { sides: 14, kind: KIND.beam, center: [-124, 0, 0] });
  return m;
}

/** Teile mit dem Namen ihres Platzes. */
export const quayParts = () => [['QuayWall', wall()], ['QuayWallB', ladder()], ['QuayCorner', corner()], ['QuayDeck', deck()], ['QuayTop', bollard()]];

export const quays = () => quayParts().map(([slot, mesh]) => ({ name: `SM_LW_Quay_${slot}`, mesh, material: 'Building' }));
