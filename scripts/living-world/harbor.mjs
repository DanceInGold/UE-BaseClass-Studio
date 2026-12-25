/** Hafen und Küste: Kai, Kräne, Container, Lagerhallen, Leuchttürme, Boote, Windräder. Kaikante bei X = 0, Wasser bei +X, Oberkante bei Z = 0. */
import { KIND, Mesh, random, add, sub, mul, norm, cross, lerp, clamp } from './mesh.mjs';

const W = 1200;

function quay() {
  const m = new Mesh();
  m.box([-2600, -W / 2, -1300], [0, W / 2, 0], { kind: KIND.concrete, skip: '-z-x-y+y' });
  m.box([-45, -W / 2, 0], [0, W / 2, 28], { kind: KIND.concrete, skip: '-y+y' });
  for (const y of [-400, 0, 400]) { m.box([0, y - 22, -420], [28, y + 22, -10], { kind: KIND.beam }); }
  for (const y of [-300, 300]) { const b = new Mesh(); b.revolve([[22, 0], [16, 12], [15, 34], [27, 42], [25, 52], [0, 56]], { sides: 12, kind: KIND.redwhite }); m.put(b, [-110, y, 0]); }
  for (const x of [-420, -1900]) m.box([x - 6, -W / 2, 0], [x + 6, W / 2, 5], { kind: KIND.metal, skip: '-y+y' });
  return m;
}

function pier() {
  const m = new Mesh();
  m.box([0, -140, -18], [600, 140, 0], { kind: KIND.planks });
  for (const x of [60, 340]) for (const y of [-125, 125]) m.tube([[x, y, -900], [x, y, 95]], [17, 15], { sides: 8, kind: KIND.beam, cap: true });
  for (const y of [-138, 130]) m.box([0, y, 0], [600, y + 8, 12], { kind: KIND.beam });
  return m;
}

/** Stab mit quadratischem Querschnitt. */
const bar = (m, a, b, w, kind) => m.tube([a, b], [w * 0.7, w * 0.7], { sides: 4, kind });

function craneBig() {
  const m = new Mesh();
  const H = 4600, k = KIND.steel;
  for (const y of [-1050, 1050]) {
    for (const x of [-420, -1900]) { bar(m, [x, y, 0], [x, y, H], 95, k); m.box([x - 90, y - 260, 0], [x + 90, y + 260, 150], { kind: KIND.beam }); }
    bar(m, [-420, y, 1500], [-1900, y, 1500], 80, k); bar(m, [-420, y, 1500], [-1900, y, 3300], 50, k); bar(m, [-420, y, H], [-1900, y, H], 95, k);
    bar(m, [-420, y, H], [-600, y * 0.2, H + 1700], 60, k); bar(m, [-1900, y, H], [-600, y * 0.2, H + 1700], 45, k);
  }
  for (const x of [-420, -1900]) { bar(m, [x, -1050, 1500], [x, 1050, 1500], 85, k); bar(m, [x, -1050, H], [x, 1050, H], 85, k); }
  for (const y of [-230, 230]) { bar(m, [-3600, y, H - 150], [5200, y, H - 150], 90, k); }
  for (let x = -3400; x < 5200; x += 500) bar(m, [x, -230, H - 150], [x + 250, 230, H - 150], 26, k);
  for (const y of [-200, 200]) { bar(m, [-600, y, H + 1700], [4600, y, H - 60], 18, k); bar(m, [-600, y, H + 1700], [2100, y, H - 60], 18, k); bar(m, [-600, y, H + 1700], [-3300, y, H - 60], 18, k); }
  m.box([-3300, -420, H - 80], [-2300, 420, H + 420], { kind: KIND.white });
  m.box([900, -170, H - 420], [1150, 170, H - 190], { kind: KIND.glass }); m.box([850, -240, H - 190], [1300, 240, H - 90], { kind: k });
  for (const y of [-90, 90]) bar(m, [1080, y, H - 200], [1080, y, 2100], 4, KIND.beam);
  m.box([960, -600, 2010], [1200, 600, 2090], { kind: KIND.shutter });
  const l = new Mesh(); l.revolve([[0, -20], [20, 0], [0, 20]], { sides: 8, kind: KIND.lamp }); m.put(l, [-600, 0, H + 1740]);
  return m;
}

