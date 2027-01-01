/**
 * Baukasten für Häuser je Region. Ein Haus entsteht im Spiel aus diesen Teilen:
 *
 *   Fassade  300 cm breit, Mitte bei Y = 0, unten Z = 0, die Wand liegt bei X = 0 und schaut nach +X
 *   Corner   Eckstück auf der Hausecke
 *   Roof2/3/4      300 cm Dach entlang Y für Häuser mit 2, 3 oder 4 Modulen Tiefe, Mitte bei X = 0, unten Z = 0
 *   RoofEnd2/3/4   Abschluss an der Seite +Y, für die andere Seite um 180 Grad gedreht
 *   Flat, Edge     Flachdach 300 × 300 und Rand entlang +X
 *   Top            Aufbau: Schornstein, Gaube, Wassertank …
 */
import { KIND, Mesh, random, add, sub, mul, norm, cross, lerp, clamp, rotZ } from './mesh.mjs';

const W = 300;
const HALF = W / 2;

/** Wand mit rechteckiger oder oben runder Öffnung. */
function wall(mesh, h, kind, hole, { base = 0, baseKind = KIND.base, recess = 18, frameKind = KIND.trim } = {}) {
  const uvAt = (y, z) => [(y + HALF) / 100, z / 100];
  const face = (y0, y1, z0, z1, k = kind, x = 0) => {
    if (y1 - y0 < 0.5 || z1 - z0 < 0.5) return;
    mesh.quad([[x, y0, z0], [x, y1, z0], [x, y1, z1], [x, y0, z1]], { kind: k, normal: [1, 0, 0], uv: [uvAt(y0, z0), uvAt(y1, z0), uvAt(y1, z1), uvAt(y0, z1)] });
  };
  if (!hole) {
    face(-HALF, HALF, 0, h);
  } else {
    const [y0, y1, z0, z1] = hole.at;
    face(-HALF, y0, 0, h);
    face(y1, HALF, 0, h);
    face(y0, y1, 0, z0);
    if (!hole.arch) face(y0, y1, z1, h);
    else {
      // Rundbogen: Streifen über der Öffnung
      const mid = (y0 + y1) / 2, q = (y1 - y0) / 2, n = 10;
      for (let i = 0; i < n; i++) {
        const a = y0 + ((y1 - y0) * i) / n, b = y0 + ((y1 - y0) * (i + 1)) / n;
        const za = z1 - q + Math.sqrt(Math.max(0, q * q - (a - mid) ** 2)), zb = z1 - q + Math.sqrt(Math.max(0, q * q - (b - mid) ** 2));
        mesh.quad([[0, a, za], [0, b, zb], [0, b, h], [0, a, h]], { kind, normal: [1, 0, 0], uv: [uvAt(a, za), uvAt(b, zb), uvAt(b, h), uvAt(a, h)] });
        mesh.as('Laibung', () => mesh.quad([[0, a, za], [0, b, zb], [-recess, b, zb], [-recess, a, za]], { kind: frameKind, normal: norm([0, (mid - (a + b) / 2) / q, -1]), shade: 0.7 }));
      }
    }
    // Laibung
    const side = (p, n) => mesh.as('Laibung', () => mesh.quad(p, { kind, normal: n, shade: 0.7 }));
    const zt = hole.arch ? z1 - (y1 - y0) / 2 : z1;
    side([[0, y0, z0], [-recess, y0, z0], [-recess, y0, zt], [0, y0, zt]], [0, 1, 0]);
    side([[0, y1, z0], [-recess, y1, z0], [-recess, y1, zt], [0, y1, zt]], [0, -1, 0]);
    side([[0, y0, z0], [0, y1, z0], [-recess, y1, z0], [-recess, y0, z0]], [0, 0, 1]);
    if (!hole.arch) side([[0, y0, z1], [0, y1, z1], [-recess, y1, z1], [-recess, y0, z1]], [0, 0, -1]);
  }
  if (base) mesh.box([0, -HALF, 0], [5, HALF, base], { kind: baseKind, skip: '-x-y+y-z' });
}

function glazing(mesh, [y0, y1, z0, z1], { x = -14, bars = [1, 1], frame = 6, kind = KIND.glass, frameKind = KIND.trim, bar = 3 } = {}) {
  mesh.quad([[x, y0, z0], [x, y1, z0], [x, y1, z1], [x, y0, z1]], { kind, normal: [1, 0, 0], uv: [[0, 0], [1, 0], [1, 1], [0, 1]] });
  const f = (a, b, c, d, deep = 5) => mesh.as('Fensterrahmen', () => mesh.box([x, a, c], [x + deep, b, d], { kind: frameKind, skip: '-x' }));
  f(y0, y0 + frame, z0, z1); f(y1 - frame, y1, z0, z1); f(y0, y1, z0, z0 + frame); f(y0, y1, z1 - frame, z1);
  for (let i = 1; i <= bars[0]; i++) { const y = lerp(y0, y1, i / (bars[0] + 1)); f(y - bar / 2, y + bar / 2, z0, z1, 4); }
  for (let i = 1; i <= bars[1]; i++) { const z = lerp(z0, z1, i / (bars[1] + 1)); f(y0, y1, z - bar / 2, z + bar / 2, 4); }
}

const surround = (mesh, [y0, y1, z0, z1], wide, deep, kind, { sill = true, head = true, sides = true, part = 'Fensterbank und Einfassung' } = {}) => mesh.as(part, () => {
  if (sides) { mesh.box([0, y0 - wide, z0], [deep, y0, z1], { kind, skip: '-x' }); mesh.box([0, y1, z0], [deep, y1 + wide, z1], { kind, skip: '-x' }); }
  if (head) mesh.box([0, y0 - wide, z1], [deep + 2, y1 + wide, z1 + wide * 1.4], { kind, skip: '-x' });
  if (sill) mesh.box([0, y0 - wide, z0 - 8], [deep + 8, y1 + wide, z0], { kind, skip: '-x' });
});

const balcony = (mesh, wide, z, { deep = 95, kind = KIND.concrete, rail = KIND.metal, solid = false } = {}) => mesh.as('Balkon', () => {
  mesh.box([0, -wide / 2, z - 14], [deep, wide / 2, z], { kind, skip: '-x' });
  const post = (x, y) => mesh.box([x - 2, y - 2, z], [x + 2, y + 2, z + 98], { kind: rail });
  if (solid) {
    mesh.box([deep - 8, -wide / 2, z], [deep, wide / 2, z + 95], { kind });
    mesh.box([0, -wide / 2, z], [deep, -wide / 2 + 8, z + 95], { kind }); mesh.box([0, wide / 2 - 8, z], [deep, wide / 2, z + 95], { kind });
    return;
  }
  mesh.part = 'Balkongeländer';
  for (let y = -wide / 2 + 3; y <= wide / 2 - 2; y += 18) post(deep - 4, y);
  for (const y of [-wide / 2 + 3, wide / 2 - 3]) for (let x = 20; x < deep - 6; x += 20) post(x, y);
  mesh.box([deep - 8, -wide / 2, z + 98], [deep, wide / 2, z + 103], { kind: rail });
  mesh.box([0, -wide / 2, z + 98], [deep, -wide / 2 + 6, z + 103], { kind: rail }); mesh.box([0, wide / 2 - 6, z + 98], [deep, wide / 2, z + 103], { kind: rail });
});

