/** Bäume, Büsche, Gras und Felsen. Jedes Blatt ist echte Geometrie, damit Nanite sie ohne Transparenz zeichnet. */
import { KIND, Mesh, random, add, sub, mul, norm, cross, rotate, rotZ, frame, mix, lerp, clamp, smooth, length } from './mesh.mjs';

const TAU = Math.PI * 2;
const GOLDEN = 2.399963229728653;

/** Blatt aus zwei Dreiecken, längs geknickt. */
function leaf(mesh, at, dir, normal, long, wide, o) {
  const side = norm(cross(dir, normal));
  const tip = add(at, mul(dir, long));
  const middle = add(at, mul(dir, long * 0.45));
  const fold = mul(normal, -wide * 0.18);
  const n = norm(add(mul(normal, 1 - o.round), mul(o.out, o.round)));
  const v = (p, uv) => mesh.vertex(p, n, uv, o.kind, o.weight, o.rand, o.shade);
  const a = v(at, [0.5, 0]);
  const b = v(add(add(middle, mul(side, wide / 2)), fold), [1, 0.45]);
  const c = v(tip, [0.5, 1]);
  const d = v(sub(add(middle, fold), mul(side, wide / 2)), [0, 0.45]);
  mesh.triangle(a, b, c);
  mesh.triangle(a, c, d);
}

/** Blätterwolke um einen Punkt: Blätter in einem Ellipsoid, außen dichter, Normalen zeigen von der Kronenmitte weg. */
function cluster(mesh, r, center, size, count, o) {
  const rand = r();
  for (let i = 0; i < count; i++) {
    const z = r() * 2 - 1, t = r() * TAU, q = Math.sqrt(1 - z * z);
    const dir = [q * Math.cos(t), q * Math.sin(t), z];
    const depth = Math.cbrt(lerp(0.12, 1, r()));
    const at = [center[0] + dir[0] * size[0] * depth, center[1] + dir[1] * size[0] * depth, center[2] + dir[2] * size[1] * depth];
    const out = norm(add(dir, mul(norm(sub(at, o.crown)), 1.1)));
    const n = norm(add(mul(out, 0.8), [r() - 0.5, r() - 0.5, r() * 0.9 + (o.up ?? 0.15)]));
    const hang = norm(add(cross(n, norm([r() - 0.5, r() - 0.5, r() - 0.5])), [0, 0, -(o.droop ?? 0.35)]));
    const s = lerp(0.7, 1.25, r());
    leaf(mesh, at, hang, n, o.long * s, o.wide * s, {
      kind: o.kind ?? KIND.leaf, out, round: 0.65, rand: clamp(rand * 0.7 + r() * 0.3),
      weight: o.weight(at), shade: clamp(lerp(0.35, 1, depth) * lerp(0.55, 1, clamp((dir[2] + 1) / 1.4))),
    });
  }
}

function curve(r, from, dir, long, steps, { bend = 0.15, up = 0, wobble = 0.12 } = {}) {
  const points = [from];
  let d = norm(dir);
  const step = long / steps;
  const drift = [r() - 0.5, r() - 0.5, (r() - 0.5) * 0.4];
  for (let i = 0; i < steps; i++) {
    d = norm(add(add(d, mul(drift, bend)), [(r() - 0.5) * wobble, (r() - 0.5) * wobble, up + (r() - 0.5) * wobble]));
    points.push(add(points[points.length - 1], mul(d, step)));
  }
  return points;
}

