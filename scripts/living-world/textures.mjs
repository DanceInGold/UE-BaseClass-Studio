/**
 * Texturen der lebendigen Welt, alle berechnet: Wolkenrauschen (Volumen), Wetterkarte, bewegte kleine Wellen (Volumen, die
 * dritte Achse ist die Zeit), Schaum und Sternkarte. Vier Kanäle mit 8 Bit, alle kacheln.
 */
import { random, clamp, lerp } from './mesh.mjs';

const fade = (t) => t * t * t * (t * (t * 6 - 15) + 10);

/** Kachelndes Gradientenrauschen, period Zellen je Achse. Ergebnis etwa -1 bis 1. */
function perlin(period, seed) {
  const r = random(seed);
  const n = period * period * period;
  const g = new Float32Array(n * 3);
  for (let i = 0; i < n; i++) {
    const z = r() * 2 - 1, a = r() * Math.PI * 2, q = Math.sqrt(1 - z * z);
    g[i * 3] = Math.cos(a) * q; g[i * 3 + 1] = Math.sin(a) * q; g[i * 3 + 2] = z;
  }
  const at = (x, y, z, fx, fy, fz) => {
    const i = (((z % period) * period + (y % period)) * period + (x % period)) * 3;
    return g[i] * fx + g[i + 1] * fy + g[i + 2] * fz;
  };
  return (u, v, w) => {
    const x = u * period, y = v * period, z = w * period;
    const X = Math.floor(x), Y = Math.floor(y), Z = Math.floor(z);
    const a = x - X, b = y - Y, c = z - Z;
    const fa = fade(a), fb = fade(b), fc = fade(c);
    const x00 = at(X, Y, Z, a, b, c), x10 = at(X + 1, Y, Z, a - 1, b, c), x01 = at(X, Y + 1, Z, a, b - 1, c), x11 = at(X + 1, Y + 1, Z, a - 1, b - 1, c);
    const y00 = at(X, Y, Z + 1, a, b, c - 1), y10 = at(X + 1, Y, Z + 1, a - 1, b, c - 1), y01 = at(X, Y + 1, Z + 1, a, b - 1, c - 1), y11 = at(X + 1, Y + 1, Z + 1, a - 1, b - 1, c - 1);
    const p = x00 + (x10 - x00) * fa, q = x01 + (x11 - x01) * fa, s = y00 + (y10 - y00) * fa, t = y01 + (y11 - y01) * fa;
    const lo = p + (q - p) * fb, hi = s + (t - s) * fb;
    return (lo + (hi - lo) * fc) * 1.5;
  };
}

/** Kachelndes Zellrauschen: 1 in der Mitte einer Zelle, 0 am Rand. */
function worley(period, seed) {
  const r = random(seed);
  const n = period * period * period;
  const p = new Float32Array(n * 3);
  for (let i = 0; i < n * 3; i++) p[i] = r();
  return (u, v, w) => {
    const x = u * period, y = v * period, z = w * period;
    const X = Math.floor(x), Y = Math.floor(y), Z = Math.floor(z);
    let best = 9;
    for (let k = -1; k <= 1; k++) {
      const cz = ((Z + k + period) % period) * period;
      for (let j = -1; j <= 1; j++) {
        const cy = (cz + ((Y + j + period) % period)) * period;
        for (let i = -1; i <= 1; i++) {
          const q = (cy + ((X + i + period) % period)) * 3;
          const dx = X + i + p[q] - x, dy = Y + j + p[q + 1] - y, dz = Z + k + p[q + 2] - z;
          const d = dx * dx + dy * dy + dz * dz;
          if (d < best) best = d;
        }
      }
    }
    return 1 - Math.min(1, Math.sqrt(best));
  };
}

const byte = (v) => Math.round(clamp(v) * 255);
const remap = (v, a, b, c, d) => c + ((v - a) / (b - a)) * (d - c);

