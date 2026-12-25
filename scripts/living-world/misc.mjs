/** Hilfsmodelle: Meeresgitter, Himmelskuppel, Regen, Gischt, Blitz und Lichtkegel des Leuchtturms. */
import { Mesh, random, add, mul, norm } from './mesh.mjs';

const SEGMENTS = 64;
/** Ein Achtel des Gitters. Innen gleichmäßig, außen wachsen die Ringe mit dem Abstand, so bleibt jede Masche auf dem Bild etwa gleich groß. */
export const OCEAN = { inner: 2600, step: 32, radius: 40000000, segments: SEGMENTS * 8 };

function oceanSector() {
  const m = new Mesh();
  const rings = [0];
  while (rings.at(-1) < OCEAN.inner) rings.push(rings.at(-1) + OCEAN.step);
  const grow = 1 + (Math.PI * 2) / OCEAN.segments;
  while (rings.at(-1) < OCEAN.radius) rings.push(rings.at(-1) * grow);
  const up = [0, 0, 1];
  const rows = rings.map((r) => Array.from({ length: SEGMENTS + 1 }, (_, s) => {
    const a = ((s / SEGMENTS) * Math.PI) / 4;
    return m.vertex([Math.cos(a) * r, Math.sin(a) * r, 0], up, [r / 100, s / SEGMENTS]);
  }));
  for (let i = 0; i + 1 < rows.length; i++) {
    for (let s = 0; s < SEGMENTS; s++) {
      if (i > 0) m.triangle(rows[i][s], rows[i][s + 1], rows[i + 1][s + 1]);
      m.triangle(rows[i][s], rows[i + 1][s + 1], rows[i + 1][s]);
    }
  }
  return m;
}

function skyDome() {
  const m = new Mesh();
  const rows = [];
  for (let i = 0; i <= 32; i++) {
    const e = (i / 32) * Math.PI - Math.PI / 2;
    rows.push(Array.from({ length: 65 }, (_, s) => {
      const a = (s / 64) * Math.PI * 2;
      const n = [Math.cos(e) * Math.cos(a), Math.cos(e) * Math.sin(a), Math.sin(e)];
      return m.vertex(mul(n, 100), mul(n, -1), [s / 64, i / 32]);
    }));
  }
  for (let i = 0; i < 32; i++) for (let s = 0; s < 64; s++) {
    m.triangle(rows[i][s], rows[i][s + 1], rows[i + 1][s + 1]);
    m.triangle(rows[i][s], rows[i + 1][s + 1], rows[i + 1][s]);
  }
  return m;
}

/** Tropfen: Ort im Kasten in uv1 und uv2.x (0 bis 1), Ecke in uv0, Zufall in uv2.y. Das Material stellt sie um die Kamera. */
function rain(count, seed) {
  const r = random(seed);
  const m = new Mesh();
  for (let i = 0; i < count; i++) {
    const p = [r(), r(), r()], k = r();
    const at = mul(add(p, [-0.5, -0.5, -0.5]), 2000);
    const v = [[-1, 0], [1, 0], [1, 1], [-1, 1]].map(([x, y]) => {
      const id = m.vertex([at[0], at[1] + x * 1.2, at[2] + y * 30], [1, 0, 0], [x * 0.5 + 0.5, y], p[0], p[1], p[2], k);
      return id;
    });
    m.triangle(v[0], v[1], v[2]);
    m.triangle(v[0], v[2], v[3]);
  }
  return m;
}

/** Drei gekreuzte Flächen für Gischt und Blas. */
function splash() {
  const m = new Mesh();
  for (let i = 0; i < 3; i++) {
    const a = (i / 3) * Math.PI, c = Math.cos(a) * 50, s = Math.sin(a) * 50;
    m.quad([[-c, -s, 0], [c, s, 0], [c, s, 100], [-c, -s, 100]], { uv: [[0, 0], [1, 0], [1, 1], [0, 1]], normal: [0, 0, 1], rand: i / 3 });
  }
  return m;
}

function bolt(seed) {
  const r = random(seed);
  const m = new Mesh();
  const walk = (from, to, width, depth) => {
    const n = depth ? 9 : 26;
    const points = [from];
    for (let i = 1; i <= n; i++) {
      const t = i / n;
      const wild = (depth ? 3500 : 6500) * (1 - t * 0.5);
      points.push([from[0] + (to[0] - from[0]) * t + (r() - 0.5) * wild, from[1] + (to[1] - from[1]) * t + (r() - 0.5) * wild, from[2] + (to[2] - from[2]) * t]);
    }
    if (!depth) points[n] = to;
    m.tube(points, points.map((_, i) => width * (depth ? 1 - (i / n) * 0.8 : 1)), { sides: 4, weights: points.map(() => (depth ? 0.35 : 1)) });
    if (depth < 2) for (let i = 3; i < n - 2; i++) if (r() < (depth ? 0.25 : 0.34)) {
      const p = points[i], a = r() * 6.283, l = (depth ? 9000 : 22000) * (0.4 + r() * 0.6);
      walk(p, add(p, [Math.cos(a) * l, Math.sin(a) * l, -l * (0.5 + r() * 0.5)]), width * 0.45, depth + 1);
    }
  };
  walk([0, 0, 150000], [0, 0, 0], 220, 0);
  return m;
}

/** Lichtkegel nach +X, uv0.x läuft von der Lampe nach außen. */
function beam() {
  const m = new Mesh();
  const n = 24, long = 120000;
  const rows = [];
  for (let i = 0; i <= n; i++) {
    const t = (i / n) ** 1.6;
    rows.push(Array.from({ length: 13 }, (_, s) => {
      const a = (s / 12) * Math.PI * 2, w = 60 + t * 5200;
      const o = [0, Math.cos(a), Math.sin(a)];
      return m.vertex([t * long, o[1] * w, o[2] * w * 0.7], norm(o), [t, s / 12]);
    }));
  }
  for (let i = 0; i < n; i++) for (let s = 0; s < 12; s++) {
    m.triangle(rows[i][s], rows[i][s + 1], rows[i + 1][s + 1]);
    m.triangle(rows[i][s], rows[i + 1][s + 1], rows[i + 1][s]);
  }
  return m;
}

export function misc() {
  const plain = { nanite: false };
  return [
    ['SM_LW_Ocean', oceanSector(), 'Ocean'],
    ['SM_LW_Sky', skyDome(), 'Sky'],
    ['SM_LW_Rain', rain(9000, 5), 'Rain'],
    ['SM_LW_Splash', splash(), 'Splash'],
    ['SM_LW_Bolt_A', bolt(4), 'Bolt'],
    ['SM_LW_Bolt_B', bolt(11), 'Bolt'],
    ['SM_LW_Beam', beam(), 'Beam'],
  ].map(([name, mesh, material]) => ({ name, mesh, material, ...plain, flags: { nanite: false } }));
}
