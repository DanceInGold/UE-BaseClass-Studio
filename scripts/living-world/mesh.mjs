/**
 * Kleiner Baukasten für Modelle der lebendigen Welt. Einheit cm, Achsen wie in Unreal: X vorn, Y rechts, Z oben.
 *
 * Kanäle je Ecke, in Unreal als UV0 bis UV2:
 *   uv0  Muster in Metern oder die Lage auf einem Blatt
 *   uv1  Art der Oberfläche (Zahl aus KIND) und Gewicht für Wind oder Bewegung (0 fest, 1 frei)
 *   uv2  Zufallszahl des Teils (0 bis 1) und Schattierung (0 dunkel im Inneren, 1 frei)
 */

/** Art der Oberfläche. Die Shader in plugin/BcsLivingWorld/Content/Python/bcs_living_world/hlsl kennen dieselben Zahlen. */
export const KIND = {
  // Natur
  bark: 0, leaf: 1, needle: 2, palm: 3, grass: 4, flower: 5, bamboo: 6, fruit: 7, rock: 8,
  // Gebäude und Hafen
  plaster: 0, brick: 1, stone: 2, planks: 3, beam: 4, glass: 5, trim: 6, tile: 7, slate: 8, metal: 9, concrete: 10,
  flat: 11, door: 12, glazed: 13, paper: 14, curtain: 15, steel: 16, container: 17, shutter: 18, awning: 19, base: 20,
  lamp: 21, white: 22, redwhite: 23, dome: 24, hull: 25, mixed: 26,
  // Tiere
  back: 0, belly: 1, dark: 2, beak: 3, eye: 4,
};

/** Feste Zufallsfolge: dieselbe Zahl gibt immer dasselbe Modell. */
export function random(seed) {
  let s = (seed * 2654435761) >>> 0 || 1;
  return () => {
    s ^= s << 13; s >>>= 0;
    s ^= s >>> 17;
    s ^= s << 5; s >>>= 0;
    return s / 4294967296;
  };
}

export const add = (a, b) => [a[0] + b[0], a[1] + b[1], a[2] + b[2]];
export const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
export const mul = (a, k) => [a[0] * k, a[1] * k, a[2] * k];
export const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
export const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
export const length = (a) => Math.hypot(a[0], a[1], a[2]);
export const norm = (a) => { const l = length(a) || 1; return [a[0] / l, a[1] / l, a[2] / l]; };
export const mix = (a, b, t) => a.map((v, i) => v + (b[i] - v) * t);
export const lerp = (a, b, t) => a + (b - a) * t;
export const clamp = (v, lo = 0, hi = 1) => Math.min(hi, Math.max(lo, v));
export const smooth = (a, b, v) => { const t = clamp((v - a) / (b - a)); return t * t * (3 - 2 * t); };
export const rotZ = (p, a) => { const c = Math.cos(a), s = Math.sin(a); return [p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]]; };
/** Dreht um eine beliebige Achse (Rodrigues). */
export const rotate = (p, axis, a) => {
  const c = Math.cos(a), s = Math.sin(a), k = dot(axis, p) * (1 - c), x = cross(axis, p);
  return [p[0] * c + x[0] * s + axis[0] * k, p[1] * c + x[1] * s + axis[1] * k, p[2] * c + x[2] * s + axis[2] * k];
};
/** Zwei Richtungen quer zu einer Achse. */
export const frame = (dir) => {
  const up = Math.abs(dir[2]) < 0.95 ? [0, 0, 1] : [1, 0, 0];
  const a = norm(cross(up, dir));
  return [a, cross(dir, a)];
};

export class Mesh {
  constructor() {
    this.positions = [];
    this.normals = [];
    this.uv0 = [];
    this.uv1 = [];
    this.uv2 = [];
    this.indices = [];
    /** Je Dreieck der Name des Teils, leer für alles ohne eigenen Namen. Steht nur in Bausätzen, nicht in models.bin. */
    this.parts = [];
    this.part = '';
  }
  get vertexCount() { return this.positions.length / 3; }
  get triangleCount() { return this.indices.length / 3; }

