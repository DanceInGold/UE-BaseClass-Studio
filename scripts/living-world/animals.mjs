/**
 * Vögel, Delfine und Wale. Blickrichtung +X. Bewegt wird im Material (hlsl/animal_wpo.hlsl):
 *   uv1.y  Vogel: Lage auf dem Flügel, -1 linke Spitze, 0 Körper, 1 rechte Spitze. Wal, Delfin: Lage längs, 0 Nase, 1 Fluke
 *   uv2.x  Vogel 0, Wal und Delfin 1
 */
import { KIND, Mesh, add, sub, mul, norm, cross, lerp, clamp, smooth } from './mesh.mjs';

/** Körper aus Ringen: [x, Breite, Höhe, Mitte Z]. Farbe unten hell. */
function body(m, rings, { sides = 14, belly = -0.25, whale = 1, long, x0, top = KIND.back, bottom = KIND.belly, power = 1 } = {}) {
  const at = (r, a) => [r[0], Math.sign(Math.cos(a)) * Math.pow(Math.abs(Math.cos(a)), power) * r[1], r[3] + Math.sign(Math.sin(a)) * Math.pow(Math.abs(Math.sin(a)), power) * r[2]];
  const rows = [];
  for (let i = 0; i < rings.length; i++) {
    const row = [];
    const before = rings[Math.max(0, i - 1)], after = rings[Math.min(rings.length - 1, i + 1)];
    for (let s = 0; s <= sides; s++) {
      const a = (s / sides) * Math.PI * 2 - Math.PI / 2;
      const p = at(rings[i], a);
      const along = sub(at(after, a), at(before, a));
      const round = sub(at(rings[i], a + 0.05), at(rings[i], a - 0.05));
      let n = cross(round, along);
      if (n[1] * Math.cos(a) + n[2] * Math.sin(a) < 0) n = mul(n, -1);
      if (Math.hypot(...n) < 1e-6) n = [i === 0 ? 1 : -1, 0, 0];
      const part = whale ? clamp((x0 - p[0]) / long) : 0;
      // Bauch und Rücken in einem Wert, damit der Übergang weich ist: V der ersten UV
      row.push(m.vertex(p, n, [s / sides, Math.sin(a)], Math.sin(a) < belly ? bottom : top, part, whale));
    }
    rows.push(row);
  }
  for (let i = 0; i + 1 < rows.length; i++) for (let s = 0; s < sides; s++) { m.triangle(rows[i][s], rows[i][s + 1], rows[i + 1][s + 1]); m.triangle(rows[i][s], rows[i + 1][s + 1], rows[i + 1][s]); }
}

/** Flosse oder Flügel: Profil aus Vorder- und Hinterkante, thick: Dicke in der Mitte. */
function fin(m, line, { thick = 3, kind = KIND.back, under, weight, rand = 1 } = {}) {
  for (let i = 0; i + 1 < line.length; i++) {
    const [a0, b0] = line[i], [a1, b1] = line[i + 1];
    const n = norm(cross(sub(b0, a0), sub(a1, a0)));
    for (const s of [1, -1]) {
      const k = s * n[2] < -0.2 && under !== undefined ? under : kind;
      const mid0 = add(mul(add(a0, b0), 0.5), mul(n, (s * thick * (line.length - 1 - i)) / line.length));
      const mid1 = add(mul(add(a1, b1), 0.5), mul(n, (s * thick * (line.length - 2 - i)) / line.length));
      const w = (p) => (weight ? weight(p) : 0);
      const v = (p, t) => m.vertex(p, mul(n, s), [t, i / line.length], k, w(p), rand);
      const A = v(a0, 0), M = v(mid0, 0.5), B = v(b0, 1), C = v(a1, 0), N = v(mid1, 0.5), D = v(b1, 1);
      m.triangle(A, M, N); m.triangle(A, N, C); m.triangle(M, B, D); m.triangle(M, D, N);
    }
  }
}