/** R Perlin-Worley, G B A Zellen in drei Größen. */
function cloudShape(size = 128) {
  const data = new Uint8Array(size ** 3 * 4);
  const p = [perlin(4, 11), perlin(8, 12), perlin(16, 13), perlin(32, 14)];
  const w = [worley(4, 21), worley(8, 22), worley(16, 23), worley(28, 24)];
  let i = 0;
  for (let z = 0; z < size; z++) for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    const u = x / size, v = y / size, t = z / size;
    const a = w[0](u, v, t), b = w[1](u, v, t), c = w[2](u, v, t), d = w[3](u, v, t);
    const noise = (p[0](u, v, t) * 0.53 + p[1](u, v, t) * 0.27 + p[2](u, v, t) * 0.13 + p[3](u, v, t) * 0.07) * 0.9 + 0.5;
    const cells = a * 0.625 + b * 0.25 + c * 0.125;
    const value = clamp(remap(clamp(noise), 0, 1, cells, 1));
    // Reihenfolge B G R A
    data[i++] = byte(b * 0.625 + c * 0.25 + d * 0.125);
    data[i++] = byte(cells);
    data[i++] = byte(value);
    data[i++] = byte(c * 0.7 + d * 0.3);
  }
  return data;
}

/** Feine Zellen für ausgefranste Ränder. */
function cloudDetail(size = 32) {
  const data = new Uint8Array(size ** 3 * 4);
  const w = [worley(2, 31), worley(4, 32), worley(8, 33), worley(12, 34)];
  let i = 0;
  for (let z = 0; z < size; z++) for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    const q = w.map((f) => f(x / size, y / size, z / size));
    data[i++] = byte(q[2]); data[i++] = byte(q[1]); data[i++] = byte(q[1] * 0.6 + q[2] * 0.27 + q[3] * 0.13); data[i++] = byte(q[0] * 0.6 + q[1] * 0.4);
  }
  return data;
}

/** R Bewölkung, G Wolkenart, B Schichten und Streifen, A großes Rauschen. */
function weatherMap(size = 512) {
  const data = new Uint8Array(size * size * 4);
  const p = [3, 6, 12, 24, 48, 96].map((n, k) => perlin(n, 41 + k));
  const q = [2, 5, 11, 23].map((n, k) => perlin(n, 51 + k));
  const w = [worley(7, 61), worley(15, 62), worley(33, 63)];
  const s = [4, 9, 20, 44].map((n, k) => perlin(n, 71 + k));
  const sum = (list, u, v, t) => list.reduce((r, f, k) => r + f(u, v, t) * 0.5 ** k, 0) / 1.6;
  let i = 0;
  for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    const u = x / size, v = y / size;
    const wide = clamp(sum(p, u, v, 0.37) + 0.5);
    const cells = w[0](u, v, 0.2) * 0.55 + w[1](u, v, 0.6) * 0.3 + w[2](u, v, 0.4) * 0.15;
    const warp = sum(q, u, v, 0.71) * 0.12;
    data[i++] = byte(sum(s, (u + warp + 2) % 1, (v * 3 + warp + 2) % 1, 0.11) + 0.5);
    data[i++] = byte(sum(q, u, v, 0.13) + 0.5);
    data[i++] = byte(remap(wide, 0, 1, cells * 0.75, 1));
    data[i++] = byte(sum(q, u, v, 0.55) * 1.2 + 0.5);
  }
  return data;
}

/** Zweidimensionale Fourier-Transformation am Ort, n ist eine Zweierpotenz. */
function fft2(re, im, n) {
  const bits = Math.log2(n);
  const rev = new Uint32Array(n);
  for (let i = 0; i < n; i++) { let r = 0; for (let b = 0; b < bits; b++) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[i] = r; }
  const cos = new Float64Array(n / 2), sin = new Float64Array(n / 2);
  for (let i = 0; i < n / 2; i++) { cos[i] = Math.cos((2 * Math.PI * i) / n); sin[i] = Math.sin((2 * Math.PI * i) / n); }
  const line = (start, stride) => {
    for (let i = 0; i < n; i++) if (rev[i] > i) {
      const a = start + i * stride, b = start + rev[i] * stride;
      let t = re[a]; re[a] = re[b]; re[b] = t; t = im[a]; im[a] = im[b]; im[b] = t;
    }
    for (let size = 2; size <= n; size *= 2) {
      const half = size / 2, step = n / size;
      for (let i = 0; i < n; i += size) for (let j = 0; j < half; j++) {
        const a = start + (i + j) * stride, b = a + half * stride, c = cos[j * step], s = sin[j * step];
        const x = re[b] * c - im[b] * s, y = re[b] * s + im[b] * c;
        re[b] = re[a] - x; im[b] = im[a] - y; re[a] += x; im[a] += y;
      }
    }
  };
  for (let y = 0; y < n; y++) line(y * n, 1);
  for (let x = 0; x < n; x++) line(x, n);
}