/** Laubbaum. shape: Radius der Krone je Höhe (0 unten bis 1 oben) als Anteil. */
export function broadleaf(seed, p) {
  const r = random(seed);
  const mesh = new Mesh();
  const H = p.height;
  const swayAt = (z) => Math.pow(clamp(z / H), 1.6);
  const weight = (at) => swayAt(at[2]);
  const trunkTop = H * (p.trunkShare ?? 0.8);
  const trunk = curve(r, [0, 0, -40], [0, 0, 1], trunkTop + 40, 9, { bend: p.lean ?? 0.05, wobble: p.wobble ?? 0.09, up: 0.12 });
  const radii = trunk.map((_, i) => p.radius * lerp(1, 0.22, i / (trunk.length - 1)) * (i === 0 ? 1.7 : i === 1 ? 1.12 : 1));
  mesh.tube(trunk, radii, { sides: 9, kind: p.barkKind ?? KIND.bark, weights: trunk.map((q) => swayAt(q[2]) * 0.8), shades: trunk.map((_, i) => lerp(0.75, 0.5, i / 9)) });
  const onTrunk = (t) => { const f = clamp(t) * (trunk.length - 1); const i = Math.min(Math.floor(f), trunk.length - 2); return mix(trunk[i], trunk[i + 1], f - i); };
  const crown = [trunk[6][0], trunk[6][1], H * lerp(p.crownFrom, 1, 0.42)];
  const branches = p.branches;
  for (let b = 0; b < branches; b++) {
    const t = lerp(p.crownFrom, 0.97, Math.pow((b + r() * 0.6) / branches, 0.9));
    const at = onTrunk((t * H) / trunkTop);
    const crownT = clamp((at[2] / H - p.crownFrom) / (1 - p.crownFrom));
    const reach = p.crown * p.shape(crownT) * lerp(0.75, 1.15, r());
    const turn = b * GOLDEN + r() * 0.5;
    const rise = lerp(p.rise[0], p.rise[1], crownT) + (r() - 0.5) * 0.25;
    const dir = [Math.cos(turn) * Math.cos(rise), Math.sin(turn) * Math.cos(rise), Math.sin(rise)];
    const limb = curve(r, at, dir, reach, 5, { bend: 0.25, wobble: 0.2, up: p.lift ?? 0.05 });
    const thick = p.radius * lerp(0.42, 0.16, crownT) * clamp(reach / p.crown + 0.25, 0.4, 1);
    mesh.tube(limb, limb.map((_, i) => thick * lerp(1, 0.18, i / 5)), { sides: 5, kind: p.barkKind ?? KIND.bark, weights: limb.map((q) => weight(q)), shades: limb.map(() => 0.42) });
    const twigs = p.twigs;
    for (let k = 0; k < twigs; k++) {
      const s = lerp(0.38, 1, (k + 0.6 * r()) / twigs);
      const base = limb[Math.min(5, Math.round(s * 5))];
      const out = norm(add(norm(sub(base, crown)), [(r() - 0.5) * 1.3, (r() - 0.5) * 1.3, (r() - 0.35) * 0.9]));
      const end = add(base, mul(out, reach * lerp(0.16, 0.34, r())));
      mesh.tube([base, mix(base, end, 0.55), end], [thick * 0.32, thick * 0.2, 1], { sides: 3, kind: p.barkKind ?? KIND.bark, weights: [weight(base), weight(end), weight(end)], shades: [0.4, 0.4, 0.4] });
      cluster(mesh, r, end, [p.clump * lerp(0.75, 1.2, r()), p.clump * (p.flat ?? 0.72)], p.leaves, { crown, long: p.leaf[0], wide: p.leaf[1], weight, droop: p.droop, kind: p.leafKind, up: p.up });
    }
    if (r() < 0.75) cluster(mesh, r, limb[5], [p.clump, p.clump * (p.flat ?? 0.72)], p.leaves, { crown, long: p.leaf[0], wide: p.leaf[1], weight, droop: p.droop, kind: p.leafKind, up: p.up });
  }
  for (let i = 0; i < (p.top ?? 3); i++) cluster(mesh, r, add(trunk[trunk.length - 1], [(r() - 0.5) * p.clump, (r() - 0.5) * p.clump, r() * p.clump]), [p.clump * 1.1, p.clump * 0.8], p.leaves, { crown, long: p.leaf[0], wide: p.leaf[1], weight, droop: p.droop, kind: p.leafKind, up: p.up });
  return mesh;
}