function bird({ span = 135, long = 60, wing = [[0, 17], [0.35, 19], [0.62, 14], [0.85, 8], [1, 1.5]], sweep = [4, 7, 1, -9, -19], tail = 13, fork = 0, tip = 0.78, body: size = 1, back = KIND.back, neck = 0 }) {
  const m = new Mesh();
  const L = long;
  body(m, [[L * 0.52, 0.5, 0.5, 2], [L * 0.47, 2.4 * size, 2.4 * size, 2.2], [L * 0.4, 4 * size, 4 * size, 2.6], [L * 0.3 + neck, 3.6 * size, 3.7 * size, 2], [L * 0.17, 6 * size, 5.6 * size, 0.4], [0, 7.4 * size, 6.8 * size, 0], [-L * 0.17, 6.2 * size, 5.2 * size, 0.8], [-L * 0.32, 3.6 * size, 2.8 * size, 1.6], [-L * 0.42, 1.5, 1, 2]], { sides: 10, whale: 0, top: back });
  m.tube([[L * 0.5, 0, 2.2], [L * 0.57, 0, 1.8], [L * 0.62, 0, 0.4]], [1.5, 1.2, 0.3], { sides: 5, kind: KIND.beak });
  for (const y of [-2.6, 2.6]) { const e = new Mesh(); e.revolve([[0, -0.7], [0.7, 0], [0, 0.7]], { sides: 5, kind: KIND.eye }); m.put(e, [L * 0.43, y * size, 3.6]); }
  // Schwanz
  fin(m, [[[-L * 0.36, 0, 1.8], [-L * 0.4, 0, 1.8]], [[-L * 0.38, 0, 1.8], [-L * 0.4 - tail + fork, 0, 1.6]]], { thick: 0.6, rand: 0 });
  for (const s of [1, -1]) {
    fin(m, [[[-L * 0.36, 0, 1.8], [-L * 0.4 - tail + fork, 0, 1.6]], [[-L * 0.37, s * 4, 1.8], [-L * 0.4 - tail - fork, s * tail * 0.55, 1.4]]], { thick: 0.5, kind: KIND.belly, rand: 0 });
    const half = span / 2;
    const n = 12;
    const read = (list, t) => { const f = t * (list.length - 1), i = Math.min(list.length - 2, Math.floor(f)); return Array.isArray(list[0]) ? null : lerp(list[i], list[i + 1], f - i); };
    const chord = (t) => { for (let i = 0; i + 1 < wing.length; i++) if (t <= wing[i + 1][0]) return lerp(wing[i][1], wing[i + 1][1], (t - wing[i][0]) / (wing[i + 1][0] - wing[i][0])); return wing.at(-1)[1]; };
    const line = Array.from({ length: n + 1 }, (_, i) => { const t = i / n, c = chord(t), x = read(sweep, t), z = 3 + Math.sin(t * 2.4) * 5; return [[x + c * 0.4, s * (4 + t * (half - 4)), z], [x - c * 0.6, s * (4 + t * (half - 4)), z - 1.2]]; });
    const cut = Math.round(n * tip);
    const weight = (p) => clamp(Math.abs(p[1]) / half) * s;
    fin(m, line.slice(0, cut + 1), { thick: 1.6, kind: back, under: KIND.belly, weight, rand: 0 });
    fin(m, line.slice(cut), { thick: 0.5, kind: KIND.dark, under: KIND.dark, weight, rand: 0 });
  }
  return m;
}

function dolphin(scale = 1) {
  const m = new Mesh();
  const L = 260, x0 = 130;
  const rings = [[130, 0.8, 0.8, -7], [126, 3.2, 2.4, -7], [112, 4.6, 3.6, -6.4], [100, 6.4, 5.4, -5], [94, 11, 11, -1.5], [82, 16, 16.5, 0], [62, 21, 22, 0], [35, 24.5, 26, 0], [5, 25, 27, 0], [-25, 21.5, 23.5, 0.5], [-55, 15, 17.5, 1.5], [-80, 9, 12, 2.5], [-100, 4.6, 8, 3], [-114, 2.4, 4.6, 3], [-122, 1.4, 2, 3]];
  body(m, rings, { long: L, x0, belly: -0.35 });
  const w = (p) => clamp((x0 - p[0]) / L);
  fin(m, [[[12, 0, 24], [-26, 0, 24]], [[-2, 0, 36], [-28, 0, 35]], [[-17, 0, 47], [-32, 0, 46]], [[-31, 0, 55], [-36, 0, 54]]], { thick: 2.6, weight: w });
  for (const s of [1, -1]) {
    fin(m, [[[62, s * 15, -14], [38, s * 17, -15]], [[50, s * 28, -23], [32, s * 28, -23]], [[33, s * 40, -31], [22, s * 38, -30]], [[16, s * 48, -36], [13, s * 47, -36]]], { thick: 2.2, weight: w });
    fin(m, [[[-106, 0, 3], [-122, 0, 3]], [[-114, s * 14, 3], [-128, s * 12, 3]], [[-125, s * 27, 3], [-134, s * 24, 3]], [[-138, s * 34, 3], [-139, s * 33, 3]]], { thick: 1.8, weight: w });
    const e = new Mesh(); e.revolve([[0, -1.3], [1.4, 0], [0, 1.3]], { sides: 6, kind: KIND.eye }); m.put(e, [86, s * 15.2, -2.5], 0, 1, {});
  }
  return m;
}