/** Bewegte kleine Wellen auf 16 × 16 m, 8 s lang, ohne Naht in Raum und Zeit. R G Neigung, B Höhe, A Kämme. */
export const WATER = { size: 128, frames: 64, meters: 16, seconds: 8 };
function waterVolume() {
  const { size: n, frames, meters, seconds } = WATER;
  const r = random(77);
  const gauss = () => Math.sqrt(-2 * Math.log(1 - r() * 0.999999)) * Math.cos(2 * Math.PI * r());
  const waves = [];
  for (let y = -n / 2; y < n / 2; y++) for (let x = -n / 2; x < n / 2; x++) {
    const kx = (2 * Math.PI * x) / meters, ky = (2 * Math.PI * y) / meters, k = Math.hypot(kx, ky);
    const a = gauss(), b = gauss();
    if (k < 1.1 || k > 21) continue;
    // Auf ganze Umläufe gerundet, damit die Zeit eine Schleife ist
    const omega = (Math.round((Math.sqrt(9.81 * k + 0.000074 * k ** 3) * seconds) / (2 * Math.PI)) * 2 * Math.PI) / seconds;
    const spread = 0.22 + 0.78 * Math.max(0, kx / k) ** 2;
    const power = (k ** -3.7) * spread * Math.exp(-((k / 17) ** 4));
    waves.push({ x: (x + n) % n, y: (y + n) % n, kx, ky, k, omega, a: a * Math.sqrt(power), b: b * Math.sqrt(power) });
  }
  const slices = [];
  const total = [0, 0, 0];
  for (let f = 0; f < frames; f++) {
    const time = (f / frames) * seconds;
    const re = new Float64Array(n * n), im = new Float64Array(n * n), re2 = new Float64Array(n * n), im2 = new Float64Array(n * n);
    for (const w of waves) {
      const c = Math.cos(w.omega * time), s = -Math.sin(w.omega * time);
      const hr = w.a * c - w.b * s, hi = w.a * s + w.b * c;
      const i = w.y * n + w.x;
      // Neigung X als Realteil und Neigung Y als Imaginärteil einer Transformation: nur der Realteil der Höhe zählt, darum gespiegelt addieren
      const j = ((n - w.y) % n) * n + ((n - w.x) % n);
      const add = (R, I, gr, gi, at) => { R[at] += gr; I[at] += gi; };
      // Beitrag g(k) e^{ikx} + conj für beide Größen
      const sx = [-w.kx * hi, w.kx * hr], sy = [-w.ky * hi, w.ky * hr];
      add(re, im, sx[0] - sy[1], sx[1] + sy[0], i);
      add(re, im, sx[0] + sy[1], -sx[1] + sy[0], j);
      const q = [w.k * hr, w.k * hi];
      add(re2, im2, hr - q[1], hi + q[0], i);
      add(re2, im2, hr + q[1], -hi + q[0], j);
    }
    fft2(re, im, n);
    fft2(re2, im2, n);
    for (let i = 0; i < n * n; i++) { total[0] += re[i] * re[i] + im[i] * im[i]; total[1] += re2[i] * re2[i]; total[2] += im2[i] * im2[i]; }
    slices.push([re, im, re2, im2]);
  }
  const count = n * n * frames;
  const slope = Math.sqrt(total[0] / count / 2), high = Math.sqrt(total[1] / count), crest = Math.sqrt(total[2] / count);
  const data = new Uint8Array(count * 4);
  let i = 0;
  for (const [sx, sy, h, c] of slices) for (let p = 0; p < n * n; p++) {
    // 4 Standardabweichungen füllen den Bereich
    data[i++] = byte(h[p] / high / 8 + 0.5); data[i++] = byte(sy[p] / slope / 8 + 0.5); data[i++] = byte(sx[p] / slope / 8 + 0.5); data[i++] = byte(c[p] / crest / 8 + 0.5);
  }
  return data;
}