/** Fichte und Tanne: Quirle aus hängenden Ästen mit feinen Zweigen. */
export function spruce(seed, { height = 2200, spread = 430, radius = 24, whorls = 38, from = 0.07, droop = 0.32, twig = 14 } = {}) {
  const r = random(seed);
  const mesh = new Mesh();
  const swayAt = (z) => Math.pow(clamp(z / height), 1.8) * 0.8;
  const trunk = [];
  for (let i = 0; i <= 10; i++) trunk.push([(r() - 0.5) * 10, (r() - 0.5) * 10, lerp(-40, height, i / 10)]);
  mesh.tube(trunk, trunk.map((_, i) => radius * lerp(1.25, 0.06, i / 10)), { sides: 8, kind: KIND.bark, weights: trunk.map((q) => swayAt(q[2])), shades: trunk.map(() => 0.35) });
  for (let w = 0; w < whorls; w++) {
    const t = lerp(from, 0.985, Math.pow(w / (whorls - 1), 0.92));
    const z = t * height;
    const reach = spread * Math.pow(1 - t, 0.82) * lerp(0.85, 1.12, r()) + 18;
    const count = Math.max(4, Math.round(lerp(9, 5, t)));
    const start = r() * TAU;
    for (let b = 0; b < count; b++) {
      if (r() < 0.08) continue;
      const high = z + (r() - 0.5) * (height / whorls) * 1.5;
      const turn = start + (b / count) * TAU + (r() - 0.5) * 0.35;
      const long = reach * lerp(0.62, 1.18, r());
      const sag = droop * lerp(1.15, -0.5, t);
      const flat = [Math.cos(turn), Math.sin(turn), 0];
      const side = [-flat[1], flat[0], 0];
      const at = (s) => add([0, 0, high], add(mul(flat, long * s), [0, 0, -sag * long * s * (1.35 - 0.75 * s)]));
      const points = [at(0), at(0.35), at(0.7), at(1)];
      mesh.tube(points, [radius * 0.13, radius * 0.1, radius * 0.06, 0.6], { sides: 3, kind: KIND.bark, weights: points.map((q) => swayAt(q[2]) + 0.05), shades: [0.3, 0.35, 0.4, 0.5] });
      const rand = r();
      const twigs = Math.max(4, Math.round(twig * clamp(long / spread + 0.15)));
      for (let k = 0; k < twigs; k++) {
        const s = lerp(0.12, 1, (k + r() * 0.5) / twigs);
        const base = at(s);
        const size = long * 0.42 * (1 - s * 0.62) * lerp(0.8, 1.15, r()) + 14;
        for (const sign of [-1, 1]) {
          const dir = norm(add(add(mul(flat, 0.75), mul(side, sign)), [0, 0, -0.18 - r() * 0.22]));
          const tip = add(base, mul(dir, size));
          const n = norm(add([0, 0, 1], mul(flat, 0.55)));
          const wide = size * 0.2 + 5;
          const across = norm(cross(dir, n));
          const shade = clamp(lerp(0.32, 1, s) * lerp(0.7, 1, t));
          const wt = swayAt(base[2]) + 0.08 * s;
          const v = (p, uv) => mesh.vertex(p, n, uv, KIND.needle, wt, rand, shade);
          const a = v(add(base, mul(across, wide * 0.35)), [0, 0]), b1 = v(sub(base, mul(across, wide * 0.35)), [1, 0]);
          const c = v(add(mix(base, tip, 0.55), add(mul(across, wide * 0.6), [0, 0, -4])), [0, 0.55]), d = v(add(mix(base, tip, 0.55), add(mul(across, -wide * 0.6), [0, 0, -4])), [1, 0.55]);
          const e = v(add(tip, [0, 0, -7]), [0.5, 1]);
          mesh.triangle(a, b1, d); mesh.triangle(a, d, c); mesh.triangle(c, d, e);
        }
      }
    }
  }
  return mesh;
}

/** Kiefern aller Art: kahler Stamm, Nadelbüschel an den Astenden. flat: 0 Kugel, 1 Schirm. */
export function pine(seed, p) {
  const r = random(seed);
  const mesh = new Mesh();
  const H = p.height;
  const swayAt = (z) => Math.pow(clamp(z / H), 1.7);
  const weight = (at) => swayAt(at[2]);
  const trunk = curve(r, [0, 0, -40], norm([(r() - 0.5) * (p.lean ?? 0.15), (r() - 0.5) * (p.lean ?? 0.15), 1]), H * 0.94 + 40, 10, { bend: p.bend ?? 0.05, wobble: p.wobble ?? 0.1, up: 0.1 });
  mesh.tube(trunk, trunk.map((_, i) => p.radius * lerp(1.15, 0.3, i / 10)), { sides: 9, kind: KIND.bark, rand: 0.9, weights: trunk.map((q) => swayAt(q[2]) * 0.8), shades: trunk.map(() => 0.8) });
  const crown = [trunk[8][0], trunk[8][1], H * p.center];
  for (let b = 0; b < p.branches; b++) {
    const layer = p.layers ? Math.floor((b / p.branches) * p.layers) / (p.layers - 1) : (b + r() * 0.7) / p.branches;
    const t = lerp(p.crownFrom, 0.96, layer);
    const i = clamp(t / 0.94) * 10;
    const at = mix(trunk[Math.min(9, Math.floor(i))], trunk[Math.min(10, Math.floor(i) + 1)], i % 1);
    const turn = b * GOLDEN + r() * 0.4;
    const reach = p.crown * p.shape(layer) * lerp(0.7, 1.12, r());
    const rise = lerp(p.rise[0], p.rise[1], layer);
    const limb = curve(r, at, [Math.cos(turn) * Math.cos(rise), Math.sin(turn) * Math.cos(rise), Math.sin(rise)], reach, 4, { bend: 0.2, wobble: 0.22, up: p.lift ?? 0.12 });
    mesh.tube(limb, limb.map((_, k) => p.radius * lerp(0.36, 0.08, k / 4)), { sides: 4, kind: KIND.bark, rand: 0.9, weights: limb.map((q) => weight(q)), shades: limb.map(() => 0.55) });
    for (let k = 0; k < p.tufts; k++) {
      const base = limb[k === 0 ? 4 : 2 + Math.floor(r() * 3)];
      const c = add(base, [(r() - 0.5) * p.clump * 1.7, (r() - 0.5) * p.clump * 1.7, r() * p.clump * 0.35]);
      cluster(mesh, r, c, [p.clump, p.clump * p.flat], p.needles, { crown, long: p.needle[0], wide: p.needle[1], weight, kind: KIND.needle, droop: -0.35, up: 0.6 });
    }
  }
  return mesh;
}