const shutters = (mesh, [y0, y1, z0, z1]) => mesh.as('Fensterläden', () => {
  const w = (y1 - y0) * 0.5;
  mesh.box([1, y0 - w - 3, z0], [6, y0 - 3, z1], { kind: KIND.shutter, skip: '-x' });
  mesh.box([1, y1 + 3, z0], [6, y1 + w + 3, z1], { kind: KIND.shutter, skip: '-x' });
});

function door(mesh, h, s) {
  const hole = [-58, 58, 6, s.doorHeight ?? 232];
  wall(mesh, h, s.groundWall ?? s.wall, { at: hole, arch: s.arch }, { base: s.base ?? 0 });
  const [y0, y1, z0, z1] = hole;
  const top = s.arch ? z1 - (y1 - y0) / 2 : z1 - 38;
  mesh.quad([[-16, y0, z0], [-16, y1, z0], [-16, y1, top], [-16, y0, top]], { kind: KIND.door, normal: [1, 0, 0], uv: [[0, 0], [1, 0], [1, 1], [0, 1]] });
  mesh.quad([[-16, y0, top], [-16, y1, top], [-16, y1, z1], [-16, y0, z1]], { kind: KIND.glass, normal: [1, 0, 0], uv: [[0, 0], [1, 0], [1, 0.4], [0, 0.4]] });
  mesh.as('Türrahmen', () => mesh.box([-16, y0, top - 4], [-8, y1, top + 4], { kind: s.trim }));
  if (!s.arch) surround(mesh, hole, 12, 5, s.trim, { sill: false, part: 'Türrahmen' });
  mesh.as('Türstufe', () => mesh.box([0, y0 - 25, -40], [62, y1 + 25, 6], { kind: KIND.stone, skip: '-x-z' }));
  if (s.porch) mesh.as('Vordach', () => {
    mesh.box([0, y0 - 40, z1 + 14], [110, y1 + 40, z1 + 24], { kind: s.trim, topKind: s.roofKind });
    for (const y of [y0 - 34, y1 + 26]) mesh.box([98, y, 6], [106, y + 8, z1 + 14], { kind: s.trim });
  });
}

/** Querschnitt des Dachs: Höhe über der Traufe für t von 0 (First) bis 1 (Außenkante der Wand), darüber hinaus Überstand. */
const section = (s, deep) => {
  const half = deep / 2;
  const rise = half * s.pitch;
  const over = s.overhang ?? 40;
  if (s.curved) {
    // Geschwungenes Dach: oben steil, an der Traufe flach und leicht hoch
    const line = [];
    for (let i = 0; i <= 9; i++) {
      const t = i / 9;
      const x = t * (half + over);
      line.push([x, rise * (Math.pow(1 - t, 1.55) * 1.12 - 0.12) + (t > 0.8 ? (t - 0.8) * 60 : 0) + 6]);
    }
    return { line, half, rise: rise + 6, over };
  }
  return { line: [[0, rise], [half + over, -over * s.pitch]], half, rise, over };
};

function roof(s, modules) {
  const mesh = new Mesh();
  const { line, half, rise } = section(s, modules * W);
  const thick = s.roofThick ?? 14;
  for (const side of [1, -1]) {
    let along = 0;
    for (let i = 0; i + 1 < line.length; i++) {
      const [x0, z0] = line[i], [x1, z1] = line[i + 1];
      const l = Math.hypot(x1 - x0, z1 - z0);
      const n = norm([(z0 - z1) * side, 0, x1 - x0]);
      mesh.quad([[x0 * side, -HALF, z0 + thick], [x0 * side, HALF, z0 + thick], [x1 * side, HALF, z1 + thick], [x1 * side, -HALF, z1 + thick]], { kind: s.roofKind, normal: n, uv: [[0, along / 100], [3, along / 100], [3, (along + l) / 100], [0, (along + l) / 100]] });
      mesh.quad([[x0 * side, -HALF, z0], [x0 * side, HALF, z0], [x1 * side, HALF, z1], [x1 * side, -HALF, z1]], { kind: s.soffit ?? KIND.beam, normal: mul(n, -1), shade: 0.6 });
      along += l;
    }
    const [xe, ze] = line[line.length - 1];
    mesh.box([Math.min(xe * side, xe * side - side * 3), -HALF, ze - 4], [Math.max(xe * side, xe * side - side * 3), HALF, ze + thick], { kind: s.trim, skip: '-y+y' });
    if (s.gutter !== false && !s.curved) mesh.box([Math.min(xe * side, xe * side + side * 9), -HALF, ze + 1], [Math.max(xe * side, xe * side + side * 9), HALF, ze + 9], { kind: KIND.metal, skip: '-y+y' });
    if (s.rafters) for (let y = -HALF + 25; y < HALF; y += 50) mesh.box([Math.min((half - 5) * side, (xe - 6) * side), y - 4, ze - 12], [Math.max((half - 5) * side, (xe - 6) * side), y + 4, ze + 1], { kind: KIND.beam });
  }
  // First
  const ridge = s.curved ? 26 : 9;
  mesh.box([-ridge * 0.45, -HALF, rise + thick - 2], [ridge * 0.45, HALF, rise + thick + ridge], { kind: s.curved ? s.roofKind : s.ridgeKind ?? s.roofKind, skip: '-y+y-z' });
  return mesh;
}