/** R Schaum mit Blasen, G feine Fäden, B Lichtnetze, A weiches Rauschen. */
function foam(size = 512) {
  const data = new Uint8Array(size * size * 4);
  const w = [worley(9, 81), worley(21, 82), worley(47, 83), worley(90, 84)];
  const p = [perlin(4, 85), perlin(9, 86), perlin(21, 87), perlin(43, 88)];
  let i = 0;
  for (let y = 0; y < size; y++) for (let x = 0; x < size; x++) {
    let u = x / size, v = y / size;
    const n1 = p[0](u, v, 0.3) + p[1](u, v, 0.3) * 0.5 + p[2](u, v, 0.3) * 0.25;
    const n2 = p[0](u, v, 0.8) + p[1](u, v, 0.8) * 0.5 + p[2](u, v, 0.8) * 0.25;
    u = (u + n1 * 0.03 + 1) % 1; v = (v + n2 * 0.03 + 1) % 1;
    const ring = (k) => 1 - w[k](u, v, 0.4);
    const web = ring(0) ** 2 * 0.55 + ring(1) ** 2 * 0.8 + ring(2) ** 2 * 0.6;
    const fine = ring(2) ** 2 * 0.8 + ring(3) ** 2 * 0.6;
    const caustic = clamp(ring(1) ** 3 * 1.6 + ring(0) ** 4 * 0.6);
    data[i++] = byte(caustic); data[i++] = byte(fine); data[i++] = byte(web * 0.75 + (n1 * 0.25)); data[i++] = byte(n1 * 0.6 + p[3](u, v, 0.1) * 0.2 + 0.5);
  }
  return data;
}

/** Sternkarte: sechs Würfelseiten mit je 72 × 72 Zellen, höchstens ein Stern je Zelle. R G Ort in der Zelle, B Helligkeit, A Farbe. */
export const STARS = { cells: 72 };
export function starMap(stars) {
  const n = STARS.cells;
  const data = new Uint8Array(n * 6 * n * 4);
  const bright = new Float32Array(n * 6 * n).fill(99);
  for (const [ra, dec, mag, bv] of stars) {
    const a = (ra * Math.PI) / 180, d = (dec * Math.PI) / 180;
    const v = [Math.cos(d) * Math.cos(a), Math.cos(d) * Math.sin(a), Math.sin(d)];
    const m = v.map(Math.abs);
    const axis = m[0] >= m[1] && m[0] >= m[2] ? 0 : m[1] >= m[2] ? 1 : 2;
    const face = axis * 2 + (v[axis] < 0 ? 1 : 0);
    const u = (v[(axis + 1) % 3] / m[axis]) * 0.5 + 0.5, w = (v[(axis + 2) % 3] / m[axis]) * 0.5 + 0.5;
    const x = Math.min(n - 1, Math.floor(u * n)), y = Math.min(n - 1, Math.floor(w * n));
    const cell = y * n * 6 + face * n + x;
    if (mag >= bright[cell]) continue;
    bright[cell] = mag;
    data[cell * 4 + 2] = byte(u * n - x);
    data[cell * 4 + 1] = byte(w * n - y);
    data[cell * 4] = byte(1 - (mag + 1.5) / 8);
    data[cell * 4 + 3] = byte((bv + 0.4) / 2.4);
  }
  return data;
}

export function textures(stars) {
  const n = STARS.cells;
  return [
    { name: 'T_LW_CloudShape', width: 128, height: 128, depth: 128, data: cloudShape() },
    { name: 'T_LW_CloudDetail', width: 32, height: 32, depth: 32, data: cloudDetail() },
    { name: 'T_LW_WaterWaves', width: WATER.size, height: WATER.size, depth: WATER.frames, data: waterVolume() },
    { name: 'T_LW_WeatherMap', width: 512, height: 512, depth: 1, data: weatherMap() },
    { name: 'T_LW_Foam', width: 512, height: 512, depth: 1, data: foam() },
    { name: 'T_LW_Stars', width: n * 6, height: n, depth: 1, nearest: true, data: starMap(stars) },
  ];
}

/** "BCSLWT01", Länge der Beschreibung (uint32), Beschreibung (JSON), dann je Textur die Bildpunkte in der Reihenfolge B G R A. */
export function writeTextures(list) {
  let offset = 0;
  const entries = list.map(({ data, ...rest }) => { const entry = { nearest: false, ...rest, offset, size: data.length }; offset += data.length; return entry; });
  const json = Buffer.from(JSON.stringify({ version: 1, textures: entries }), 'utf8');
  const head = Buffer.alloc(12);
  head.write('BCSLWT01', 0, 'latin1');
  head.writeUInt32LE(json.length, 8);
  return Buffer.concat([head, json, ...list.map((t) => Buffer.from(t.data.buffer, t.data.byteOffset, t.data.length))]);
}