/** Säulenzypresse. */
export function cypress(seed, { height = 1300, spread = 105, count = 5200 } = {}) {
  const r = random(seed);
  const mesh = new Mesh();
  mesh.tube([[0, 0, -30], [0, 0, height * 0.3], [0, 0, height * 0.7]], [16, 12, 4], { sides: 6, kind: KIND.bark, shades: [0.6, 0.4, 0.4] });
  for (let i = 0; i < count; i++) {
    const t = Math.pow(r(), 0.85);
    const z = lerp(height * 0.045, height, t);
    const shape = Math.sin(Math.PI * Math.pow(1 - t, 0.62)) * 0.85 + 0.12 * (1 - t);
    const turn = r() * TAU;
    const lump = 1 + 0.16 * Math.sin(turn * 5 + z * 0.02) + 0.1 * Math.sin(z * 0.05 + turn * 2);
    const depth = lerp(0.55, 1, Math.sqrt(r()));
    const q = spread * shape * lump * depth;
    const out = norm([Math.cos(turn), Math.sin(turn), 0.25]);
    leaf(mesh, [Math.cos(turn) * q, Math.sin(turn) * q, z], norm(add([0, 0, 1], mul(out, 0.35 + r() * 0.3))), out, lerp(26, 52, r()), lerp(10, 17, r()), {
      kind: KIND.needle, out, round: 0.5, rand: r(), weight: Math.pow(t, 1.6) * 0.9, shade: lerp(0.3, 1, smooth(0.55, 1, depth)),
    });
  }
  return mesh;
}

/** Palme: gebogener Stamm, Wedel mit einzelnen Fiedern. */
export function palm(seed, { height = 1150, lean = 0.32, radius = 17, fronds = 24, frond = 430, leaflets = 30, fruit = true, upright = 0.55, stiff = 0.9 } = {}) {
  const r = random(seed);
  const mesh = new Mesh();
  const turn = r() * TAU;
  const trunk = [];
  for (let i = 0; i <= 14; i++) {
    const t = i / 14;
    const off = height * lean * (t * t * 0.7 + t * 0.12);
    trunk.push([Math.cos(turn) * off, Math.sin(turn) * off, lerp(-40, height, t)]);
  }
  mesh.tube(trunk, trunk.map((_, i) => radius * (i === 0 ? 1.7 : lerp(1.1, 0.72, i / 14)) * (i % 2 ? 1.05 : 0.96)), { sides: 9, kind: KIND.bark, rand: 0.35, weights: trunk.map((q) => Math.pow(clamp(q[2] / height), 2) * 0.55), shades: trunk.map(() => 0.85) });
  const top = trunk[14];
  for (let f = 0; f < fronds; f++) {
    const age = (f + 0.5) / fronds;
    const a = f * GOLDEN;
    const rise = lerp(1.25, -0.62, Math.pow(age, 0.9)) * (0.6 + upright);
    let dir = [Math.cos(a) * Math.cos(rise), Math.sin(a) * Math.cos(rise), Math.sin(rise)];
    const long = frond * lerp(0.8, 1.1, r()) * lerp(0.75, 1, smooth(0, 0.3, age));
    const spine = [add(top, [0, 0, 6])];
    const steps = 9;
    for (let i = 0; i < steps; i++) {
      dir = norm(add(dir, [0, 0, -lerp(0.09, 0.2, age) * (0.35 + i * 0.16) / stiff]));
      spine.push(add(spine[i], mul(dir, long / steps)));
    }
    const base = 0.55;
    const wt = (t) => clamp(base + t * 0.45);
    mesh.tube(spine, spine.map((_, i) => lerp(4.6, 0.7, i / steps)), { sides: 3, kind: KIND.palm, rand: 0.1, weights: spine.map((_, i) => wt(i / steps)), shades: spine.map(() => 0.9) });
    const rand = clamp(age * 0.85 + r() * 0.15);
    for (let l = 0; l < leaflets; l++) {
      const t = lerp(0.14, 0.995, l / (leaflets - 1));
      const i = Math.min(steps - 1, Math.floor(t * steps));
      const at = mix(spine[i], spine[i + 1], t * steps - i);
      const along = norm(sub(spine[i + 1], spine[i]));
      const side = norm(cross(along, [0, 0, 1]));
      const up = norm(cross(side, along));
      const size = long * 0.27 * Math.sin(Math.PI * clamp(0.16 + t * 0.8)) + 10;
      for (const s of [-1, 1]) {
        const d = norm(add(add(mul(side, s), mul(along, 0.55 + t * 0.6)), mul(up, 0.22 - age * 0.55 - r() * 0.2)));
        const n = norm(add(up, mul(side, s * 0.35)));
        const tip = add(add(at, mul(d, size)), [0, 0, -size * 0.2]);
        const mid = add(at, mul(d, size * 0.45));
        const w = mul(along, lerp(4.2, 2.4, t));
        const v = (p, uv) => mesh.vertex(p, n, uv, KIND.palm, wt(t), rand, lerp(0.6, 1, smooth(0, 0.35, t)));
        const A = v(at, [0.5, 0]), B = v(add(mid, w), [1, 0.45]), C = v(tip, [0.5, 1]), D = v(sub(mid, w), [0, 0.45]);
        mesh.triangle(A, B, C); mesh.triangle(A, C, D);
      }
    }
  }
  if (fruit) for (let i = 0; i < 7; i++) {
    const nut = new Mesh();
    nut.revolve([[0, -13], [9, -9], [12, 0], [9, 9], [0, 13]], { sides: 7, kind: KIND.fruit });
    mesh.put(nut, add(top, [Math.cos(i * GOLDEN) * 20, Math.sin(i * GOLDEN) * 20, -14 - (i % 3) * 9]), i, 1, { rand: r() });
  }
  return mesh;
}