function craneSmall() {
  const m = new Mesh();
  const k = KIND.steel;
  for (const y of [-300, 300]) for (const x of [-150, -750]) bar(m, [x, y, 0], [x * 0.75 - 110, y * 0.6, 900], 45, k);
  m.box([-760, -260, 900], [-140, 260, 980], { kind: k }); m.revolve([[190, 980], [190, 1080]], { sides: 16, kind: KIND.beam, center: [-450, 0, 0] });
  m.box([-720, -190, 1080], [-240, 190, 1450], { kind: KIND.white }); m.box([-250, -150, 1180], [-160, 150, 1400], { kind: KIND.glass });
  bar(m, [-320, -110, 1300], [1500, 0, 2900], 34, k); bar(m, [-320, 110, 1300], [1500, 0, 2900], 34, k); bar(m, [-560, 0, 1450], [-420, 0, 2350], 34, k); bar(m, [-420, 0, 2350], [1500, 0, 2900], 12, k);
  for (let i = 1; i < 9; i++) { const t = i / 9, y = 110 * (1 - t); bar(m, [lerp(-320, 1500, t), -y, lerp(1300, 2900, t)], [lerp(-320, 1500, t), y, lerp(1300, 2900, t)], 14, k); }
  bar(m, [1500, 0, 2900], [1500, 0, 900], 4, KIND.beam); m.box([1478, -22, 840], [1522, 22, 900], { kind: KIND.shutter });
  return m;
}

function containers(seed) {
  const r = random(seed);
  const m = new Mesh();
  for (let x = 0; x < 3; x++) for (let y = 0; y < 2; y++) {
    const high = 1 + Math.floor(r() * 4.4);
    for (let z = 0; z < high; z++) m.box([-250 * x - 244, (y - 1) * 1240 + 10, z * 262], [-250 * x, (y - 1) * 1240 + 1229, z * 262 + 259], { kind: KIND.container, rand: r(), skip: z ? '-z' : '-z' });
  }
  return m;
}

function warehouse() {
  const m = new Mesh();
  m.box([-1000, -1800, -200], [1000, 1800, 760], { kind: KIND.metal, skip: '-z+z' });
  m.box([-1008, -1808, -200], [1008, 1808, 110], { kind: KIND.concrete, skip: '-z+z' });
  const line = [[0, 1040], [1060, 745]];
  for (const s of [1, -1]) { m.quad([[0, -1840, line[0][1]], [0, 1840, line[0][1]], [s * 1060, 1840, 745], [s * 1060, -1840, 745]], { kind: KIND.metal, normal: norm([s * 0.28, 0, 1]) }); }
  for (const s of [1, -1]) { const A = m.vertex([-1000, s * 1800, 760], [0, s, 0], [-10, 7.6], KIND.metal), B = m.vertex([1000, s * 1800, 760], [0, s, 0], [10, 7.6], KIND.metal), C = m.vertex([0, s * 1800, 1035], [0, s, 0], [0, 10.3], KIND.metal); m.triangle(A, B, C); }
  for (let i = -2; i <= 2; i++) { m.box([1000, i * 640 - 190, 0], [1014, i * 640 + 190, 470], { kind: KIND.shutter, skip: '-x' }); m.quad([[1015, i * 640 - 190, 560], [1015, i * 640 + 190, 560], [1015, i * 640 + 190, 660], [1015, i * 640 - 190, 660]], { kind: KIND.glass, normal: [1, 0, 0], uv: [[0, 0], [3, 0], [3, 1], [0, 1]] }); }
  return m;
}