  /** Was `make` baut, bekommt im Gebäude-Studio ein eigenes Material und heißt dort `part`. Innen zählt mehr als außen. */
  as(part, make) {
    const before = this.part;
    this.part = part;
    make();
    this.part = before;
  }

  vertex(p, n, uv = [0, 0], kind = 0, weight = 0, rand = 0, shade = 1) {
    this.positions.push(p[0], p[1], p[2]);
    const m = norm(n);
    this.normals.push(m[0], m[1], m[2]);
    this.uv0.push(uv[0], uv[1]);
    this.uv1.push(kind, weight);
    this.uv2.push(rand, shade);
    return this.vertexCount - 1;
  }

  /** Dreht die Reihenfolge so, dass die Vorderseite zur Normalen zeigt. Unreal zählt gegen den Uhrzeiger, linkshändig. */
  triangle(a, b, c) {
    const P = (i) => [this.positions[i * 3], this.positions[i * 3 + 1], this.positions[i * 3 + 2]];
    const N = (i) => [this.normals[i * 3], this.normals[i * 3 + 1], this.normals[i * 3 + 2]];
    const face = cross(sub(P(b), P(a)), sub(P(c), P(a)));
    if (length(face) < 1e-6) return;
    const facing = dot(face, add(add(N(a), N(b)), N(c)));
    if (facing > 0) this.indices.push(a, c, b);
    else this.indices.push(a, b, c);
    this.parts.push(this.part);
  }

  /** Ebenes Viereck, Ecken reihum. uv: vier Paare oder leer (dann in Metern aus der Lage). */
  quad(p, { kind = 0, weight = 0, rand = 0, shade = 1, uv, normal, offset = [0, 0] } = {}) {
    const n = normal ?? norm(cross(sub(p[1], p[0]), sub(p[3], p[0])));
    const u = norm(sub(p[1], p[0]));
    const v = norm(sub(p[3], p[0]));
    const at = p.map((q, i) => {
      const d = sub(q, p[0]);
      const t = uv ? uv[i] : [dot(d, u) / 100 + offset[0], dot(d, v) / 100 + offset[1]];
      return this.vertex(q, n, t, kind, Array.isArray(weight) ? weight[i] : weight, rand, Array.isArray(shade) ? shade[i] : shade);
    });
    this.triangle(at[0], at[1], at[2]);
    this.triangle(at[0], at[2], at[3]);
  }

  /** Quader von lo bis hi. skip: Seiten weglassen (-x +x -y +y -z +z). Muster laufen in Metern, V ist auf Wänden die Höhe. */
  box(lo, hi, { kind = 0, rand = 0, shade = 1, skip = '', topKind } = {}) {
    const [x0, y0, z0] = lo, [x1, y1, z1] = hi;
    const m = (v) => v / 100;
    const o = { kind, rand, shade };
    if (!skip.includes('-x')) this.quad([[x0, y0, z0], [x0, y1, z0], [x0, y1, z1], [x0, y0, z1]], { ...o, normal: [-1, 0, 0], uv: [[m(y0), m(z0)], [m(y1), m(z0)], [m(y1), m(z1)], [m(y0), m(z1)]] });
    if (!skip.includes('+x')) this.quad([[x1, y0, z0], [x1, y1, z0], [x1, y1, z1], [x1, y0, z1]], { ...o, normal: [1, 0, 0], uv: [[m(y0), m(z0)], [m(y1), m(z0)], [m(y1), m(z1)], [m(y0), m(z1)]] });
    if (!skip.includes('-y')) this.quad([[x0, y0, z0], [x1, y0, z0], [x1, y0, z1], [x0, y0, z1]], { ...o, normal: [0, -1, 0], uv: [[m(x0), m(z0)], [m(x1), m(z0)], [m(x1), m(z1)], [m(x0), m(z1)]] });
    if (!skip.includes('+y')) this.quad([[x0, y1, z0], [x1, y1, z0], [x1, y1, z1], [x0, y1, z1]], { ...o, normal: [0, 1, 0], uv: [[m(x0), m(z0)], [m(x1), m(z0)], [m(x1), m(z1)], [m(x0), m(z1)]] });
    if (!skip.includes('-z')) this.quad([[x0, y0, z0], [x1, y0, z0], [x1, y1, z0], [x0, y1, z0]], { ...o, normal: [0, 0, -1], uv: [[m(x0), m(y0)], [m(x1), m(y0)], [m(x1), m(y1)], [m(x0), m(y1)]] });
    if (!skip.includes('+z')) this.quad([[x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]], { ...o, kind: topKind ?? kind, normal: [0, 0, 1], uv: [[m(x0), m(y0)], [m(x1), m(y0)], [m(x1), m(y1)], [m(x0), m(y1)]] });
  }

