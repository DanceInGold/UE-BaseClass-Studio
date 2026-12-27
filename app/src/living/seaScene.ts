import { COURSE, levelAt, limit, rideOf, SLOTS, smooth, TAU, type Sea } from './seaWaves';
import type { FoamMaker, ShipWater } from './shipWater';

/** Zeichnet Meer, Himmel und ein 30 m langes Schiff mit WebGL. Vereinfacht, aber mit denselben Wellen wie das Plugin. */

const COMMON = `precision highp float;
uniform vec4 waves[${SLOTS}];
uniform float wind, chop, foam, time, storm;
uniform vec2 blow;
uniform vec3 eye;
uniform mat4 view;
vec3 skyAt(vec3 d) {
  float u = clamp(d.y, 0., 1.);
  vec3 low = mix(vec3(.74, .85, .90), vec3(.60, .65, .67), storm);
  vec3 high = mix(vec3(.20, .44, .66), vec3(.34, .39, .43), storm);
  return mix(low, high, pow(u, .55));
}`;

/** Wellenfeld des Schiffs. Rot die Höhe, Grün und Blau die Steigung längs und quer, siehe `wakePixels`. */
const WAKE = `uniform sampler2D wake;
uniform vec4 field;
uniform vec2 rise, ship;
const float HIGH = ${/* m */ 1.6.toFixed(1)}, STEEP = 0.8;
vec2 toShip(vec2 p) { return vec2(dot(p, ship), dot(p, vec2(-ship.y, ship.x))); }
// Höhe in m und Steigung längs und quer
vec3 wakeAt(vec2 l) {
  vec2 uv = vec2(l.x * field.x + field.y, l.y * field.x + .5);
  vec2 rim = min(uv, 1. - uv);
  if (min(rim.x, rim.y) <= 0. || field.z <= 0.) return vec3(0.);
  vec3 w = (texture2D(wake, uv).rgb * 255. - 128.) / 127. * vec3(HIGH, STEEP, STEEP) * smoothstep(0., .06, min(rim.x, rim.y));
  return vec3(w.x * (w.x > 0. ? rise.x : rise.y), w.yz * mix(rise.y, rise.x, smoothstep(-.12, .12, w.x)));
}`;

const SEA_VERTEX = `${COMMON}
${WAKE}
attribute vec2 p;
uniform vec4 fan;
varying vec3 at;
varying vec2 rest;
void main() {
  float far = 1.5 * pow(4000., p.y), a = fan.x + (p.x - .5) * fan.y;
  vec2 q = eye.xz + far * vec2(cos(a), sin(a));
  rest = q;
  float cell = max(.35, far * .035);
  vec3 o = vec3(0.);
  for (int i = 0; i < ${SLOTS}; i++) {
    vec4 w = waves[i];
    // Weit weg fallen Wellen weg, die kleiner sind als das Netz
    float k = max(length(w.xy), .0001), keep = clamp(6.283 / (k * cell) * .5 - 1., 0., 1.), f = dot(w.xy, q) + w.w;
    o.y += w.z * cos(f) * keep;
    o.xz -= w.xy / k * (w.z * chop * sin(f) * keep);
  }
  o.y += wakeAt(toShip(q)).x;
  at = vec3(q.x, 0., q.y) + o;
  gl_Position = view * vec4(at, 1.);
}`;