/** `open`: für ein Haus mit mindestens einer freien Seite. Dann ragt das Dach weit über die Wand, mit Pfetten darunter und ohne Treppengiebel. */
function roofEnd(s, modules, open = false) {
  const mesh = new Mesh();
  const { line, half, rise, over } = section(s, modules * W);
  const thick = s.roofThick ?? 14;
  const sideOver = open ? s.openOver : s.sideOver ?? Math.min(over, 35);
  // Giebel
  const steps = 8;
  const zAt = (x) => { const a = Math.abs(x); for (let i = 0; i + 1 < line.length; i++) if (a <= line[i + 1][0]) return lerp(line[i][1], line[i + 1][1], (a - line[i][0]) / (line[i + 1][0] - line[i][0])); return 0; };
  for (let i = -steps; i < steps; i++) {
    const x0 = (half * i) / steps, x1 = (half * (i + 1)) / steps;
    mesh.quad([[x0, 0, -2], [x1, 0, -2], [x1, 0, Math.max(zAt(x1), -1)], [x0, 0, Math.max(zAt(x0), -1)]], { kind: s.gableWall ?? s.wall, normal: [0, 1, 0], uv: [[x0 / 100, 0], [x1 / 100, 0], [x1 / 100, zAt(x1) / 100], [x0 / 100, zAt(x0) / 100]] });
  }
  if (rise > 170) {
    const w = 42, h = Math.min(120, rise * 0.4), z = rise * 0.22;
    mesh.box([-w - 7, 0, z - 7], [w + 7, 6, z + h + 7], { kind: s.trim, skip: '-y' });
    mesh.quad([[-w, 6.5, z], [w, 6.5, z], [w, 6.5, z + h], [-w, 6.5, z + h]], { kind: KIND.glass, normal: [0, 1, 0], uv: [[0, 0], [1, 0], [1, 1], [0, 1]] });
    mesh.box([-2, 6.5, z], [2, 9, z + h], { kind: s.trim });
  }
  if (s.stepped && !open) {
    // Treppengiebel
    const count = 5;
    for (let i = 0; i < count; i++) {
      const x1 = half * (1 - i / count) + 12, z1 = rise * ((i + 1) / count) + 55;
      for (const side of [1, -1]) mesh.box([Math.min(side * x1, side * (x1 - half / count - 6)), -26, 0], [Math.max(side * x1, side * (x1 - half / count - 6)), 6, z1], { kind: s.gableWall ?? s.wall, topKind: KIND.trim });
    }
    mesh.box([-half / count, -26, 0], [half / count, 6, rise + 85], { kind: s.gableWall ?? s.wall, topKind: KIND.trim });
    return mesh;
  }
  // Dach steht über den Giebel
  for (const side of [1, -1]) {
    let along = 0;
    for (let i = 0; i + 1 < line.length; i++) {
      const [x0, z0] = line[i], [x1, z1] = line[i + 1];
      const l = Math.hypot(x1 - x0, z1 - z0);
      const n = norm([(z0 - z1) * side, 0, x1 - x0]);
      const lift = (x) => (s.curved ? Math.pow(x / (half + over), 3) * 26 : 0);
      const a = lift(x0), b = lift(x1);
      mesh.quad([[x0 * side, 0, z0 + thick], [x0 * side, sideOver, z0 + thick + a], [x1 * side, sideOver, z1 + thick + b], [x1 * side, 0, z1 + thick]], { kind: s.roofKind, normal: n, uv: [[0, along / 100], [sideOver / 100, along / 100], [sideOver / 100, (along + l) / 100], [0, (along + l) / 100]] });
      mesh.quad([[x0 * side, 0, z0], [x0 * side, sideOver, z0 + a], [x1 * side, sideOver, z1 + b], [x1 * side, 0, z1]], { kind: s.soffit ?? KIND.beam, normal: mul(n, -1), shade: 0.6 });
      mesh.quad([[x0 * side, sideOver, z0 - 8 + a], [x1 * side, sideOver, z1 - 8 + b], [x1 * side, sideOver, z1 + thick + 3 + b], [x0 * side, sideOver, z0 + thick + 3 + a]], { kind: s.trim, normal: [0, 1, 0] });
      along += l;
    }
  }
  if (open) {
    // Pfetten tragen den Überstand: am First, in der Mitte und über der Wand
    mesh.as('Dachbalken', () => {
      for (const x of [0, half * 0.52, -half * 0.52, half * 0.97, -half * 0.97]) {
        const z = zAt(x) - (x ? 0 : 6);
        mesh.box([x - 7, 0, z - 20], [x + 7, sideOver - 6, z + 2], { kind: KIND.beam, skip: '-y' });
      }
    });
  }
  const ridge = s.curved ? 26 : 9;
  mesh.box([-ridge * 0.45, 0, rise + thick - 2], [ridge * 0.45, sideOver, rise + thick + ridge], { kind: s.roofKind, skip: '-y' });
  if (s.curved) mesh.box([-10, sideOver - 8, rise + thick], [10, sideOver + 12, rise + thick + 62], { kind: s.roofKind });
  return mesh;
}

function flat(s) {
  const mesh = new Mesh();
  mesh.box([-HALF, -HALF, -10], [HALF, HALF, 12], { kind: KIND.flat, skip: '-x+x-y+y' });
  return mesh;
}

function edge(s) {
  const mesh = new Mesh();
  const h = s.parapet ?? 70;
  mesh.box([-22, -HALF, -2], [s.cornice ?? 4, HALF, h], { kind: s.wall, topKind: s.trim, skip: '-y+y' });
  mesh.box([-26, -HALF, h], [(s.cornice ?? 4) + 6, HALF, h + 9], { kind: s.trim });
  if (s.crenel) for (const y of [-100, 0, 100]) mesh.box([-22, y - 26, h + 9], [4, y + 26, h + 52], { kind: s.wall });
  return mesh;
}

const STYLES = {
  North: {
    h: 310, wall: KIND.mixed, trim: KIND.white, roofKind: KIND.tile, pitch: 1.12, overhang: 26, sideOver: 10, openOver: 55, base: 45, corner: 'none', stepped: true,
    window: { at: [-62, 62, 82, 246], bars: [1, 1], surround: 0 }, windowB: { at: [-98, 98, 70, 252], bars: [3, 1] }, shop: true,
  },
  British: {
    h: 300, wall: KIND.mixed, trim: KIND.white, roofKind: KIND.slate, pitch: 0.78, overhang: 22, sideOver: 6, openOver: 45, base: 30, corner: 'none',
    window: { at: [-52, 52, 78, 240], bars: [1, 3], surround: 9 }, windowB: { bay: true }, shop: true, top: 'chimneys',
  },
  Med: {
    h: 320, wall: KIND.plaster, trim: KIND.stone, roofKind: KIND.tile, pitch: 0.34, overhang: 52, openOver: 55, base: 60, rafters: true, arch: true, corner: 'none', doorHeight: 255,
    window: { at: [-46, 46, 82, 242], bars: [1, 2], shutters: true, surround: 7 }, windowB: { at: [-50, 50, 8, 240], bars: [1, 2], shutters: true, balcony: true, surround: 7 }, shop: true, top: 'chimney',
  },
  Nordic: {
    h: 290, wall: KIND.planks, trim: KIND.white, roofKind: KIND.tile, pitch: 0.88, overhang: 38, openOver: 65, base: 40, corner: 'boards',
    window: { at: [-55, 55, 82, 226], bars: [1, 2], surround: 12 }, windowB: { at: [-90, 90, 82, 226], bars: [2, 2], surround: 12 }, top: 'chimney', porch: true,
  },
  Asia: {
    h: 300, wall: KIND.plaster, trim: KIND.beam, roofKind: KIND.glazed, pitch: 0.72, overhang: 95, sideOver: 72, openOver: 115, base: 0, curved: true, rafters: true, corner: 'beam', timber: true,
    window: { at: [-92, 92, 86, 224], bars: [5, 3], paper: true }, windowB: { at: [-118, 118, 34, 232], bars: [7, 4], paper: true }, shop: 'lattice',
  },
  Orient: {
    h: 330, wall: KIND.plaster, trim: KIND.stone, flat: true, base: 50, arch: true, parapet: 95, cornice: 4, crenel: true, corner: 'none', doorHeight: 262,
    window: { at: [-36, 36, 112, 254], bars: [1, 2], arch: true }, windowB: { box: true }, shop: true, top: 'windtower',
  },
  Tropic: {
    h: 290, wall: KIND.planks, trim: KIND.white, roofKind: KIND.metal, pitch: 0.56, overhang: 88, sideOver: 50, openOver: 95, base: 0, corner: 'boards', rafters: true,
    window: { at: [-50, 50, 80, 232], bars: [1, 3], shutters: true }, windowB: { at: [-56, 56, 8, 236], bars: [1, 3], shutters: true, balcony: true }, porch: true,
  },
  America: {
    h: 300, wall: KIND.planks, trim: KIND.white, roofKind: KIND.slate, pitch: 0.7, overhang: 42, openOver: 60, base: 35, corner: 'boards',
    window: { at: [-50, 50, 78, 238], bars: [1, 1], shutters: true, surround: 9 }, windowB: { at: [-96, 96, 74, 238], bars: [2, 1], surround: 9 }, porch: true, shop: true, top: 'chimney',
  },
  Modern: {
    h: 320, wall: KIND.concrete, trim: KIND.metal, flat: true, base: 0, parapet: 60, corner: 'none',
    window: { at: [-118, 118, 74, 262], bars: [1, 0] }, windowB: { at: [-126, 126, 8, 262], bars: [2, 0], balcony: 'solid' }, shop: true, top: 'plant',
  },
};