export function bamboo(seed, { height = 1100, culms = 26 } = {}) {
  const r = random(seed);
  const mesh = new Mesh();
  for (let c = 0; c < culms; c++) {
    const a = r() * TAU, q = Math.sqrt(r()) * 170;
    const h = height * lerp(0.65, 1.1, r());
    const out = [Math.cos(a), Math.sin(a), 0];
    const bend = lerp(0.05, 0.28, r());
    const at = (t) => add([out[0] * q, out[1] * q, -20 + h * (t - 0.09 * t * t * t)], mul(out, h * bend * t * t * t));
    const points = Array.from({ length: 9 }, (_, i) => at(i / 8));
    const wt = (t) => Math.pow(t, 1.8);
    mesh.tube(points, points.map((_, i) => lerp(5.2, 1, i / 8)), { sides: 5, kind: KIND.bamboo, rand: r(), weights: points.map((_, i) => wt(i / 8)), shades: points.map((_, i) => lerp(0.5, 0.95, i / 8)) });
    for (let k = 0; k < 90; k++) {
      const t = lerp(0.32, 1, Math.pow(r(), 0.75));
      const p = at(t);
      const d = norm([r() - 0.5 + out[0] * 0.3, r() - 0.5 + out[1] * 0.3, -0.25 - r() * 0.5]);
      const start = add(p, mul(norm([r() - 0.5, r() - 0.5, r() * 0.3]), 60 * r() + 10));
      leaf(mesh, start, d, norm([d[0] * 0.4, d[1] * 0.4, 1]), lerp(26, 46, r()), 7, { kind: KIND.leaf, out: norm([p[0], p[1], 200]), round: 0.45, rand: r(), weight: wt(t), shade: lerp(0.5, 1, t) });
    }
  }
  return mesh;
}

export function bush(seed, { size = 130, clumps = 9, leaves = 120, leafSize = [15, 9], flower = 0, kind = KIND.leaf } = {}) {
  const r = random(seed);
  const mesh = new Mesh();
  const crown = [0, 0, size * 0.25];
  const weight = (p) => clamp(p[2] / (size * 1.6)) * 0.35;
  for (let i = 0; i < clumps; i++) {
    const a = i * GOLDEN, q = size * 0.72 * Math.sqrt(i / clumps);
    const c = [Math.cos(a) * q, Math.sin(a) * q, size * lerp(0.75, 0.32, i / clumps) * lerp(0.8, 1.2, r())];
    mesh.tube([[0, 0, -15], mix([0, 0, 0], c, 0.6), c], [4, 2.5, 1], { sides: 3, kind: KIND.bark, shades: [0.4, 0.4, 0.4] });
    cluster(mesh, r, c, [size * 0.42, size * 0.36], leaves, { crown, long: leafSize[0], wide: leafSize[1], weight, droop: 0.1, up: 0.4, kind });
    if (flower) cluster(mesh, r, add(c, [0, 0, size * 0.09]), [size * 0.42, size * 0.33], Math.round(leaves * flower), { crown, long: 8, wide: 7, weight, kind: KIND.flower, up: 0.8 });
  }
  return mesh;
}