const SEA_FRAGMENT = `${COMMON}
varying vec3 at;
varying vec2 rest;
${WAKE}
uniform vec2 moved;
// Schaum am Rumpf und Spur: Breite am Bug und am Heck, Dichte, Menge. Dann wie er altert: frischer Anteil, Verlust, wie er breiter wird, Löcher
uniform vec4 hullNew, hullOld, trailNew, trailOld;
uniform float speed, rough;
float hash(vec2 p) { p = fract(p * vec2(.1031, .1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float noise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3. - 2. * f);
  return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float cloud(vec2 p) { return noise(p) * .55 + noise(p * 2.1 + 7.) * .3 + noise(p * 4.3 + 3.) * .15; }
float halfWidth(float x) { return x < 5. ? 4. : 4. * sqrt(max(0., 1. - (x - 5.) * (x - 5.) / 100.)); }
// Dichte nach so vielen Sekunden im Wasser, dieselbe Regel wie in foam.hlsl
float aged(vec4 old, float age, float hole) { return .55 + .45 * exp(-old.x * age) - old.y * age * mix(1., mix(.35, 2.6, hole * hole), old.w); }
void main() {
  // Kein Wasser im Rumpf
  vec2 l = toShip(at.xz);
  if (abs(l.x) < 13.5 && abs(l.y) < 3.4 * (1. - smoothstep(6., 14., l.x) * .8)) discard;
  float d = length(at - eye);
  vec3 e = (eye - at) / d;
  float px = d * .0016 / max(e.y, .05);
  vec2 g = vec2(0.);
  float pinch = 0., all = 0., high = 0., most = 0.;
  for (int i = 0; i < ${SLOTS}; i++) {
    vec4 w = waves[i];
    float k = max(length(w.xy), .0001), keep = clamp(6.283 / (k * px) * .4 - .8, 0., 1.), f = dot(w.xy, rest) + w.w, steep = w.z * k;
    g += w.xy * (w.z * sin(f) * keep);
    pinch += steep * chop * cos(f) * keep;
    all += steep * steep * chop * chop * .5;
    high += w.z * cos(f);
    most += w.z * w.z * .5;
  }
  float near = clamp(1. - px / 1.2, 0., 1.);
  vec2 drift = blow * time - moved;
  vec2 q = rest * .9 - drift * .8;
  g += vec2(cloud(q + .3) - cloud(q - .3), cloud(q.yx * 1.1 + 4.3) - cloud(q.yx * 1.1 + 3.7)) * (.05 + .012 * wind) * 3. * near;
  // Schaumkronen entstehen nach derselben Regel wie in ocean.hlsl, das Muster ist einfacher
  float patches = cloud(rest * .02 - drift * .02), froth = cloud(rest * .7 - drift * .3);
  float pinched = pinch / max(sqrt(all), .02), least = clamp(3.75 - .125 * wind, .75, 4.);
  float cap = .85 * smoothstep(least - .55, least + 1., pinched + (froth - .5) * 1.6 + (patches - .5) * .9) * smoothstep(4., 8.5, wind);
  float old = smoothstep(9., 26., wind) * clamp(.35 + .35 * pinched, 0., 1.) * mix(.4, 1.2, patches);
  float amount = clamp(cap, 0., 1.) * foam, web = 1. - abs(cloud(rest * 1.3 - drift * .25) * 2. - 1.), low = mix(.8, .08, pow(max(amount, .0001), .55));
  float white = smoothstep(low, low + .38, web) * smoothstep(.02, .25, amount);
  white = max(white, old * web * web * .42 * foam);
  white = mix(white, amount * .55 + old * .12 * foam, clamp((px - .4) / 2., 0., 1.));
  // Schiff im Wasser: das Wellenfeld, dazu Schaum am Rumpf und Spur. Muster und Schwellen sind einfacher als in ocean.hlsl
  vec2 f = toShip(rest), world = rest + moved;
  vec3 own = wakeAt(f);
  vec2 lean = own.yz * mix(3.2, 1.7, smoothstep(6., 15., speed));
  g -= ship * lean.x + vec2(-ship.y, ship.x) * lean.y;
  if (max(hullNew.w, trailNew.w) > 0.) {
    float fleck = cloud(world * .9), wide = cloud(world.yx * .19 + 9.), hole = smoothstep(.36, .62, cloud(world * .33 + 5.) * .55 + cloud(world * .11) * .45);
    float past = max(0., -15. - f.x) / max(speed, .1), beside = max(abs(f.y) - (f.x < -15. ? 0. : halfWidth(min(f.x, 15.))), f.x - 15.);
    float along = clamp((f.x + 15.) / 30., 0., 1.), uneven = mix(.3, 1.7, wide);
    // Neben dem Rumpf ist der Schaum am Heck so alt, wie das Schiff zum Vorbeifahren braucht
    float age = past + (1. - along) * 30. / max(speed, .1);
    float thrown = f.x > 13. ? 0. : clamp(1.6 * (1. - (beside - (f.x < -15. ? 4. : 0.)) / (mix(hullNew.y, hullNew.x, along) * uneven + hullOld.z * min(past, 8.) * .55)), 0., 1.) * hullNew.z;
    thrown *= clamp(aged(hullOld, age, hole), 0., 1.) * (f.x < -15. ? smoothstep(-1., 3., beside + past * .3) : 1.);
    float reach = 4. + trailNew.x * uneven + trailOld.z * .55 * min(past, 1. / max(trailOld.y, .001)) * .35;
    float churned = f.x > -14. ? 0. : clamp(1.6 * (1. - (abs(f.y) - 3.) / max(reach - 3., .5)), 0., 1.) * trailNew.z * clamp(aged(trailOld, past, hole), 0., 1.);
    float torn = mix(.5, 1.4, fleck), worn = clamp(mix(1.7, 1.9, rough) - 2. * churned, 0., 1.) * mix(.6, 1., rough);
    float frayed = mix(torn, mix(mix(-.35, -.45, rough), mix(2.5, 2.9, rough), fleck), worn);
    float rim = 1. - .5 * max(beside, 0.) / (mix(.3, 1.7, smoothstep(.8, 9., speed)) * mix(.35, 1.8, fleck)), breaks = smoothstep(.42, 1.18, own.x) * mix(.4, 1.5, fleck);
    vec2 both = clamp(vec2(max(max(thrown * torn, breaks), f.x < -15. ? 0. : rim), churned * frayed), 0., 1.);
    float much = 12. * max(both.x * both.x * both.x * hullNew.w, both.y * both.y * both.y * trailNew.w * mix(1., .8, worn));
    float threads = pow(1. - abs(cloud(world * 1.1) * 2. - 1.), 3. * (1. + worn * both.y / (both.x + both.y + .001))) * 1.3;
    float shown = 1. - exp(-threads * much);
    white = max(white, mix(shown, 1. - exp(-much * .35), clamp((px - .5) / 2., 0., 1.)));
  }
  vec3 n = normalize(vec3(g.x, 1., g.y));
  n = normalize(n + e * max(0., .04 - dot(n, e)));
  float mirror = min(.02 + .98 * pow(1. - max(dot(n, e), 0.), 5.), .8);
  vec3 r = reflect(-e, n);
  r.y = abs(r.y);
  vec3 deep = mix(vec3(.015, .19, .27), vec3(.06, .16, .19), storm);
  float crest = clamp(high / max(sqrt(most) * 2.6, .2), -1., 1.);
  vec3 c = mix(deep * (1. + .35 * crest) + vec3(.0, .10, .10) * max(crest, 0.), skyAt(r), mirror);
  c += vec3(1., .93, .8) * pow(max(dot(r, normalize(vec3(.5, .45, .6))), 0.), 160.) * (1. - storm) * .7;
  c = mix(c, vec3(.93, .96, .97) * mix(1., .86, storm), clamp(white, 0., 1.) * .93);
  gl_FragColor = vec4(mix(c, skyAt(vec3(0.)), smoothstep(500., 5200., d)), 1.);
}`;