/** Teile für Bauten, die in jeder Region gleich aussehen: EPartSet in RealHouses.h. */
const SETS = {
  Works: {
    h: 500, wall: KIND.brick, trim: KIND.stone, flat: true, base: 70, parapet: 85, cornice: 12, corner: 'none', doorHeight: 262, piers: true,
    window: { at: [-108, 108, 112, 424], bars: [5, 6], steel: true }, windowB: { at: [-92, 92, 112, 440], bars: [3, 6], arch: true, steel: true }, shop: 'gate', top: 'plant',
  },
  Hall: {
    h: 450, wall: KIND.metal, trim: KIND.metal, flat: true, base: 60, baseKind: KIND.concrete, parapet: 40, corner: 'none', doorHeight: 225,
    window: { at: [-140, 140, 300, 398], bars: [3, 0] }, windowB: { at: [-140, 140, 96, 398], bars: [3, 2] }, shop: 'roller', top: 'vents',
  },
  Flats: {
    h: 290, wall: KIND.plaster, trim: KIND.white, flat: true, base: 40, baseKind: KIND.concrete, parapet: 45, corner: 'none', doorHeight: 226,
    window: { at: [-88, 88, 82, 232], bars: [1, 0] }, windowB: { at: [-104, 104, 8, 236], bars: [2, 0], balcony: 'solid' }, top: 'vents',
  },
};

/** Tor einer Werkstatt aus Holz oder Rolltor einer Halle. */
function gatePanel(s) {
  const mesh = new Mesh();
  const roller = s.shop === 'roller';
  const hole = roller ? [-128, 128, 0, 392] : [-118, 118, 0, 360];
  wall(mesh, s.h, s.wall, { at: hole }, { recess: 24 });
  const [y0, y1, z0, z1] = hole;
  mesh.quad([[-20, y0, z0], [-20, y1, z0], [-20, y1, z1], [-20, y0, z1]], { kind: roller ? KIND.shutter : KIND.planks, normal: [1, 0, 0], uv: [[0, 0], [(y1 - y0) / 100, 0], [(y1 - y0) / 100, (z1 - z0) / 100], [0, (z1 - z0) / 100]] });
  surround(mesh, hole, 12, 6, roller ? KIND.metal : s.trim, { sill: false, part: 'Torrahmen' });
  if (roller) for (const y of [y0 - 14, y1 + 2]) mesh.box([6, y, 0], [22, y + 12, 95], { kind: KIND.redwhite });
  else for (const y of [-3, -112, 106]) mesh.box([-20, y, z0], [-15, y + 6, z1], { kind: KIND.beam, skip: '-x' });
  if (s.piers) piers(mesh, s);
  return mesh;
}

/** Vorlagen und Gesims an gemauerten Fabriken. */
function piers(mesh, s) {
  for (const y of [-HALF, HALF - 17]) mesh.box([0, y, 0], [13, y + 17, s.h], { kind: s.wall, skip: '-x' });
  mesh.box([0, -HALF, s.h - 34], [9, HALF, s.h - 12], { kind: s.wall, skip: '-x' });
}

function windowPanel(s, w) {
  const mesh = new Mesh();
  if (w.bay) {
    // Britischer Erker
    wall(mesh, s.h, s.wall, null, { base: s.base });
    const d = 62, a = 74, b = 112, z0 = 74, z1 = 236;
    const side = (p0, p1) => {
      const n = norm([p1[1] - p0[1], p0[0] - p1[0], 0]);
      const at = (p, z, o = 0) => [p[0] + n[0] * o, p[1] + n[1] * o, z];
      mesh.quad([at(p0, -20), at(p1, -20), at(p1, z0), at(p0, z0)], { kind: s.wall, normal: n });
      mesh.as('Fensterrahmen', () => mesh.quad([at(p0, z0), at(p1, z0), at(p1, z1), at(p0, z1)], { kind: KIND.trim, normal: n }));
      const m = (t, z) => [lerp(p0[0], p1[0], t) + n[0], lerp(p0[1], p1[1], t) + n[1], z];
      mesh.quad([m(0.1, z0 + 8), m(0.9, z0 + 8), m(0.9, 152), m(0.1, 152)], { kind: KIND.glass, normal: n, uv: [[0, 0], [1, 0], [1, 0.5], [0, 0.5]] });
      mesh.quad([m(0.1, 158), m(0.9, 158), m(0.9, z1 - 8), m(0.1, z1 - 8)], { kind: KIND.glass, normal: n, uv: [[0, 0.5], [1, 0.5], [1, 1], [0, 1]] });
      mesh.quad([at(p0, z1), at(p1, z1), at(p1, 262), at(p0, 262)], { kind: KIND.white, normal: n });
    };
    side([d, -a], [d, a]); side([0, -b], [d, -a]); side([d, a], [0, b]);
    const top = [[0, -b - 6, 262], [d + 8, -a - 4, 262], [d + 8, a + 4, 262], [0, b + 6, 262]], up = [[0, -b, 296], [6, -a, 296], [6, a, 296], [0, b, 296]];
    for (let i = 0; i < 3; i++) mesh.quad([top[i], top[i + 1], up[i + 1], up[i]], { kind: KIND.slate, normal: norm([i === 1 ? 1 : 0.6, i - 1, 1.2]) });
    return mesh;
  }
  if (w.box) {
    // Holzerker mit Gitter
    wall(mesh, s.h, s.wall, null, { base: 0 });
    mesh.box([0, -88, 62], [72, 88, 268], { kind: KIND.beam, skip: '-x' });
    for (let y = -78; y < 80; y += 40) mesh.quad([[73, y, 128], [73, y + 34, 128], [73, y + 34, 244], [73, y, 244]], { kind: KIND.paper, normal: [1, 0, 0], uv: [[0, 0], [1, 0], [1, 1], [0, 1]] });
    mesh.box([0, -96, 268], [84, 96, 276], { kind: KIND.beam, skip: '-x' });
    for (const y of [-70, 60]) mesh.box([0, y, 30], [46, y + 10, 62], { kind: KIND.beam, skip: '-x' });
    return mesh;
  }
  wall(mesh, s.h, s.wall, { at: w.at, arch: w.arch }, { base: w.at[2] > 40 ? 0 : 0 });
  const zone = w.arch ? [w.at[0], w.at[1], w.at[2], w.at[3]] : w.at;
  glazing(mesh, zone, { bars: w.bars, kind: w.paper ? KIND.paper : KIND.glass, frameKind: w.steel ? KIND.beam : w.paper ? KIND.beam : s.trim === KIND.stone ? KIND.shutter : s.trim, frame: w.paper ? 7 : 6, bar: w.paper ? 3 : 3.5 });
  if (w.surround) surround(mesh, w.at, w.surround, 4, s.trim);
  else if (!w.arch) surround(mesh, w.at, 6, 3, s.wall === KIND.mixed ? KIND.white : s.trim, { sides: false });
  if (w.shutters) shutters(mesh, w.at);
  if (w.balcony) balcony(mesh, 236, 0, w.balcony === 'solid' ? { deep: 130, solid: true } : s.wall === KIND.planks ? { kind: KIND.beam, rail: KIND.white, deep: 120 } : {});
  if (s.timber) timber(mesh, s, w.at);
  if (s.piers) piers(mesh, s);
  return mesh;
}