function whale() {
  // Buckelwal, 14 m, lange Brustflossen
  const m = new Mesh();
  const x0 = 700, L = 1400;
  const rings = [[700, 6, 4, -18], [688, 40, 20, -18], [640, 78, 48, -20], [560, 112, 84, -20], [460, 138, 118, -14], [340, 154, 145, -4], [200, 158, 155, 0], [60, 148, 146, 2], [-90, 122, 122, 8], [-230, 90, 94, 14], [-360, 58, 68, 20], [-470, 34, 48, 24], [-560, 18, 32, 26], [-620, 10, 16, 26], [-650, 5, 7, 26]];
  body(m, rings, { long: L, x0, sides: 22, belly: -0.3 });
  const w = (p) => clamp((x0 - p[0]) / L);
  fin(m, [[[-90, 0, 118], [-230, 0, 98]], [[-150, 0, 142], [-236, 0, 128]], [[-212, 0, 156], [-244, 0, 148]]], { thick: 12, weight: w });
  for (const s of [1, -1]) {
    fin(m, [[[430, s * 118, -62], [320, s * 128, -66]], [[395, s * 220, -98], [285, s * 215, -98]], [[330, s * 325, -128], [238, s * 312, -124]], [[250, s * 410, -146], [185, s * 396, -142]], [[165, s * 462, -152], [150, s * 455, -152]]], { thick: 13, kind: KIND.back, under: KIND.belly, weight: w });
    fin(m, [[[-590, 0, 26], [-668, 0, 26]], [[-606, s * 70, 26], [-690, s * 62, 26]], [[-640, s * 145, 26], [-706, s * 130, 26]], [[-690, s * 205, 26], [-728, s * 190, 26]], [[-748, s * 235, 26], [-752, s * 231, 26]]], { thick: 9, kind: KIND.back, under: KIND.belly, weight: w });
    const e = new Mesh(); e.revolve([[0, -6], [6, 0], [0, 6]], { sides: 8, kind: KIND.eye }); m.put(e, [520, s * 124, -34]);
  }
  for (let i = 0; i < 9; i++) for (const s of [1, -1]) { const k = new Mesh(); k.revolve([[8, -3], [6, 4], [0, 6]], { sides: 7, kind: KIND.back }); m.put(k, [640 - i * 22, s * (16 + (i % 3) * 22), 26 + i * 6.4 - (i % 3) * 6], 0, 1, { rand: 1 }); }
  return m;
}

export function animals() {
  return [
    ['SM_LW_Gull', bird({})],
    ['SM_LW_Tern', bird({ span: 92, long: 38, wing: [[0, 10], [0.4, 10], [0.7, 6], [1, 1]], sweep: [3, 6, 0, -9, -17], fork: 6, size: 0.65, body: 0.62, tip: 0.86 })],
    ['SM_LW_Albatross', bird({ span: 320, long: 110, wing: [[0, 24], [0.3, 22], [0.7, 17], [0.9, 10], [1, 2]], sweep: [6, 10, 8, -2, -16], body: 1.75, tip: 0.5 })],
    ['SM_LW_Frigatebird', bird({ span: 225, long: 95, wing: [[0, 22], [0.35, 27], [0.65, 18], [0.85, 9], [1, 1.5]], sweep: [2, 18, 8, -16, -40], tail: 34, fork: 13, body: 1.05, tip: 0.02, back: KIND.dark })],
    ['SM_LW_Dolphin', dolphin()],
    ['SM_LW_Whale', whale()],
  ].map(([name, mesh]) => ({ name, mesh, material: 'Animal', flags: { nanite: false } }));
}