  /** Rohr entlang von Punkten mit Radien. weights: Windgewicht je Punkt. */
  tube(points, radii, { sides = 6, kind = 0, weights, rand = 0, shades, cap = false, squash = 1 } = {}) {
    const rings = [];
    let along = 0;
    let previous;
    for (let i = 0; i < points.length; i++) {
      const dir = norm(sub(points[Math.min(i + 1, points.length - 1)], points[Math.max(i - 1, 0)]));
      let [a, b] = frame(dir);
      if (previous) {
        // Ohne Verdrehen von Ring zu Ring
        a = norm(sub(previous, mul(dir, dot(previous, dir))));
        b = cross(dir, a);
      }
      previous = a;
      if (i > 0) along += length(sub(points[i], points[i - 1]));
      const ring = [];
      for (let s = 0; s <= sides; s++) {
        const t = (s / sides) * Math.PI * 2;
        const n = add(mul(a, Math.cos(t)), mul(b, Math.sin(t) * squash));
        ring.push(this.vertex(add(points[i], mul(n, radii[i])), n, [(s / sides) * radii[0] * 6.28 / 100, along / 100], kind, weights?.[i] ?? 0, rand, shades?.[i] ?? 1));
      }
      rings.push(ring);
    }
    for (let i = 0; i + 1 < rings.length; i++) {
      for (let s = 0; s < sides; s++) {
        this.triangle(rings[i][s], rings[i][s + 1], rings[i + 1][s + 1]);
        this.triangle(rings[i][s], rings[i + 1][s + 1], rings[i + 1][s]);
      }
    }
    if (cap) {
      const last = points.length - 1;
      const dir = norm(sub(points[last], points[last - 1]));
      const center = this.vertex(points[last], dir, [0, 0], kind, weights?.[last] ?? 0, rand, 1);
      const rim = rings[last].map((v) => this.vertex(this.positions.slice(v * 3, v * 3 + 3), dir, [0, 0], kind, weights?.[last] ?? 0, rand, 1));
      for (let s = 0; s < sides; s++) this.triangle(center, rim[s], rim[s + 1]);
    }
  }

  /** Drehkörper um Z. profile: Paare aus Radius und Höhe von unten nach oben. */
  revolve(profile, { sides = 16, kind = 0, kinds, center = [0, 0, 0], rand = 0, smoothNormals = true, scaleY = 1 } = {}) {
    let v = 0;
    for (let i = 0; i + 1 < profile.length; i++) {
      const [r0, z0] = profile[i], [r1, z1] = profile[i + 1];
      const slope = Math.hypot(r1 - r0, z1 - z0) || 1;
      const nz = (r0 - r1) / slope, nr = (z1 - z0) / slope;
      const part = [];
      for (let s = 0; s <= sides; s++) {
        const t = ((s + (smoothNormals ? 0 : 0)) / sides) * Math.PI * 2;
        const c = Math.cos(t), q = Math.sin(t);
        const n = [c * nr, q * nr, nz];
        const u = (s / sides) * Math.max(r0, r1) * 6.283 / 100;
        part.push([
          this.vertex(add(center, [c * r0, q * r0 * scaleY, z0]), n, [u, v / 100], kinds?.[i] ?? kind, 0, rand, 1),
          this.vertex(add(center, [c * r1, q * r1 * scaleY, z1]), n, [u, (v + slope) / 100], kinds?.[i] ?? kind, 0, rand, 1),
        ]);
      }
      for (let s = 0; s < sides; s++) {
        this.triangle(part[s][0], part[s + 1][0], part[s + 1][1]);
        this.triangle(part[s][0], part[s + 1][1], part[s][1]);
      }
      v += slope;
    }
  }