/** Fachwerk und Pfosten für asiatische Häuser. */
const timber = (mesh, s) => mesh.as('Fachwerk', () => {
  for (const y of [-HALF, HALF - 9]) mesh.box([0, y, 0], [5, y + 9, s.h], { kind: KIND.beam, skip: '-x' });
  for (const z of [0, s.h - 14, 244]) mesh.box([0, -HALF, z], [6, HALF, z + 12], { kind: KIND.beam, skip: '-x' });
});

function shopPanel(s) {
  const mesh = new Mesh();
  if (s.shop === 'lattice') {
    wall(mesh, s.h, s.wall, { at: [-136, 136, 8, 236] });
    glazing(mesh, [-136, 136, 8, 236], { bars: [23, 1], kind: KIND.paper, frameKind: KIND.beam, bar: 5, frame: 10 });
    timber(mesh, s);
    // Vorhang über der Tür und Laterne
    for (let i = 0; i < 4; i++) mesh.quad([[14, -92 + i * 46, 186], [14, -50 + i * 46, 186], [12, -50 + i * 46, 234], [12, -92 + i * 46, 234]], { kind: KIND.awning, normal: [1, 0, 0], uv: [[0, 0], [1, 0], [1, 1], [0, 1]] });
    const lamp = new Mesh();
    lamp.revolve([[4, -30], [15, -18], [17, 0], [15, 18], [4, 30]], { sides: 10, kind: KIND.lamp });
    mesh.put(lamp, [44, 118, 196]);
    mesh.box([0, 116, 234], [46, 120, 238], { kind: KIND.beam });
    return mesh;
  }
  const hole = [-132, 132, 42, 236];
  wall(mesh, s.h, s.groundWall ?? s.wall, { at: hole }, { recess: 26 });
  glazing(mesh, hole, { x: -22, bars: [2, 0], frame: 8, frameKind: KIND.shutter });
  mesh.as('Ladenschild', () => mesh.box([0, -HALF + 4, 244], [10, HALF - 4, 282], { kind: KIND.shutter, skip: '-x' }));
  const slope = [[4, -138, 240], [4, 138, 240], [112, 138, 198], [112, -138, 198]];
  mesh.quad(slope, { kind: KIND.awning, normal: norm([0.36, 0, 1]), uv: [[0, 0], [2.7, 0], [2.7, 1], [0, 1]] });
  mesh.quad(slope, { kind: KIND.awning, normal: norm([-0.36, 0, -1]), uv: [[0, 0], [2.7, 0], [2.7, 1], [0, 1]], shade: 0.6 });
  mesh.quad([[112, -138, 198], [112, 138, 198], [112, 138, 182], [112, -138, 182]], { kind: KIND.awning, normal: [1, 0, 0], uv: [[0, 1], [2.7, 1], [2.7, 1.15], [0, 1.15]] });
  return mesh;
}

function corner(s) {
  const mesh = new Mesh();
  // Ecke des Hauses bei 0,0, das Haus liegt bei -X und -Y
  const kind = s.corner === 'boards' ? KIND.white : s.corner === 'beam' ? KIND.beam : s.wall === KIND.concrete ? KIND.concrete : KIND.stone;
  const w = s.corner === 'none' ? 0 : 11;
  if (s.corner === 'none') {
    if (s.wall === KIND.plaster || s.wall === KIND.mixed) for (let i = 0; i < 6; i++) { const l = i % 2 ? 30 : 48, z = (i * s.h) / 6; mesh.box([-l, -l, z + 1], [3.5, 3.5, z + s.h / 6 - 1], { kind, skip: '-x-y' }); }
    else mesh.box([-14, -14, 0], [2, 2, s.h], { kind, skip: '-z+z' });
  } else mesh.box([-w, -w, 0], [5, 5, s.h], { kind, skip: '-z+z' });
  return mesh;
}

function top(s) {
  const mesh = new Mesh();
  const pot = (x, y, z) => { const p = new Mesh(); p.revolve([[11, 0], [9, 34], [11, 36], [8, 36], [7, 20]], { sides: 8, kind: KIND.tile }); mesh.put(p, [x, y, z]); };
  if (s.top === 'chimneys') {
    mesh.box([-34, -72, -190], [34, 72, 120], { kind: KIND.brick }); mesh.box([-40, -78, 120], [40, 78, 132], { kind: KIND.concrete });
    for (const y of [-50, -17, 17, 50]) pot(0, y, 132);
  } else if (s.top === 'windtower') {
    mesh.box([-95, -95, -10], [95, 95, 330], { kind: s.wall }); mesh.box([-104, -104, 330], [104, 104, 346], { kind: KIND.stone });
    for (const [a, n] of [[0, 0], [1, 0], [2, 0], [3, 0]]) {
      const slot = new Mesh();
      for (const y of [-62, -14, 34]) slot.box([95, y, 120], [97, y + 28, 300], { kind: KIND.dark ?? KIND.beam, skip: '-x' });
      mesh.put(slot, [0, 0, 0], (a * Math.PI) / 2);
    }
  } else if (s.top === 'vents') {
    mesh.box([-110, -70, 0], [60, 70, 105], { kind: KIND.metal });
    for (const y of [-40, 40]) { const pipe = new Mesh(); pipe.revolve([[22, 0], [22, 70], [34, 74], [34, 92], [0, 104]], { sides: 10, kind: KIND.metal }); mesh.put(pipe, [120, y, 0]); }
  } else if (s.top === 'plant') {
    mesh.box([-150, -110, 0], [150, 110, 210], { kind: KIND.concrete }); mesh.box([-60, 125, 0], [40, 235, 120], { kind: KIND.metal }); mesh.box([70, 130, 0], [160, 220, 95], { kind: KIND.metal });
    mesh.tube([[100, -60, 210], [100, -60, 560]], [4, 1.5], { sides: 5, kind: KIND.redwhite });
  } else {
    mesh.box([-28, -28, -170], [28, 28, 105], { kind: s.wall === KIND.planks ? KIND.brick : s.wall }); mesh.box([-34, -34, 105], [34, 34, 116], { kind: KIND.stone }); pot(0, 0, 116);
  }
  return mesh;
}