const SHIP_VERTEX = `${COMMON}
attribute vec3 p;
attribute vec3 normal;
attribute vec3 paint;
uniform mat4 body;
varying vec3 c;
void main() {
  vec3 n = mat3(body[0].xyz, body[1].xyz, body[2].xyz) * normal;
  c = paint * (.62 + .5 * max(dot(n, normalize(vec3(.3, .8, .5))), 0.));
  gl_Position = view * body * vec4(p, 1.);
}`;
const SHIP_FRAGMENT = 'precision highp float; varying vec3 c; void main() { gl_FragColor = vec4(c, 1.); }';
const SKY_VERTEX = 'attribute vec2 p; varying vec2 q; void main() { q = p; gl_Position = vec4(p, .9999, 1.); }';
const SKY_FRAGMENT = `${COMMON} varying vec2 q; uniform vec2 tilt; void main() { gl_FragColor = vec4(skyAt(vec3(0., (q.y - tilt.x) * tilt.y, 0.)), 1.); }`;

type Vec = [number, number, number];

/** Von wo aus man das Schiff sieht: Winkel vom Bug aus, Abstand und Höhe in m, und auf welche Stelle vor der Mitte des Schiffs der Blick geht. */
export interface View {
  around: number;
  away: number;
  up: number;
  ahead: number;
}
export const NEAR: View = { around: -2.15, away: 44, up: 9.5, ahead: 0 };
/** Flach von vorn auf Bug und Seite, so sind Höhe und Täler der Schiffswellen am besten zu sehen. */
export const BOW: View = { around: -0.95, away: 34, up: 5.5, ahead: 1 };
/** Flach von hinten auf Heck und Spur. */
export const STERN: View = { around: 2.5, away: 42, up: 9, ahead: -14 };
/** Schräg von oben auf Rumpf und Wellen. */
export const ABOVE: View = { around: -2.35, away: 62, up: 27, ahead: -8 };
/** Vom Bug aus nach hinten, die Spur liegt bis zum Horizont im Bild. */
export const BACK: View = { around: 0.42, away: 50, up: 26, ahead: -46 };