/** Grasbüschel, wide: Fläche in cm. */
export function grass(seed, { blades = 260, wide = 120, height = 55, width = 2.2, reed = false } = {}) {
  const r = random(seed);
  const mesh = new Mesh();
  for (let i = 0; i < blades; i++) {
    const a = r() * TAU, q = Math.sqrt(r()) * wide;
    const at = [Math.cos(a) * q, Math.sin(a) * q, -6];
    const h = height * lerp(0.55, 1.15, r()) * lerp(1, 0.75, q / wide);
    const t = r() * TAU;
    const lean = [Math.cos(t), Math.sin(t), 0];
    const side = [-lean[1], lean[0], 0];
    const bend = lerp(0.1, reed ? 0.25 : 0.6, r());
    const n = norm(add(mul(lean, -0.35), [0, 0, 1]));
    const rand = r();
    const p = (s) => add(at, add(mul(lean, h * bend * s * s), [0, 0, h * s * (1 - 0.25 * bend * s)]));
    const v = (s, k) => mesh.vertex(add(p(s), mul(side, k * width * (1 - s * 0.8))), n, [k * 0.5 + 0.5, s], KIND.grass, s * 0.5, rand, lerp(0.35, 1, s));
    const A = v(0, -1), B = v(0, 1), C = v(0.55, -1), D = v(0.55, 1), E = v(1, 0);
    mesh.triangle(A, B, D); mesh.triangle(A, D, C); mesh.triangle(C, D, E);
    if (reed && i % 4 === 0) {
      const top = p(1);
      mesh.tube([sub(top, [0, 0, 4]), add(top, [0, 0, 12]), add(top, [0, 0, 24])], [1, 3.2, 0.5], { sides: 4, kind: KIND.fruit, weights: [0.5, 0.5, 0.5], rand });
    }
  }
  return mesh;
}

/** Felsen: verbeulte Kugel mit flachen Bruchkanten. */
export function rock(seed, { size = 150, flat = 0.7, rough = 0.35, sides = 30, rings = 20 } = {}) {
  const r = random(seed);
  const cuts = Array.from({ length: 11 }, () => ({ n: norm([r() - 0.5, r() - 0.5, r() - 0.4]), d: lerp(0.55, 0.92, r()) }));
  const at = (i, k) => {
    const th = (i / rings) * Math.PI, ph = (k / sides) * TAU;
    const d = [Math.sin(th) * Math.cos(ph), Math.sin(th) * Math.sin(ph), Math.cos(th)];
    let q = 1;
    for (const c of cuts) { const f = d[0] * c.n[0] + d[1] * c.n[1] + d[2] * c.n[2]; if (f > 0.05) q = Math.min(q, c.d / f); }
    q *= 1 + rough * 0.18 * Math.sin(ph * 5 + th * 7) * Math.sin(th * 6 + seed);
    return [d[0] * q * size, d[1] * q * size * 0.85, d[2] * q * size * flat + size * flat * 0.35];
  };
  const mesh = new Mesh();
  for (let i = 0; i < rings; i++) for (let k = 0; k < sides; k++) {
    const p = [at(i, k), at(i, k + 1), at(i + 1, k + 1), at(i + 1, k)];
    const n = norm(cross(sub(p[2], p[0]), sub(p[1], p[3])));
    const center = mix(p[0], p[2], 0.5);
    const outside = n[0] * center[0] + n[1] * center[1] + n[2] * (center[2] - size * flat * 0.35) < 0 ? mul(n, -1) : n;
    const out = norm(add(mul(outside, 0.7), mul(norm(sub(center, [0, 0, size * flat * 0.35])), 0.5)));
    mesh.quad(p, { kind: KIND.rock, normal: out, rand: r() * 0.2 + 0.4, shade: lerp(0.6, 1, clamp(center[2] / (size * flat))) });
  }
  return mesh;
}