/** Einfacher Turmbau aus Quadern mit Fensterreihen. */
function windows(mesh, x, y0, y1, z0, z1, columns, rows, kind = KIND.glass, share = 0.6) {
  for (let c = 0; c < columns; c++) for (let q = 0; q < rows; q++) {
    const w = (y1 - y0) / columns, h = (z1 - z0) / rows;
    const y = y0 + w * (c + 0.5), z = z0 + h * (q + 0.5);
    mesh.quad([[x, y - w * share / 2, z - h * share / 2], [x, y + w * share / 2, z - h * share / 2], [x, y + w * share / 2, z + h * share / 2], [x, y - w * share / 2, z + h * share / 2]], { kind, normal: [1, 0, 0], uv: [[c, q], [c + 1, q], [c + 1, q + 1], [c, q + 1]] });
  }
}
const four = (mesh, make) => { for (let i = 0; i < 4; i++) { const m = new Mesh(); make(m, i); mesh.put(m, [0, 0, 0], (i * Math.PI) / 2); } };
const spire = (mesh, half, z0, z1, kind, center = [0, 0]) => {
  const c = center;
  for (let i = 0; i < 8; i++) {
    const a = (i / 8) * Math.PI * 2 + Math.PI / 8, b = a + Math.PI / 4;
    const q = half * 1.08;
    const p0 = [c[0] + Math.cos(a) * q, c[1] + Math.sin(a) * q, z0], p1 = [c[0] + Math.cos(b) * q, c[1] + Math.sin(b) * q, z0], t = [c[0], c[1], z1];
    const n = norm([Math.cos((a + b) / 2), Math.sin((a + b) / 2), q / (z1 - z0)]);
    const A = mesh.vertex(p0, n, [0, 0], kind), B = mesh.vertex(p1, n, [q * 0.0077, 0], kind), C = mesh.vertex(t, n, [q * 0.0038, (z1 - z0) / 100], kind);
    mesh.triangle(A, B, C);
  }
};
/** Satteldach über einem Quader entlang X. */
const saddle = (mesh, x0, x1, half, z, rise, kind, wallKind) => {
  for (const side of [1, -1]) mesh.quad([[x0 - 20, 0, z + rise], [x1 + 20, 0, z + rise], [x1 + 20, side * (half + 30), z - 30 * rise / half], [x0 - 20, side * (half + 30), z - 30 * rise / half]], { kind, normal: norm([0, side * rise, half]) });
  for (const [x, n] of [[x0, -1], [x1, 1]]) {
    const A = mesh.vertex([x, -half, z], [n, 0, 0], [-half / 100, 0], wallKind), B = mesh.vertex([x, half, z], [n, 0, 0], [half / 100, 0], wallKind), C = mesh.vertex([x, 0, z + rise], [n, 0, 0], [0, rise / 100], wallKind);
    mesh.triangle(A, B, C);
  }
};
const nave = (mesh, x0, x1, half, h, rise, wallKind, roofKind, bays, arch = 0.42) => {
  mesh.box([x0, -half, -150], [x1, half, h], { kind: wallKind, skip: '+z-z' });
  saddle(mesh, x0, x1, half, h, rise, roofKind, wallKind);
  for (const side of [1, -1]) for (let i = 0; i < bays; i++) {
    const w = (x1 - x0) / bays, x = x0 + w * (i + 0.5);
    const y = side * (half + 2);
    const a = w * arch / 2;
    const pts = [[x - a, y, h * 0.22], [x + a, y, h * 0.22], [x + a, y, h * 0.66], [x, y, h * 0.84], [x - a, y, h * 0.66]];
    const v = pts.map((p) => mesh.vertex(p, [0, side, 0], [(p[0] - x + a) / (2 * a), (p[2] - h * 0.22) / (h * 0.62)], KIND.glass));
    for (let k = 1; k < 4; k++) mesh.triangle(v[0], v[k], v[k + 1]);
    mesh.box([x - w / 2 - 14, side > 0 ? half : -half - 40, -150], [x - w / 2 + 14, side > 0 ? half + 40 : -half, h * 0.8], { kind: wallKind });
  }
};