/** Höhe und Steigung des Wellenfelds in Farben, die die Grafikkarte überall glätten kann. */
function wakePixels(water: ShipWater): Uint8Array<ArrayBuffer> {
  const { size, cell, height } = water.wake;
  const pixel = (v: number) => Math.round(128 + 127 * limit(v, -1, 1));
  // Am Rand bleibt das Wasser glatt: 128 heißt überall null
  const out = new Uint8Array(size * size * 4).fill(128);
  for (let r = 1; r < size - 1; r++) {
    for (let c = 1; c < size - 1; c++) {
      const at = r * size + c;
      const slope = (step: number) => (height[at + step]! - height[at - step]!) / (2 * cell) / 0.8;
      out.set([pixel(height[at]! / 1.6), pixel(slope(1)), pixel(slope(size)), 255], at * 4);
    }
  }
  return out;
}
const cross = (a: Vec, b: Vec): Vec => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a: Vec, b: Vec) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const unit = (a: Vec): Vec => {
  const l = Math.hypot(...a) || 1;
  return [a[0] / l, a[1] / l, a[2] / l];
};
const less = (a: Vec, b: Vec): Vec => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];

/** Ecken des Schiffs: Ort, Richtung, Farbe. x zum Bug, y nach oben, z nach Steuerbord, in m. */
function shipMesh(): Float32Array<ArrayBuffer> {
  const out: number[] = [];
  const face = (a: Vec, b: Vec, c: Vec, paint: Vec) => {
    const n = unit(cross(less(b, a), less(c, a)));
    for (const p of [a, b, c]) out.push(...p, ...n, ...paint);
  };
  const quad = (a: Vec, b: Vec, c: Vec, d: Vec, paint: Vec) => {
    face(a, b, c, paint);
    face(a, c, d, paint);
  };
  const wide = 4;
  const half = (x: number) => wide * (x < 5 ? 1 : Math.sqrt(Math.max(0, 1 - ((x - 5) / 10) ** 2)));
  const deck = (x: number) => 2 + 1.5 * smooth(2, 15, x);
  const red: Vec = [0.62, 0.16, 0.1];
  const navy: Vec = [0.09, 0.17, 0.24];
  const wood: Vec = [0.62, 0.55, 0.44];
  const white: Vec = [0.95, 0.95, 0.92];
  const glass: Vec = [0.12, 0.2, 0.25];
  const orange: Vec = [0.86, 0.3, 0.12];
  for (let i = 0; i < 20; i++) {
    const a = -15 + i * 1.5;
    const b = a + 1.5;
    for (const s of [1, -1]) {
      const side = (p: Vec, q: Vec, r: Vec, t: Vec, paint: Vec) => (s > 0 ? quad(p, q, r, t, paint) : quad(t, r, q, p, paint));
      side([a, -1.8, s * half(a) * 0.8], [b, -1.8, s * half(b) * 0.8], [b, 0.4, s * half(b)], [a, 0.4, s * half(a)], red);
      side([a, 0.4, s * half(a)], [b, 0.4, s * half(b)], [b, deck(b), s * half(b)], [a, deck(a), s * half(a)], navy);
    }
    quad([a, deck(a) - 0.3, half(a)], [b, deck(b) - 0.3, half(b)], [b, deck(b) - 0.3, -half(b)], [a, deck(a) - 0.3, -half(a)], wood);
  }
  quad([-15, -1.8, -wide * 0.8], [-15, -1.8, wide * 0.8], [-15, 2, wide], [-15, 2, -wide], navy);
  const box = (x: number, X: number, y: number, Y: number, z: number, paint: Vec) => {
    quad([x, y, z], [X, y, z], [X, Y, z], [x, Y, z], paint);
    quad([X, y, -z], [x, y, -z], [x, Y, -z], [X, Y, -z], paint);
    quad([X, y, z], [X, y, -z], [X, Y, -z], [X, Y, z], paint);
    quad([x, y, -z], [x, y, z], [x, Y, z], [x, Y, -z], paint);
    quad([x, Y, z], [X, Y, z], [X, Y, -z], [x, Y, -z], paint);
  };
  box(-11, -1, 1.7, 4.4, 2.9, white);
  box(-7, -1.6, 4.4, 5.3, 2.6, white);
  box(-7.05, -1.55, 5.3, 6.3, 2.65, glass);
  box(-7.3, -1.2, 6.3, 6.7, 2.8, white);
  box(-10.2, -8.6, 4.4, 7, 0.8, orange);
  box(-4.4, -4.1, 6.7, 11, 0.15, white);
  box(6, 9, 2.1, 3, 1.2, white);
  return new Float32Array(out);
}