function tank() {
  const m = new Mesh();
  m.revolve([[900, -200], [900, 1300], [880, 1330], [500, 1420], [0, 1450]], { sides: 40, kind: KIND.white });
  for (const z of [420, 860, 1290]) m.revolve([[902, z], [915, z + 4], [915, z + 16], [902, z + 20]], { sides: 40, kind: KIND.metal });
  for (let i = 0; i < 20; i++) { const a = (i / 20) * 2.6, z = (i / 20) * 1300; m.box([0, 0, 0], [0, 0, 0], {}); const p = [Math.cos(a) * 940, Math.sin(a) * 940, z]; m.box([p[0] - 30, p[1] - 30, p[2]], [p[0] + 30, p[1] + 30, p[2] + 8], { kind: KIND.metal }); }
  return m;
}

function silo() {
  const m = new Mesh();
  for (let i = 0; i < 4; i++) for (const y of [0, 1]) m.revolve([[410, -200], [410, 3300], [0, 3420]], { sides: 22, kind: KIND.concrete, center: [y * -830, (i - 1.5) * 830, 0] });
  m.box([-1200, -1650, 3320], [380, 1650, 3650], { kind: KIND.metal }); m.box([-1200, 1650, -200], [100, 2300, 4300], { kind: KIND.concrete });
  return m;
}

const gallery = (m, r, z, kind) => { for (let i = 0; i < 18; i++) { const a = (i / 18) * Math.PI * 2; m.tube([[Math.cos(a) * r, Math.sin(a) * r, z], [Math.cos(a) * r, Math.sin(a) * r, z + 100]], [2.5, 2.5], { sides: 4, kind }); } m.revolve([[r - 3, z + 96], [r + 3, z + 96], [r + 3, z + 103], [r - 3, z + 103]], { sides: 24, kind }); };
function lighthouse(height, r0, r1, kind, capKind) {
  const m = new Mesh();
  m.revolve([[r0 + 90, -500], [r0 + 80, 40], [r0 + 10, 70]], { sides: 28, kind: KIND.stone });
  m.revolve([[r0, 60], [lerp(r0, r1, 0.35), height * 0.35], [lerp(r0, r1, 0.7), height * 0.7], [r1, height], [r1 + 75, height + 40], [r1 + 80, height + 70], [r1 * 0.72, height + 72]], { sides: 28, kind });
  gallery(m, r1 + 68, height + 72, KIND.white);
  m.revolve([[r1 * 0.7, height + 72], [r1 * 0.7, height + 140]], { sides: 16, kind: KIND.white });
  m.revolve([[r1 * 0.7, height + 140], [r1 * 0.7, height + 370]], { sides: 16, kind: KIND.curtain });
  const lamp = new Mesh(); lamp.revolve([[0, -70], [42, -45], [52, 0], [42, 45], [0, 70]], { sides: 12, kind: KIND.lamp }); m.put(lamp, [0, 0, height + 250]);
  m.revolve([[r1 * 0.82, height + 368], [r1 * 0.8, height + 385], [r1 * 0.5, height + 480], [20, height + 540], [22, height + 570], [0, height + 600], [0, height + 700]], { sides: 16, kind: capKind });
  for (let i = 1; i < 5; i++) { const a = i * 1.35, z = (height * i) / 5.4, q = lerp(r0, r1, z / height); m.put((() => { const w = new Mesh(); w.box([q - 14, -22, z], [q + 4, 22, z + 74], { kind: KIND.beam }); return w; })(), [0, 0, 0], a); }
  return m;
}