function landmarks() {
  const list = [];
  const make = (name, fn) => { const mesh = new Mesh(); fn(mesh); list.push({ name, mesh }); };
  make('SM_LW_Landmark_North', (m) => {
    nave(m, -2700, -380, 560, 1150, 900, KIND.brick, KIND.tile, 6);
    m.box([-380, -380, -150], [380, 380, 3300], { kind: KIND.brick });
    four(m, (f) => { for (const z of [700, 1500, 2350]) windows(f, 382, -230, 230, z, z + 520, 2, 1, KIND.glass, 0.55); f.box([372, -390, 3300], [402, 390, 3340], { kind: KIND.white }); const clock = new Mesh(); clock.revolve([[0, 0], [135, 0]], { sides: 24, kind: KIND.white }); f.append(clock, { place: (p) => [388, p[0], 3080 + p[1]], turn: () => [1, 0, 0] }); });
    spire(m, 400, 3340, 4100, KIND.dome); spire(m, 170, 4000, 6300, KIND.dome);
  });
  make('SM_LW_Landmark_British', (m) => {
    nave(m, -2300, -330, 470, 820, 560, KIND.stone, KIND.slate, 6);
    m.box([-330, -330, -150], [330, 330, 2300], { kind: KIND.stone });
    four(m, (f) => { windows(f, 332, -210, 210, 1450, 2100, 2, 1, KIND.beam, 0.62); windows(f, 332, -110, 110, 500, 1000, 1, 1); for (let i = -3; i <= 3; i += 2) f.box([300, i * 95 - 48, 2300], [338, i * 95 + 48, 2390], { kind: KIND.stone }); f.box([296, 296, -150], [372, 372, 2330], { kind: KIND.stone }); });
    for (const x of [-1, 1]) for (const y of [-1, 1]) spire(m, 44, 2330, 2660, KIND.stone, [x * 330, y * 330]);
  });
  make('SM_LW_Landmark_Med', (m) => {
    nave(m, -2300, 0, 620, 1050, 260, KIND.plaster, KIND.tile, 5, 0.3);
    m.revolve([[430, 1050], [430, 1500], [455, 1510], [455, 1550]], { sides: 24, kind: KIND.plaster, center: [-1500, 0, 0] });
    m.revolve([[440, 1550], [425, 1700], [370, 1850], [270, 1975], [140, 2050], [60, 2075], [60, 2230], [75, 2240], [0, 2360]], { sides: 24, kind: KIND.tile, center: [-1500, 0, 0] });
    const tower = new Mesh(); tower.box([-210, -210, -150], [210, 210, 2700], { kind: KIND.plaster });
    four(tower, (f) => { windows(f, 212, -110, 110, 2150, 2600, 1, 1, KIND.beam, 0.75); f.box([200, -226, 2060], [226, 226, 2090], { kind: KIND.stone }); f.box([200, -226, 2690], [232, 232, 2730], { kind: KIND.stone }); });
    spire(tower, 215, 2730, 3150, KIND.tile); m.put(tower, [-180, 900, 0]);
    const front = new Mesh(); front.quad([[4, -110, 0], [4, 110, 0], [4, 110, 380], [4, -110, 380]], { kind: KIND.door, normal: [1, 0, 0], uv: [[0, 0], [1, 0], [1, 1], [0, 1]] }); m.append(front);
  });
  make('SM_LW_Landmark_Nordic', (m) => {
    nave(m, -1500, -210, 370, 560, 480, KIND.planks, KIND.slate, 5, 0.35); m.box([-210, -210, -100], [210, 210, 1350], { kind: KIND.planks });
    four(m, (f) => { windows(f, 212, -90, 90, 900, 1200, 1, 1, KIND.beam, 0.7); f.box([196, 196, -100], [222, 222, 1360], { kind: KIND.white }); }); m.box([-230, -230, 1350], [230, 230, 1380], { kind: KIND.white }); spire(m, 235, 1380, 2550, KIND.slate);
  });
  make('SM_LW_Landmark_Asia', (m) => {
    // Pagode mit fünf Dächern
    let z = 160; m.box([-560, -560, -150], [560, 560, 160], { kind: KIND.stone });
    for (let i = 0; i < 5; i++) {
      const half = 390 - i * 42, h = 310 - i * 14, out = half + 235 - i * 14;
      m.box([-half, -half, z], [half, half, z + h], { kind: KIND.plaster, skip: '-z+z' });
      four(m, (f) => {
        for (let k = 0; k <= 3; k++) { const y = lerp(-half, half, k / 3); f.box([half - 6, y - 11, z], [half + 9, y + 11, z + h], { kind: KIND.shutter }); }
        f.quad([[half + 3, -half * 0.3, z + 10], [half + 3, half * 0.3, z + 10], [half + 3, half * 0.3, z + h * 0.8], [half + 3, -half * 0.3, z + h * 0.8]], { kind: KIND.paper, normal: [1, 0, 0], uv: [[0, 0], [1, 0], [1, 1], [0, 1]] });
        const steps = 7, inner = half - 40, rise = 165;
        for (let a = 0; a < steps; a++) {
          const t0 = a / steps, t1 = (a + 1) / steps;
          const at = (t, y) => { const x = lerp(inner, out, t), lift = Math.pow(Math.abs(y), 3) * t * t * 52; return [x, y * x, z + h + rise * Math.pow(1 - t, 1.6) + lift]; };
          for (let b = 0; b < 8; b++) {
            const y0 = -1 + b / 4, y1 = y0 + 0.25;
            const p = [at(t0, y0), at(t0, y1), at(t1, y1), at(t1, y0)];
            const n = norm(cross(sub(p[2], p[0]), sub(p[1], p[3])));
            const up = n[2] < 0 ? mul(n, -1) : n;
            f.quad(p, { kind: KIND.glazed, normal: up, uv: p.map((q) => [q[1] / 100, t0 * 3 + (q === p[2] || q === p[3] ? 3 / steps : 0)]) });
            f.quad(p.map((q) => [q[0], q[1], q[2] - 16]), { kind: KIND.beam, normal: mul(up, -1), shade: 0.55 });
          }
        }
      });
      z += h + 105;
    }
    m.revolve([[70, z - 40], [60, z + 60], [14, z + 80], [14, z + 160], [34, z + 175], [12, z + 190], [30, z + 235], [11, z + 250], [26, z + 300], [9, z + 315], [20, z + 360], [6, z + 380], [0, z + 620]], { sides: 12, kind: KIND.dome });
  });
  make('SM_LW_Landmark_Orient', (m) => {
    m.box([-900, -900, -150], [900, 900, 820], { kind: KIND.plaster, topKind: KIND.flat });
    four(m, (f) => { for (let i = -3; i <= 3; i++) { const y = i * 235; const q = 78; const pts = [[902, y - q, 120], [902, y + q, 120], [902, y + q, 470], [902, y + q * 0.6, 570], [902, y, 620], [902, y - q * 0.6, 570], [902, y - q, 470]]; const v = pts.map((p) => f.vertex(p, [1, 0, 0], [(p[1] - y + q) / (2 * q), (p[2] - 120) / 500], KIND.glass)); for (let k = 1; k < 6; k++) f.triangle(v[0], v[k], v[k + 1]); } for (let i = -8; i <= 8; i++) f.box([870, i * 104 - 30, 820], [904, i * 104 + 30, 900], { kind: KIND.plaster }); });
    m.revolve([[560, 820], [560, 1120], [590, 1130], [590, 1160]], { sides: 32, kind: KIND.plaster });
    m.revolve([[560, 1160], [585, 1300], [560, 1470], [480, 1640], [350, 1780], [190, 1880], [60, 1930], [22, 1945], [16, 2120], [0, 2200]], { sides: 32, kind: KIND.dome });
    for (const s of [-1, 1]) { const t = new Mesh(); t.box([-140, -140, -150], [140, 140, 900], { kind: KIND.plaster }); t.revolve([[112, 900], [104, 2300], [165, 2360], [165, 2460], [95, 2465], [90, 2850], [125, 2870], [125, 2910]], { sides: 14, kind: KIND.plaster }); t.revolve([[112, 2910], [122, 2990], [90, 3080], [30, 3160], [8, 3180], [0, 3420]], { sides: 14, kind: KIND.dome }); m.put(t, [760, s * 1050, 0]); }
  });
  make('SM_LW_Landmark_Tropic', (m) => {
    nave(m, -1500, 0, 430, 720, 330, KIND.plaster, KIND.metal, 5, 0.34);
    m.box([0, -470, -100], [130, 470, 900], { kind: KIND.plaster }); m.box([0, -230, 900], [130, 230, 1330], { kind: KIND.plaster }); const f = new Mesh(); windows(f, 132, -150, 150, 960, 1260, 2, 1, KIND.beam, 0.7); f.quad([[132, -95, 0], [132, 95, 0], [132, 95, 330], [132, -95, 330]], { kind: KIND.door, normal: [1, 0, 0], uv: [[0, 0], [1, 0], [1, 1], [0, 1]] }); m.append(f); m.box([-10, -245, 1330], [140, 245, 1355], { kind: KIND.white }); m.box([58, -6, 1355], [70, 6, 1520], { kind: KIND.white }); m.box([58, -46, 1450], [70, 46, 1462], { kind: KIND.white });
  });
  make('SM_LW_Landmark_America', (m) => {
    nave(m, -1900, -230, 480, 700, 430, KIND.planks, KIND.slate, 5, 0.32); m.box([-230, -230, -100], [230, 230, 1500], { kind: KIND.planks }); four(m, (f) => { windows(f, 232, -80, 80, 1050, 1350, 1, 1, KIND.beam, 0.8); f.box([215, 215, -100], [240, 240, 1500], { kind: KIND.white }); }); m.box([-255, -255, 1500], [255, 255, 1530], { kind: KIND.white }); m.box([-150, -150, 1530], [150, 150, 1900], { kind: KIND.white }); m.box([-172, -172, 1900], [172, 172, 1925], { kind: KIND.white }); spire(m, 160, 1925, 3300, KIND.white);
  });
  // Hochhäuser: Abschnitt von vier Stockwerken, im Spiel gestapelt, dazu ein Aufsatz
  const tower = (name, half, kind, body) => {
    make(`SM_LW_${name}`, (m) => {
      m.box([-half + 20, -half + 20, 0], [half - 20, half - 20, 1400], { kind, skip: '-z+z' });
      four(m, (f) => body(f, half));
    });
    make(`SM_LW_${name}Top`, (m) => {
      m.box([-half, -half, 0], [half, half, 60], { kind: KIND.concrete, topKind: KIND.flat }); four(m, (f) => f.box([half - 30, -half, 60], [half, half, 170], { kind: KIND.concrete }));
      m.box([-half * 0.55, -half * 0.5, 60], [half * 0.4, half * 0.5, 480], { kind: KIND.metal }); m.box([-half * 0.8, half * 0.55, 60], [-half * 0.3, half * 0.85, 240], { kind: KIND.metal });
      m.tube([[0, 0, 480], [0, 0, 1700]], [14, 3], { sides: 6, kind: KIND.redwhite }); const l = new Mesh(); l.revolve([[0, -14], [14, 0], [0, 14]], { sides: 8, kind: KIND.lamp }); m.put(l, [0, 0, 1700]);
    });
  };
  tower('TowerGlass', 1250, KIND.curtain, (f, h) => { for (let i = 0; i <= 8; i++) f.box([h - 20, lerp(-h, h, i / 8) - 5, 0], [h - 8, lerp(-h, h, i / 8) + 5, 1400], { kind: KIND.metal, skip: '-x-z+z' }); f.box([h - 20, -h + 20, 0], [h - 4, h - 20, 26], { kind: KIND.metal, skip: '-x' }); });
  tower('TowerOffice', 1100, KIND.concrete, (f, h) => { for (let q = 0; q < 4; q++) for (let c = 0; c < 7; c++) { const y = lerp(-h + 60, h - 60, c / 7), w = (2 * h - 120) / 7; f.quad([[h - 34, y + 26, q * 350 + 90], [h - 34, y + w - 26, q * 350 + 90], [h - 34, y + w - 26, q * 350 + 300], [h - 34, y + 26, q * 350 + 300]], { kind: KIND.glass, normal: [1, 0, 0], uv: [[c, q], [c + 1, q], [c + 1, q + 1], [c, q + 1]] }); } for (let q = 0; q < 4; q++) f.box([h - 40, -h, q * 350], [h, h, q * 350 + 82], { kind: KIND.concrete, skip: '-x' }); for (let c = 0; c <= 7; c++) { const y = lerp(-h + 60, h - 60, c / 7); f.box([h - 40, y - 24, 0], [h - 4, y + 24, 1400], { kind: KIND.concrete, skip: '-x' }); } });
  tower('TowerFlats', 950, KIND.plaster, (f, h) => { for (let q = 0; q < 4; q++) for (let c = 0; c < 5; c++) { const w = (2 * h - 80) / 5, y = -h + 40 + w * c; const z = q * 350; f.quad([[h - 19, y + 30, z + 20], [h - 19, y + w - 30, z + 20], [h - 19, y + w - 30, z + 270], [h - 19, y + 30, z + 270]], { kind: KIND.glass, normal: [1, 0, 0], uv: [[c, q], [c + 1, q], [c + 1, q + 1], [c, q + 1]] }); if (c % 2 === 0) { f.box([h - 20, y + 10, z], [h + 115, y + w - 10, z + 16], { kind: KIND.concrete, skip: '-x' }); f.box([h + 107, y + 10, z + 16], [h + 115, y + w - 10, z + 112], { kind: KIND.curtain }); } } });
  return list;
}