  /** Fügt ein anderes Modell ein. place: Funktion für Punkte, turn: Funktion für Normalen. */
  append(other, { place = (p) => p, turn = (n) => n, rand, weightScale = 1, shadeScale = 1 } = {}) {
    const first = this.vertexCount;
    for (let i = 0; i < other.vertexCount; i++) {
      const p = place(other.positions.slice(i * 3, i * 3 + 3));
      const n = norm(turn(other.normals.slice(i * 3, i * 3 + 3)));
      this.positions.push(...p);
      this.normals.push(...n);
      this.uv0.push(other.uv0[i * 2], other.uv0[i * 2 + 1]);
      this.uv1.push(other.uv1[i * 2], other.uv1[i * 2 + 1] * weightScale);
      this.uv2.push(rand ?? other.uv2[i * 2], other.uv2[i * 2 + 1] * shadeScale);
    }
    for (let i = 0; i < other.indices.length; i += 3) {
      this.as(other.parts[i / 3] || this.part, () => this.triangle(other.indices[i] + first, other.indices[i + 1] + first, other.indices[i + 2] + first));
    }
    return this;
  }

  /** Verschoben, um Z gedreht und skaliert einfügen. */
  put(other, at = [0, 0, 0], turnZ = 0, scale = 1, extra = {}) {
    const s = Array.isArray(scale) ? scale : [scale, scale, scale];
    return this.append(other, {
      place: (p) => add(rotZ([p[0] * s[0], p[1] * s[1], p[2] * s[2]], turnZ), at),
      turn: (n) => rotZ([n[0] / s[0], n[1] / s[1], n[2] / s[2]], turnZ),
      ...extra,
    });
  }

  bounds() {
    const lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
    for (let i = 0; i < this.positions.length; i += 3) for (let k = 0; k < 3; k++) {
      lo[k] = Math.min(lo[k], this.positions[i + k]);
      hi[k] = Math.max(hi[k], this.positions[i + k]);
    }
    return { lo, hi };
  }
}

/**
 * Schreibt alle Modelle in eine Datei. Zahlen in Little Endian:
 * "BCSLW001", Länge der Beschreibung (uint32), Beschreibung (JSON), dann je Modell Ecken und Dreiecke am Stück.
 * Ecke: Ort, Normale, uv0, uv1, uv2 (12 × float32).
 */
export function writeMeshes(meshes) {
  const entries = [];
  const parts = [];
  let offset = 0;
  for (const { name, mesh, material, nanite = true, flags = {} } of meshes) {
    const count = mesh.vertexCount;
    const vertices = new Float32Array(count * 12);
    for (let i = 0; i < count; i++) {
      vertices.set(mesh.positions.slice(i * 3, i * 3 + 3), i * 12);
      vertices.set(mesh.normals.slice(i * 3, i * 3 + 3), i * 12 + 3);
      vertices.set(mesh.uv0.slice(i * 2, i * 2 + 2), i * 12 + 6);
      vertices.set(mesh.uv1.slice(i * 2, i * 2 + 2), i * 12 + 8);
      vertices.set(mesh.uv2.slice(i * 2, i * 2 + 2), i * 12 + 10);
    }
    for (const v of vertices) if (!Number.isFinite(v)) throw new Error(`${name}: ungültige Zahl in den Ecken`);
    const indices = Uint32Array.from(mesh.indices);
    entries.push({ name, material, nanite, vertices: count, triangles: indices.length / 3, offset, ...flags });
    parts.push(Buffer.from(vertices.buffer), Buffer.from(indices.buffer));
    offset += vertices.byteLength + indices.byteLength;
  }
  const json = Buffer.from(JSON.stringify({ version: 1, meshes: entries }), 'utf8');
  const head = Buffer.alloc(12);
  head.write('BCSLW001', 0, 'latin1');
  head.writeUInt32LE(json.length, 8);
  return Buffer.concat([head, json, ...parts]);
}