/** Rumpf aus Spanten. keel: Tiefe, sheer: Sprung am Bug. */
function hull(m, { long, beam, deep, high, sheer = 0.5, stern = 0.75, kind = KIND.hull, deck = KIND.planks, full = 0.55 }) {
  const n = 16, k = 7;
  const at = (i, j) => {
    const t = i / n, x = (t - 0.5) * long;
    const w = (beam / 2) * (t < 0.35 ? lerp(stern, 1, Math.sin((t / 0.35) * Math.PI / 2)) : Math.pow(Math.max(0, 1 - Math.pow((t - 0.35) / 0.65, 2.4)), full));
    const s = j / k, z1 = high * (1 + sheer * Math.pow(Math.max(0, (t - 0.4) / 0.6), 2) + 0.12 * Math.pow(Math.max(0, (0.3 - t) / 0.3), 2));
    const z = lerp(-deep * (1 - Math.pow(t, 6) * 0.9), z1, s);
    const q = Math.pow(Math.sin((Math.min(1, s * 1.25 + 0.02) * Math.PI) / 2), 0.7);
    return [x + s * long * 0.045 * Math.max(0, t - 0.6) * 2.5, w * q, z];
  };
  for (const side of [1, -1]) for (let i = 0; i < n; i++) for (let j = 0; j < k; j++) {
    const p = [at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)].map((q) => [q[0], q[1] * side, q[2]]);
    const c = norm(cross(sub(p[2], p[0]), sub(p[3], p[1])));
    m.quad(p, { kind, normal: c[1] * side < 0 ? mul(c, -1) : c, uv: p.map((q) => [q[0] / 100, q[2] / 100]), rand: 0.5 });
  }
  for (let i = 0; i < n; i++) { const a = at(i, k), b = at(i + 1, k); const d = high * 0.18; m.quad([[a[0], -a[1], a[2] - d], [b[0], -b[1], b[2] - d], [b[0], b[1], b[2] - d], [a[0], a[1], a[2] - d]], { kind: deck, normal: [0, 0, 1] }); for (const s of [1, -1]) m.quad([[a[0], s * a[1], a[2] - d], [b[0], s * b[1], b[2] - d], [b[0], s * b[1], b[2]], [a[0], s * a[1], a[2]]], { kind: KIND.white, normal: [0, -s, 0] }); }
  const e = Array.from({ length: k + 1 }, (_, j) => at(0, j));
  for (let j = 0; j < k; j++) m.quad([[e[j][0], -e[j][1], e[j][2]], [e[j][0], e[j][1], e[j][2]], [e[j + 1][0], e[j + 1][1], e[j + 1][2]], [e[j + 1][0], -e[j + 1][1], e[j + 1][2]]], { kind, normal: [-1, 0, 0] });
}
const sail = (m, a, b, c, belly) => {
  const n = 8, id = [];
  const flat = norm(cross(sub(b, a), sub(c, a)));
  for (let i = 0; i <= n; i++) for (let j = 0; j <= n - i; j++) { const u = i / n, v = j / n, w = 1 - u - v; const p = add(add(mul(a, w), mul(b, u)), mul(c, v)); id.push([i, j, add(p, mul(flat, belly * 16 * u * v * w + belly * 2 * w * (1 - w)))]); }
  const find = (i, j) => id.find((q) => q[0] === i && q[1] === j)[2];
  for (const s of [1, -1]) for (let i = 0; i < n; i++) for (let j = 0; j < n - i; j++) { const t = [[find(i, j), find(i + 1, j), find(i, j + 1)]]; if (j < n - i - 1) t.push([find(i + 1, j), find(i + 1, j + 1), find(i, j + 1)]); for (const q of t) { const v = q.map((p) => m.vertex(add(p, mul(flat, s * 0.4)), mul(flat, s), [p[0] / 100, p[2] / 100], KIND.white, 0, 0.5)); m.triangle(...v); } }
};