/** Stück Wald für die Ferne: viele einfache Bäume in einem Modell. */
export function forest(seed, type, { trees = 15, wide = 2900 } = {}) {
  const r = random(seed);
  const mesh = new Mesh();
  for (let i = 0; i < trees; i++) {
    const a = i * GOLDEN, q = wide * 0.5 * Math.sqrt((i + 0.4) / trees);
    const x = Math.cos(a) * q + (r() - 0.5) * 240, y = Math.sin(a) * q + (r() - 0.5) * 240;
    const h = (type === 'conifer' ? 2000 : type === 'palm' ? 1100 : 1500) * lerp(0.7, 1.15, r());
    const rand = r();
    mesh.tube([[x, y, -120], [x, y, h * 0.6]], [22, 12], { sides: 4, kind: KIND.bark, shades: [0.4, 0.4] });
    const count = type === 'conifer' ? 210 : 190;
    const wideCrown = (type === 'conifer' ? 330 : type === 'palm' ? 330 : 470) * lerp(0.8, 1.15, r());
    for (let l = 0; l < count; l++) {
      const t = r() * TAU;
      let z, reach;
      if (type === 'conifer') { const s = Math.pow(r(), 1.15); z = lerp(0.08, 1, s) * h; reach = wideCrown * (1 - s) * lerp(0.75, 1.05, r()) + 25; }
      else if (type === 'palm') { z = h * 0.95 + (r() - 0.55) * 150; reach = wideCrown * Math.sqrt(r()); }
      else { const s = r() * 2 - 1; z = h * 0.66 + s * h * 0.36; reach = wideCrown * Math.sqrt(1 - s * s) * lerp(0.8, 1.08, r()); }
      const out = norm([Math.cos(t), Math.sin(t), type === 'conifer' ? 0.55 : (z - h * 0.55) / (h * 0.4)]);
      const n = norm(add(out, [(r() - 0.5) * 0.6, (r() - 0.5) * 0.6, r() * 0.5]));
      const d = type === 'conifer' ? norm([out[0], out[1], -0.45]) : norm(cross(n, [r() - 0.5, r() - 0.5, r() - 0.5]));
      const long = type === 'conifer' ? lerp(110, 190, r()) * (1.15 - z / h * 0.6) : lerp(130, 210, r());
      const tip = [x + Math.cos(t) * reach, y + Math.sin(t) * reach, z];
      leaf(mesh, type === 'conifer' ? sub(tip, mul(d, long * 0.6)) : tip, d, n, long, long * (type === 'palm' ? 0.35 : 0.72), {
        kind: type === 'conifer' ? KIND.needle : type === 'palm' ? KIND.palm : KIND.leaf, out, round: 0.75, rand: clamp(rand * 0.8 + r() * 0.2),
        weight: Math.pow(z / h, 2) * 0.4, shade: clamp(lerp(0.45, 1, z / h) * lerp(0.75, 1, r())),
      });
    }
  }
  return mesh;
}

const round = (t) => Math.sqrt(Math.max(0, 1 - Math.pow(t * 1.75 - 0.72, 2))) * 0.9 + 0.12;
const oval = (t) => Math.sin(Math.PI * clamp(t * 0.86 + 0.1)) * 0.95 + 0.08;