const ACROSS = 200;
const DEEP = 280;

export class SeaScene {
  private readonly gl: WebGLRenderingContext;
  private readonly programs: Record<'sea' | 'ship' | 'sky', WebGLProgram>;
  private readonly places = new Map<WebGLProgram, Map<string, WebGLUniformLocation | null>>();
  private readonly grid: WebGLBuffer;
  private readonly gridOrder: WebGLBuffer;
  private readonly gridCount: number;
  private readonly hull: WebGLBuffer;
  private readonly hullCount: number;
  private readonly screen: WebGLBuffer;
  private readonly wake: WebGLTexture;
  private wakeShown: ShipWater['wake'] | null = null;

  /** Wirft einen Fehler, wenn der Browser kein WebGL kann. */
  constructor(private readonly canvas: HTMLCanvasElement) {
    const gl = canvas.getContext('webgl', { antialias: true, alpha: false, preserveDrawingBuffer: true });
    if (!gl) throw new Error('kein WebGL');
    this.gl = gl;
    this.programs = { sea: this.program(SEA_VERTEX, SEA_FRAGMENT), ship: this.program(SHIP_VERTEX, SHIP_FRAGMENT), sky: this.program(SKY_VERTEX, SKY_FRAGMENT) };
    const corners: number[] = [];
    const order: number[] = [];
    for (let r = 0; r <= DEEP; r++) for (let a = 0; a <= ACROSS; a++) corners.push(a / ACROSS, r / DEEP);
    for (let r = 0; r < DEEP; r++) {
      for (let a = 0; a < ACROSS; a++) {
        const i = r * (ACROSS + 1) + a;
        order.push(i, i + 1, i + ACROSS + 1, i + 1, i + ACROSS + 2, i + ACROSS + 1);
      }
    }
    this.grid = this.buffer(gl.ARRAY_BUFFER, new Float32Array(corners));
    this.gridOrder = this.buffer(gl.ELEMENT_ARRAY_BUFFER, new Uint16Array(order));
    this.gridCount = order.length;
    const mesh = shipMesh();
    this.hull = this.buffer(gl.ARRAY_BUFFER, mesh);
    this.hullCount = mesh.length / 9;
    this.screen = this.buffer(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 3, -1, -1, 3]));
    this.wake = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, this.wake);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, 1, 1, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array([128, 128, 128, 255]));
    for (const [what, how] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]] as const) gl.texParameteri(gl.TEXTURE_2D, what, how);
  }

  /** `water` fehlt, solange das Schiff nur schwimmt. */
  draw(sea: Sea, time: number, width: number, height: number, view3d: View = NEAR, water?: ShipWater): void {
    const { gl, canvas } = this;
    if (water && this.wakeShown !== water.wake) {
      gl.bindTexture(gl.TEXTURE_2D, this.wake);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, water.wake.size, water.wake.size, 0, gl.RGBA, gl.UNSIGNED_BYTE, wakePixels(water));
      this.wakeShown = water.wake;
    }
    if (canvas.width !== width || canvas.height !== height) {
      canvas.width = width;
      canvas.height = height;
    }
    gl.viewport(0, 0, width, height);
    gl.enable(gl.DEPTH_TEST);
    gl.clear(gl.DEPTH_BUFFER_BIT);

    // Die Kamera bleibt immer über den Wellen
    const ratio = width / height;
    const away = view3d.away / Math.min(1, ratio / 1.7);
    const x = Math.cos(COURSE + view3d.around) * away;
    const z = Math.sin(COURSE + view3d.around) * away;
    const eye: Vec = [x, Math.max(view3d.up, levelAt(sea, x, z, time) + 5, sea.height * 1.25), z];
    const front = unit([Math.cos(COURSE) * view3d.ahead - eye[0], 2.6 - eye[1], Math.sin(COURSE) * view3d.ahead - eye[2]]);
    const right = unit(cross(front, [0, 1, 0]));
    const up = cross(right, front);
    const tan = Math.tan(0.36);
    const near = 0.5;
    const far = 9000;
    const look = [right[0], up[0], -front[0], 0, right[1], up[1], -front[1], 0, right[2], up[2], -front[2], 0, -dot(right, eye), -dot(up, eye), dot(front, eye), 1];
    const lens = [1 / (tan * ratio), 0, 0, 0, 0, 1 / tan, 0, 0, 0, 0, (far + near) / (near - far), -1, 0, 0, (2 * far * near) / (near - far), 0];
    const view = new Float32Array(16);
    for (let c = 0; c < 4; c++) for (let r = 0; r < 4; r++) for (let k = 0; k < 4; k++) view[c * 4 + r]! += lens[k * 4 + r]! * look[c * 4 + k]!;
    const waves = new Float32Array(SLOTS * 4);
    sea.waves.forEach((w, i) => waves.set([w.x, w.y, w.amplitude, -(w.speed * time) % TAU], i * 4));

    const use = (program: WebGLProgram) => {
      gl.useProgram(program);
      gl.uniform4fv(this.place(program, 'waves[0]'), waves);
      gl.uniform1f(this.place(program, 'wind'), sea.wind);
      gl.uniform1f(this.place(program, 'chop'), sea.chop);
      gl.uniform1f(this.place(program, 'foam'), sea.foam);
      gl.uniform1f(this.place(program, 'time'), time % 1000);
      gl.uniform1f(this.place(program, 'storm'), smooth(6, 12, sea.wind));
      gl.uniform2f(this.place(program, 'blow'), Math.cos(sea.direction), Math.sin(sea.direction));
      gl.uniform3fv(this.place(program, 'eye'), eye);
      gl.uniformMatrix4fv(this.place(program, 'view'), false, view);
    };
    const { sky, sea: surface, ship } = this.programs;

    use(sky);
    this.attribute(sky, this.screen, 'p', 2, 0, 0);
    gl.uniform2f(this.place(sky, 'tilt'), -front[1] / Math.hypot(front[0], front[2]) / tan, tan);
    gl.depthMask(false);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.depthMask(true);

    use(surface);
    gl.uniform2f(this.place(surface, 'ship'), Math.cos(COURSE), Math.sin(COURSE));
    gl.uniform1i(this.place(surface, 'wake'), 0);
    gl.bindTexture(gl.TEXTURE_2D, this.wake);
    const speed = water?.speed ?? 0;
    // Nach einer Weile von vorn, sonst wird das Muster ungenau
    const way = (speed * time) % 6000;
    gl.uniform2f(this.place(surface, 'moved'), Math.cos(COURSE) * way, Math.sin(COURSE) * way);
    gl.uniform1f(this.place(surface, 'speed'), speed);
    gl.uniform1f(this.place(surface, 'rough'), water?.rough ?? 0);
    gl.uniform2f(this.place(surface, 'rise'), water?.rise ?? 0, water?.depth ?? 0);
    gl.uniform4f(this.place(surface, 'field'), water ? 1 / (water.wake.size * water.wake.cell) : 0, water ? water.wake.ship / water.wake.size : 0, water ? 1 : 0, 0);
    const foam = (name: string, maker?: FoamMaker, amount = 0) => {
      gl.uniform4f(this.place(surface, `${name}New`), maker?.wideBow ?? 0, maker?.wideStern ?? 0, maker?.strength ?? 0, amount);
      gl.uniform4f(this.place(surface, `${name}Old`), maker?.share ?? 0, maker?.loss ?? 0, maker?.spread ?? 0, maker?.tear ?? 0);
    };
    foam('hull', water?.hull, water?.hullAmount);
    foam('trail', water?.trail, water?.trailAmount);
    gl.uniform4f(this.place(surface, 'fan'), Math.atan2(front[2], front[0]), limit(2 * Math.atan(tan * ratio) * 1.5 + 0.5, 0, TAU), 0, 0);
    this.attribute(surface, this.grid, 'p', 2, 0, 0);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.gridOrder);
    gl.drawElements(gl.TRIANGLES, this.gridCount, gl.UNSIGNED_SHORT, 0);

    const ride = rideOf(sea, time);
    const ahead = unit([Math.cos(COURSE), ride.pitch, Math.sin(COURSE)]);
    const top = unit(cross(unit([-Math.sin(COURSE), ride.roll, Math.cos(COURSE)]), ahead));
    const side = cross(ahead, top);
    use(ship);
    gl.uniformMatrix4fv(this.place(ship, 'body'), false, [...ahead, 0, ...top, 0, ...side, 0, 0, ride.height, 0, 1]);
    this.attribute(ship, this.hull, 'p', 3, 36, 0);
    this.attribute(ship, this.hull, 'normal', 3, 36, 12);
    this.attribute(ship, this.hull, 'paint', 3, 36, 24);
    gl.drawArrays(gl.TRIANGLES, 0, this.hullCount);
  }

  /** Gibt den Speicher der Grafikkarte sofort frei. Danach lässt sich nichts mehr zeichnen. */
  dispose(): void {
    this.gl.getExtension('WEBGL_lose_context')?.loseContext();
  }

  private place(program: WebGLProgram, name: string): WebGLUniformLocation | null {
    let known = this.places.get(program);
    if (!known) this.places.set(program, (known = new Map()));
    if (!known.has(name)) known.set(name, this.gl.getUniformLocation(program, name));
    return known.get(name)!;
  }

  private attribute(program: WebGLProgram, from: WebGLBuffer, name: string, size: number, stride: number, offset: number): void {
    const at = this.gl.getAttribLocation(program, name);
    this.gl.bindBuffer(this.gl.ARRAY_BUFFER, from);
    this.gl.enableVertexAttribArray(at);
    this.gl.vertexAttribPointer(at, size, this.gl.FLOAT, false, stride, offset);
  }

  private buffer(target: number, data: Float32Array<ArrayBuffer> | Uint16Array<ArrayBuffer>): WebGLBuffer {
    const made = this.gl.createBuffer();
    this.gl.bindBuffer(target, made);
    this.gl.bufferData(target, data, this.gl.STATIC_DRAW);
    return made;
  }

  private program(vertex: string, fragment: string): WebGLProgram {
    const { gl } = this;
    const made = gl.createProgram();
    for (const [type, source] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]] as const) {
      const shader = gl.createShader(type)!;
      gl.shaderSource(shader, source);
      gl.compileShader(shader);
      if (!gl.getShaderParameter(shader, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(shader) ?? 'Shader');
      gl.attachShader(made, shader);
    }
    gl.linkProgram(made);
    if (!gl.getProgramParameter(made, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(made) ?? 'Shader');
    return made;
  }
}