function boats() {
  const list = [];
  const make = (name, fn) => { const m = new Mesh(); fn(m); list.push([name, m]); };
  make('SM_LW_FishingBoat', (m) => {
    hull(m, { long: 1400, beam: 430, deep: 130, high: 150, sheer: 0.9 });
    m.box([-480, -135, 110], [-150, 135, 340], { kind: KIND.white }); m.box([-500, -150, 340], [-110, 150, 352], { kind: KIND.hull }); m.box([-149, -120, 235], [-145, 120, 310], { kind: KIND.glass, skip: '-x' });
    for (const y of [-137, 133]) m.box([-440, y, 235], [-190, y + 4, 310], { kind: KIND.glass });
    m.tube([[-300, 0, 350], [-300, 0, 820]], [7, 4], { sides: 6, kind: KIND.metal }); m.tube([[60, 0, 110], [60, 0, 640]], [9, 6], { sides: 6, kind: KIND.beam }); m.tube([[60, 0, 200], [-420, 0, 560]], [6, 4], { sides: 5, kind: KIND.beam }); m.tube([[60, 0, 640], [660, 0, 270]], [1.5, 1.5], { sides: 3, kind: KIND.beam }); m.tube([[60, 0, 640], [-300, 0, 820]], [1.5, 1.5], { sides: 3, kind: KIND.beam });
    for (let i = 0; i < 4; i++) m.box([120 + i * 74, -70, 115], [180 + i * 74, 70, 160], { kind: KIND.container, rand: i / 4 });
    const l = new Mesh(); l.revolve([[0, -9], [9, 0], [0, 9]], { sides: 6, kind: KIND.lamp }); m.put(l, [-300, 0, 826]);
  });
  const yacht = (m, sails) => {
    hull(m, { long: 1100, beam: 330, deep: 80, high: 92, sheer: 0.35, stern: 0.7, kind: KIND.white });
    m.box([-60, -12, -260], [90, 12, -70], { kind: KIND.beam }); m.box([-150, -90, 80], [220, 90, 135], { kind: KIND.white }); for (const y of [-92, 90]) m.box([-110, y, 98], [180, y + 2, 122], { kind: KIND.glass });
    m.tube([[100, 0, 80], [100, 0, 1500]], [8, 5], { sides: 6, kind: KIND.metal }); m.tube([[100, 0, 215], [-400, 0, 200]], [6, 5], { sides: 6, kind: KIND.metal });
    for (const y of [-150, 150]) m.tube([[60, y, 90], [100, 0, 1480]], [1, 1], { sides: 3, kind: KIND.metal }); m.tube([[545, 0, 125], [100, 0, 1470]], [1, 1], { sides: 3, kind: KIND.metal });
    if (sails) { sail(m, [92, 0, 230], [-390, 60, 225], [96, 0, 1470], 22); sail(m, [530, 0, 150], [60, 90, 170], [110, 0, 1380], 26); }
  };
  make('SM_LW_Yacht', (m) => yacht(m, false));
  make('SM_LW_Sailboat', (m) => yacht(m, true));
  make('SM_LW_Junk', (m) => {
    hull(m, { long: 1900, beam: 560, deep: 150, high: 210, sheer: 0.75, stern: 0.9, kind: KIND.planks });
    m.box([-900, -210, 190], [-420, 210, 430], { kind: KIND.planks }); m.box([-930, -230, 430], [-400, 230, 446], { kind: KIND.beam });
    const mast = (x, h, wide) => { m.tube([[x, 0, 150], [x, 0, h]], [14, 8], { sides: 7, kind: KIND.beam }); const n = 6; for (let i = 0; i < n; i++) { const z0 = 340 + ((h - 420) * i) / n, z1 = 340 + ((h - 420) * (i + 1)) / n, w = wide * (1 - 0.32 * i / n), w1 = wide * (1 - 0.32 * (i + 1) / n), up = 70; for (const s of [1, -1]) m.quad([[x + w * 0.28, 12, z0], [x - w * 0.72, 12 + 40, z0 + up], [x - w1 * 0.72, 12 + 40, z1 + up], [x + w1 * 0.28, 12, z1]].map((p) => [p[0], p[1] + s, p[2]]), { kind: KIND.shutter, normal: [0, s, 0], rand: 0.8 }); m.tube([[x + w * 0.28, 12, z0], [x - w * 0.72, 52, z0 + up]], [4, 4], { sides: 4, kind: KIND.beam }); } };
    mast(120, 1650, 900); mast(720, 1080, 560);
  });
  make('SM_LW_Buoy', (m) => {
    m.revolve([[0, -80], [110, -60], [125, 0], [110, 45], [55, 60]], { sides: 18, kind: KIND.shutter }); for (let i = 0; i < 4; i++) { const a = i * Math.PI / 2; m.tube([[Math.cos(a) * 70, Math.sin(a) * 70, 50], [Math.cos(a) * 24, Math.sin(a) * 24, 330]], [5, 5], { sides: 4, kind: KIND.shutter }); }
    m.revolve([[34, 330], [34, 345], [0, 346]], { sides: 12, kind: KIND.shutter }); const l = new Mesh(); l.revolve([[14, 0], [16, 14], [14, 30], [0, 38]], { sides: 10, kind: KIND.lamp }); m.put(l, [0, 0, 346]);
  });
  return list;
}