export function trees() {
  const list = [];
  const put = (name, mesh, flags) => list.push({ name, mesh, material: 'Foliage', flags });
  const oak = { height: 1650, radius: 42, crown: 700, crownFrom: 0.22, branches: 19, twigs: 6, clump: 205, leaves: 105, leaf: [50, 32], rise: [0.25, 1.05], shape: round, lift: 0.08, wobble: 0.16 };
  put('SM_LW_Oak_A', broadleaf(11, oak));
  put('SM_LW_Oak_B', broadleaf(12, { ...oak, height: 1450, crown: 780, branches: 18 }));
  put('SM_LW_Beech_A', broadleaf(21, { height: 2150, radius: 36, crown: 560, crownFrom: 0.16, branches: 28, twigs: 5, clump: 190, leaves: 92, leaf: [47, 30], lean: 0.02, rise: [0.35, 1.2], shape: oval, wobble: 0.08 }));
  put('SM_LW_Birch_A', broadleaf(31, { height: 1650, radius: 17, crown: 330, crownFrom: 0.22, branches: 28, twigs: 4, clump: 125, leaves: 95, leaf: [29, 20], lean: 0.03, rise: [0.75, 1.2], shape: oval, droop: 1.1, flat: 1.15, lift: -0.02, barkKind: KIND.bark, wobble: 0.08 }));
  put('SM_LW_Spruce_A', spruce(41));
  put('SM_LW_Spruce_B', spruce(42, { height: 1700, spread: 360, whorls: 32 }));
  put('SM_LW_Pine_A', pine(51, { height: 1950, radius: 27, crown: 420, center: 0.72, crownFrom: 0.58, branches: 21, tufts: 4, clump: 130, flat: 0.55, needles: 135, needle: [52, 9], rise: [0.05, 0.9], shape: (t) => 1 - t * 0.55 }));
  put('SM_LW_StonePine_A', pine(61, { height: 1450, radius: 34, crown: 660, center: 0.5, crownFrom: 0.7, branches: 27, tufts: 5, clump: 145, flat: 0.42, needles: 125, needle: [50, 10], rise: [0.42, 0.95], shape: (t) => lerp(1, 0.45, t), lift: 0.09 }));
  put('SM_LW_Cypress_A', cypress(71));
  put('SM_LW_Olive_A', broadleaf(81, { height: 620, radius: 32, crown: 330, crownFrom: 0.28, branches: 16, twigs: 5, clump: 100, leaves: 125, leaf: [23, 8], rise: [0.35, 1], shape: round, wobble: 0.42, lean: 0.25, trunkShare: 0.62 }));
  put('SM_LW_CoconutPalm_A', palm(91));
  put('SM_LW_CoconutPalm_B', palm(92, { height: 880, lean: 0.52, frond: 400 }));
  put('SM_LW_DatePalm_A', palm(101, { height: 1000, lean: 0.03, radius: 25, fronds: 38, frond: 340, leaflets: 28, upright: 0.7, stiff: 1.3, fruit: false }));
  put('SM_LW_Acacia_A', broadleaf(111, { height: 720, radius: 22, crown: 620, crownFrom: 0.52, branches: 19, twigs: 6, clump: 145, leaves: 105, leaf: [22, 13], rise: [0.35, 0.62], shape: (t) => lerp(1, 0.55, t), flat: 0.28, wobble: 0.3, lean: 0.12, trunkShare: 0.72 }));
  put('SM_LW_Jungle_A', broadleaf(121, { height: 2900, radius: 58, crown: 820, crownFrom: 0.46, branches: 22, twigs: 6, clump: 260, leaves: 92, leaf: [74, 40], lean: 0.03, rise: [0.3, 0.95], shape: round, wobble: 0.1 }));
  put('SM_LW_Jungle_B', broadleaf(122, { height: 1700, radius: 30, crown: 520, crownFrom: 0.24, branches: 21, twigs: 5, clump: 205, leaves: 78, leaf: [92, 38], rise: [0.4, 1.1], shape: round, droop: 0.7 }));
  put('SM_LW_Bamboo_A', bamboo(131));
  put('SM_LW_PadPine_A', pine(141, { height: 900, radius: 28, crown: 430, center: 0.35, crownFrom: 0.34, branches: 24, layers: 5, tufts: 5, clump: 100, flat: 0.34, needles: 120, needle: [32, 6.5], rise: [0.02, 0.4], shape: (t) => 1.05 - t * 0.62, bend: 0.38, wobble: 0.34, lean: 0.5, lift: 0.02 }));
  put('SM_LW_Maple_A', broadleaf(151, { height: 850, radius: 19, crown: 430, crownFrom: 0.24, branches: 15, twigs: 5, clump: 120, leaves: 120, leaf: [26, 22], rise: [0.3, 1], shape: round, flat: 0.55, leafKind: KIND.flower }));
  put('SM_LW_Bush_A', bush(161));
  put('SM_LW_Bush_B', bush(162, { size: 90, clumps: 7, leaves: 130, leafSize: [11, 6] }));
  put('SM_LW_Gorse_A', bush(163, { size: 120, leaves: 110, leafSize: [12, 4], flower: 0.75, kind: KIND.needle }));
  put('SM_LW_Mangrove_A', broadleaf(171, { height: 680, radius: 15, crown: 360, crownFrom: 0.38, branches: 15, twigs: 5, clump: 125, leaves: 95, leaf: [32, 17], rise: [0.35, 0.95], shape: round, wobble: 0.35, trunkShare: 0.7 }));
  put('SM_LW_Grass_A', grass(181, { blades: 230 }));
  put('SM_LW_BeachGrass_A', grass(182, { blades: 190, wide: 85, height: 85, width: 1.4 }));
  put('SM_LW_Reed_A', grass(183, { blades: 150, wide: 110, height: 210, width: 2.4, reed: true }));
  put('SM_LW_Rock_A', rock(191, { size: 170 }));
  put('SM_LW_Rock_B', rock(192, { size: 120, flat: 0.5 }));
  put('SM_LW_Boulder_A', rock(193, { size: 420, flat: 0.85, sides: 40, rings: 26 }));
  put('SM_LW_ForestLeaf_A', forest(201, 'leaf'));
  put('SM_LW_ForestConifer_A', forest(202, 'conifer', { trees: 19 }));
  put('SM_LW_ForestPalm_A', forest(203, 'palm', { trees: 12 }));
  return list;
}