const PARTS = { ...STYLES, ...SETS };

export function buildings() {
  const list = [];
  for (const [name, s] of Object.entries(PARTS)) {
    const put = (part, mesh) => list.push({ name: `SM_LW_${name}_${part}`, mesh, material: 'Building' });
    const plain = new Mesh(); wall(plain, s.h, s.wall, null, { base: 0 }); if (s.timber) timber(plain, s); if (s.piers) piers(plain, s); put('Wall', plain);
    put('Window', windowPanel(s, s.window));
    put('WindowB', windowPanel(s, s.windowB));
    const d = new Mesh(); door(d, s.h, s); if (s.timber) timber(d, s); if (s.piers) piers(d, s); put('Door', d);
    put('Shop', s.shop === 'gate' || s.shop === 'roller' ? gatePanel(s) : s.shop ? shopPanel(s) : windowPanel(s, s.window));
    put('Corner', corner(s));
    // Sockel unter dem Haus, gleicht Hänge aus
    const foot = new Mesh(); foot.box([-25, -HALF, -900], [6, HALF, 0], { kind: s.baseKind ?? KIND.base, skip: '-x-y+y-z' }); put('Foot', foot);
    if (s.flat) { put('Flat', flat(s)); put('Edge', edge(s)); } else for (const m of [2, 3, 4]) { put(`Roof${m}`, roof(s, m)); put(`RoofEnd${m}`, roofEnd(s, m)); put(`RoofEndOpen${m}`, roofEnd(s, m, true)); }
    put('Top', top(s));
  }
  for (const l of landmarks()) list.push({ ...l, material: 'Building' });
  return list;
}

/** Für Vorschau und Tests: ein Haus aus Teilen, so wie das Spiel es zusammensetzt (FBcsTownPlanner::AddHouse). */
export const STYLE_HEIGHT = Object.fromEntries(Object.entries(PARTS).map(([k, s]) => [k, s.h]));
export const STYLE_FLAT = Object.fromEntries(Object.entries(PARTS).map(([k, s]) => [k, !!s.flat]));
export const STYLE_WALL = Object.fromEntries(Object.entries(PARTS).map(([name, s]) => [name, s.wall]));