function lamp() {
  const m = new Mesh();
  m.tube([[0, 0, -40], [0, 0, 560]], [7, 4.5], { sides: 7, kind: KIND.beam }); m.tube([[0, 0, 555], [60, 0, 590], [110, 0, 585]], [4, 3.5, 3], { sides: 5, kind: KIND.beam }); m.box([88, -14, 570], [140, 14, 582], { kind: KIND.beam }); m.box([92, -11, 565], [136, 11, 570], { kind: KIND.lamp });
  return m;
}

function turbine() {
  const tower = new Mesh();
  tower.revolve([[260, -900], [240, 0], [150, 9000], [0, 9000]], { sides: 24, kind: KIND.white }); tower.revolve([[262, -100], [262, 900]], { sides: 24, kind: KIND.awning });
  tower.box([-520, -170, 9000], [330, 170, 9340], { kind: KIND.white });
  const rotor = new Mesh();
  rotor.append((() => { const h = new Mesh(); h.revolve([[150, 0], [140, 90], [80, 180], [0, 210]], { sides: 18, kind: KIND.white }); return h; })(), { place: (p) => [p[2], p[0], p[1]], turn: (n) => [n[2], n[0], n[1]] });
  for (let b = 0; b < 3; b++) {
    const a = (b * Math.PI * 2) / 3; const n = 14; const ring = [];
    for (let i = 0; i <= n; i++) { const t = i / n, q = lerp(90, 5400, t), c = t < 0.12 ? lerp(110, 230, t / 0.12) : lerp(230, 40, (t - 0.12) / 0.88), th = t < 0.1 ? 80 : lerp(48, 6, t), tw = lerp(0.35, 0.02, t); const R = []; for (let s = 0; s < 8; s++) { const g = (s / 8) * Math.PI * 2, u = Math.cos(g) * c, v = Math.sin(g) * th; const y = u * Math.cos(tw) - v * Math.sin(tw) - c * 0.2, x = 90 + u * Math.sin(tw) + v * Math.cos(tw); const nn = [Math.sin(g), Math.cos(g) * 0.3, 0]; const w = (p) => [p[0], p[1] * Math.cos(a) - p[2] * Math.sin(a), p[1] * Math.sin(a) + p[2] * Math.cos(a)]; R.push(rotor.vertex(w([x, y, q]), w(nn), [0, t], t > 0.9 ? KIND.shutter : KIND.white)); } ring.push(R); }
    for (let i = 0; i < n; i++) for (let s = 0; s < 8; s++) { const q = (s + 1) % 8; rotor.triangle(ring[i][s], ring[i][q], ring[i + 1][q]); rotor.triangle(ring[i][s], ring[i + 1][q], ring[i + 1][s]); }
  }
  return [tower, rotor];
}

export function harbor() {
  const [tower, rotor] = turbine();
  return [
    ['SM_LW_Quay', quay()], ['SM_LW_Pier', pier()], ['SM_LW_CraneBig', craneBig()], ['SM_LW_CraneSmall', craneSmall()],
    ['SM_LW_Containers_A', containers(3)], ['SM_LW_Containers_B', containers(8)], ['SM_LW_Containers_C', containers(21)],
    ['SM_LW_Warehouse', warehouse()], ['SM_LW_Tank', tank()], ['SM_LW_Silo', silo()],
    ['SM_LW_LighthouseA', lighthouse(2600, 330, 205, KIND.redwhite, KIND.shutter)], ['SM_LW_LighthouseB', lighthouse(1700, 300, 210, KIND.stone, KIND.dome)],
    ['SM_LW_Lamp', lamp()], ['SM_LW_TurbineTower', tower], ['SM_LW_TurbineRotor', rotor], ...boats(),
  ].map(([name, mesh]) => ({ name, mesh, material: 'Building' }));
}
