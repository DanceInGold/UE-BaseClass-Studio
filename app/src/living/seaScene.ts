import { COURSE, levelAt, limit, rideOf, SLOTS, smooth, TAU, type Sea } from './seaWaves';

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

const SEA_VERTEX = `${COMMON}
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
  at = vec3(q.x, 0., q.y) + o;
  gl_Position = view * vec4(at, 1.);
}`;

const SEA_FRAGMENT = `${COMMON}
varying vec3 at;
varying vec2 rest;
uniform vec2 ship;
float hash(vec2 p) { p = fract(p * vec2(.1031, .1030)); p += dot(p, p.yx + 33.33); return fract((p.x + p.y) * p.x); }
float noise(vec2 p) {
  vec2 i = floor(p), f = fract(p);
  f = f * f * (3. - 2. * f);
  return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
float cloud(vec2 p) { return noise(p) * .55 + noise(p * 2.1 + 7.) * .3 + noise(p * 4.3 + 3.) * .15; }
void main() {
  // Kein Wasser im Rumpf
  vec2 l = vec2(dot(at.xz, ship), dot(at.xz, vec2(-ship.y, ship.x)));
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
  vec2 drift = blow * time;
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
  }

  draw(sea: Sea, time: number, width: number, height: number): void {
    const { gl, canvas } = this;
    if (canvas.width !== width || canvas.height !== height) {
      canvas.width = width;
      canvas.height = height;
    }
    gl.viewport(0, 0, width, height);
    gl.enable(gl.DEPTH_TEST);
    gl.clear(gl.DEPTH_BUFFER_BIT);

    // Die Kamera steht schräg hinter dem Schiff und bleibt über den Wellen
    const ratio = width / height;
    const away = 44 / Math.min(1, ratio / 1.7);
    const x = Math.cos(COURSE - 2.15) * away;
    const z = Math.sin(COURSE - 2.15) * away;
    const eye: Vec = [x, Math.max(9.5, levelAt(sea, x, z, time) + 5, sea.height * 1.25), z];
    const front = unit([-eye[0], 2.6 - eye[1], -eye[2]]);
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
    const { sky, sea: water, ship } = this.programs;

    use(sky);
    this.attribute(sky, this.screen, 'p', 2, 0, 0);
    gl.uniform2f(this.place(sky, 'tilt'), -front[1] / Math.hypot(front[0], front[2]) / tan, tan);
    gl.depthMask(false);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.depthMask(true);

    use(water);
    gl.uniform2f(this.place(water, 'ship'), Math.cos(COURSE), Math.sin(COURSE));
    gl.uniform4f(this.place(water, 'fan'), Math.atan2(front[2], front[0]), limit(2 * Math.atan(tan * ratio) * 1.5 + 0.5, 0, TAU), 0, 0);
    this.attribute(water, this.grid, 'p', 2, 0, 0);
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
