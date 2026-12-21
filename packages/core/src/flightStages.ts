/**
 * Flugprofil (Parametertyp „flugetappen“, Baustein ac_core): Etappen und Tempo-Punkte.
 * Der Wert ist ein JSON-Text `{ stages: [...], speeds: [...] }`. Der Generator macht daraus C++-Zeilen für den
 * Konstruktor (FlightStages, FlightSpeeds), die App zeigt ihn als Graphen. Eine reine Etappenliste (alte Form mit
 * endSpeed pro Etappe) wird beim Lesen in Tempo-Punkte umgewandelt.
 */

export type StageSteer = 'Straight' | 'Destination' | 'Runway';

export interface FlightStage {
  name: string;
  /** Rollt auf der Bahn: Startlauf vor dem Reiseflug, Ausrollen danach. */
  ground: boolean;
  /** Füllt den Rest der Strecke (Reiseflug). Genau eine Etappe hat das. */
  flexible: boolean;
  steer: StageSteer;
  /** cm, ohne Bedeutung bei flexible. */
  length: number;
  /** cm. Vor dem Reiseflug über der Startbahn, danach über der Zielbahn, beim Reiseflug über der höheren der beiden. */
  endHeight: number;
  /** 0 bis 1: wie breit die Höhenkurve am Ende der Etappe biegt. 1 = über die halbe kürzere Nachbar-Etappe, 0 = scharfer Knick. */
  smooth: number;
  /** Kurven-Pin an: die Etappe fliegt einen Bogen statt einer Geraden, der Pin zieht ihn zu sich (wie ein Pfad-Anfasser). */
  curve: boolean;
  /** 0 bis 1: Lage des Kurven-Pins entlang der Etappe. */
  curveAt: number;
  /** cm: Höhe des Kurven-Pins, im selben Bezug wie endHeight. */
  curveHeight: number;
}

/** Tempo an einer Stelle des Profils, unabhängig von den Etappengrenzen. */
export interface SpeedPoint {
  /** Index der Etappe, in der der Punkt liegt. */
  stage: number;
  /** 0 = Beginn der Etappe, 1 = Ende. */
  at: number;
  /** cm/s */
  speed: number;
}

export interface FlightProfileData {
  stages: FlightStage[];
  speeds: SpeedPoint[];
}

export const STAGE_STEER: StageSteer[] = ['Straight', 'Destination', 'Runway'];

export const DEFAULT_FLIGHT_STAGES: FlightStage[] = [
  { name: 'Takeoff', ground: true, flexible: false, steer: 'Runway', length: 80000, endHeight: 0, smooth: 1, curve: false, curveAt: 0.5, curveHeight: 0 },
  { name: 'InitialClimb', ground: false, flexible: false, steer: 'Straight', length: 150000, endHeight: 10000, smooth: 1, curve: false, curveAt: 0.5, curveHeight: 0 },
  { name: 'Climb', ground: false, flexible: false, steer: 'Destination', length: 800000, endHeight: 120000, smooth: 1, curve: false, curveAt: 0.5, curveHeight: 0 },
  { name: 'Cruise', ground: false, flexible: true, steer: 'Destination', length: 0, endHeight: 120000, smooth: 1, curve: false, curveAt: 0.5, curveHeight: 0 },
  { name: 'Descent', ground: false, flexible: false, steer: 'Destination', length: 1000000, endHeight: 15000, smooth: 1, curve: false, curveAt: 0.5, curveHeight: 0 },
  { name: 'FinalApproach', ground: false, flexible: false, steer: 'Runway', length: 300000, endHeight: 0, smooth: 1, curve: false, curveAt: 0.5, curveHeight: 0 },
  { name: 'Rollout', ground: true, flexible: false, steer: 'Runway', length: 100000, endHeight: 0, smooth: 1, curve: false, curveAt: 0.5, curveHeight: 0 },
];

export const DEFAULT_SPEED_POINTS: SpeedPoint[] = [
  { stage: 0, at: 0, speed: 0 },
  { stage: 0, at: 1, speed: 4000 },
  { stage: 1, at: 1, speed: 9000 },
  { stage: 2, at: 1, speed: 15000 },
  { stage: 3, at: 1, speed: 15000 },
  { stage: 4, at: 1, speed: 7000 },
  { stage: 5, at: 1, speed: 4500 },
  { stage: 6, at: 1, speed: 0 },
];

export function defaultFlightProfile(): FlightProfileData {
  return { stages: DEFAULT_FLIGHT_STAGES.map((s) => ({ ...s })), speeds: DEFAULT_SPEED_POINTS.map((p) => ({ ...p })) };
}

const num = (v: unknown, fallback: number) => (typeof v === 'number' && Number.isFinite(v) ? Math.max(v, 0) : fallback);

/** Name als C++-Bezeichner: nur Buchstaben, Ziffern und _, sonst „Stage“. */
export function stageName(name: string): string {
  const clean = name.replace(/[^A-Za-z0-9_]/g, '');
  return clean || 'Stage';
}

function parseStages(raw: unknown[]): { stages: FlightStage[]; legacySpeeds: number[] } {
  const items = raw.filter((s): s is Record<string, unknown> => typeof s === 'object' && s !== null);
  const stages: FlightStage[] = items.map((s) => ({
    name: stageName(String(s.name ?? '')),
    ground: s.ground === true,
    flexible: s.flexible === true,
    steer: STAGE_STEER.includes(s.steer as StageSteer) ? (s.steer as StageSteer) : 'Destination',
    length: num(s.length, 0),
    endHeight: num(s.endHeight, 0),
    smooth: Math.min(num(s.smooth, 1), 1),
    curve: s.curve === true,
    curveAt: Math.min(num(s.curveAt, 0.5), 1),
    curveHeight: num(s.curveHeight, 0),
  }));
  return { stages, legacySpeeds: items.map((s) => num(s.endSpeed, 0)) };
}

/** Tempo-Punkte in gültigen Grenzen, sortiert nach Etappe und Stelle. */
export function normalizeSpeedPoints(speeds: SpeedPoint[], stageCount: number): SpeedPoint[] {
  return speeds
    .filter((p) => stageCount > 0 && Number.isFinite(p.stage))
    .map((p) => ({
      stage: Math.min(Math.max(Math.round(p.stage), 0), stageCount - 1),
      at: Math.min(Math.max(Number.isFinite(p.at) ? p.at : 1, 0), 1),
      speed: Math.max(Number.isFinite(p.speed) ? p.speed : 0, 0),
    }))
    .sort((a, b) => a.stage - b.stage || a.at - b.at);
}

/** Liest Etappen und Tempo-Punkte aus dem Parameterwert. Ungültiges wird ersetzt, fehlt der Reiseflug, kommt einer dazu. */
export function parseFlightProfile(value: unknown): FlightProfileData {
  let raw: unknown = value;
  if (typeof value === 'string') {
    try {
      raw = JSON.parse(value);
    } catch {
      raw = null;
    }
  }
  let stages: FlightStage[];
  let speeds: SpeedPoint[];
  if (Array.isArray(raw)) {
    // alte Form: Tempo am Ende jeder Etappe
    const parsed = parseStages(raw);
    stages = parsed.stages;
    speeds = parsed.legacySpeeds.map((speed, i) => ({ stage: i, at: 1, speed }));
    if (stages.length > 0) speeds.unshift({ stage: 0, at: 0, speed: stages[0]!.ground ? 0 : (parsed.legacySpeeds[0] ?? 0) });
  } else if (raw && typeof raw === 'object' && Array.isArray((raw as { stages?: unknown }).stages)) {
    const obj = raw as { stages: unknown[]; speeds?: unknown };
    stages = parseStages(obj.stages).stages;
    speeds = Array.isArray(obj.speeds)
      ? obj.speeds
          .filter((p): p is Record<string, unknown> => typeof p === 'object' && p !== null)
          .map((p) => ({ stage: typeof p.stage === 'number' ? p.stage : 0, at: typeof p.at === 'number' ? p.at : 1, speed: num(p.speed, 0) }))
      : [];
  } else {
    return defaultFlightProfile();
  }
  // genau ein Reiseflug
  let seen = false;
  for (const s of stages) {
    if (s.flexible && seen) s.flexible = false;
    if (s.flexible) seen = true;
  }
  if (!seen) {
    const firstPost = stages.findIndex((s, i) => s.steer === 'Runway' && !s.ground && i > 0);
    const at = firstPost > 0 ? firstPost : stages.length;
    const before = stages[at - 1];
    stages.splice(at, 0, { name: 'Cruise', ground: false, flexible: true, steer: 'Destination', length: 0, endHeight: before?.endHeight ?? 120000, smooth: 1, curve: false, curveAt: 0.5, curveHeight: 0 });
    speeds = speeds.map((p) => (p.stage >= at ? { ...p, stage: p.stage + 1 } : p));
  }
  return { stages, speeds: normalizeSpeedPoints(speeds, stages.length) };
}

export function serializeFlightProfile(profile: FlightProfileData): string {
  return JSON.stringify({ stages: profile.stages, speeds: normalizeSpeedPoints(profile.speeds, profile.stages.length) });
}

/** Fügt eine Etappe an Stelle `at` ein, Tempo-Punkte bleiben an ihren Etappen. */
export function insertStage(profile: FlightProfileData, at: number, stage: FlightStage): FlightProfileData {
  return {
    stages: [...profile.stages.slice(0, at), stage, ...profile.stages.slice(at)],
    speeds: profile.speeds.map((p) => (p.stage >= at ? { ...p, stage: p.stage + 1 } : p)),
  };
}

/** Löscht eine Etappe samt ihren Tempo-Punkten. */
export function removeStage(profile: FlightProfileData, index: number): FlightProfileData {
  return {
    stages: profile.stages.filter((_, i) => i !== index),
    speeds: profile.speeds.filter((p) => p.stage !== index).map((p) => (p.stage > index ? { ...p, stage: p.stage - 1 } : p)),
  };
}

/** Tauscht zwei Etappen, ihre Tempo-Punkte wandern mit. */
export function swapStages(profile: FlightProfileData, a: number, b: number): FlightProfileData {
  const stages = [...profile.stages];
  [stages[a], stages[b]] = [stages[b]!, stages[a]!];
  return {
    stages,
    speeds: profile.speeds.map((p) => (p.stage === a ? { ...p, stage: b } : p.stage === b ? { ...p, stage: a } : p)),
  };
}

/**
 * Glatte Kurve durch Punkte, die nie über einen Punkt hinausschießt (monotone kubische Interpolation, an den Enden und
 * an Hoch- und Tiefpunkten waagrecht). Gleich gerechnet wie EvalSmoothCurve im erzeugten Code, dort für das Tempo.
 * `linear[i]` macht Abschnitt i gerade, sein Nachbarpunkt nimmt die Steigung der anderen Seite. `openEnds`: Enden und Punkte bei 0
 * nehmen die Steigung ihres Abschnitts (Tempo aus dem Stand).
 */
export function smoothCurve(xs: number[], ys: number[], x: number, linear: boolean[] = [], openEnds = false): number {
  const n = xs.length;
  if (n === 0) return 0;
  if (n === 1 || x <= xs[0]!) return ys[0]!;
  if (x >= xs[n - 1]!) return ys[n - 1]!;
  let k = 0;
  while (k < n - 2 && x > xs[k + 1]!) k++;
  const w = xs[k + 1]! - xs[k]!;
  const t = (x - xs[k]!) / w;
  if (linear[k]) return ys[k]! + (ys[k + 1]! - ys[k]!) * t;
  const secant = (i: number) => (linear[i] ? 0 : (ys[i + 1]! - ys[i]!) / (xs[i + 1]! - xs[i]!));
  const slope = (i: number, side: number) => {
    if (openEnds && (i <= 0 || i >= n - 1 || ys[i]! <= 0)) return secant(side);
    if (i <= 0 || i >= n - 1) return 0;
    // neben einem geraden Abschnitt (senkrecht am Platz) weiter mit der Steigung der anderen Seite
    if (linear[i - 1]) return secant(i);
    if (linear[i]) return secant(i - 1);
    const s0 = secant(i - 1);
    const s1 = secant(i);
    if (s0 * s1 <= 0) return 0;
    const h0 = xs[i]! - xs[i - 1]!;
    const h1 = xs[i + 1]! - xs[i]!;
    return (3 * (h0 + h1)) / ((2 * h1 + h0) / s0 + (h1 + 2 * h0) / s1);
  };
  let m0 = slope(k, k) * w;
  let m1 = slope(k + 1, k) * w;
  const rise = ys[k + 1]! - ys[k]!;
  if (rise !== 0 && (m0 + m1) / rise > 3) {
    const shrink = (3 * rise) / (m0 + m1);
    m0 *= shrink;
    m1 *= shrink;
  }
  const t2 = t * t;
  const t3 = t2 * t;
  return (2 * t3 - 3 * t2 + 1) * ys[k]! + (t3 - 2 * t2 + t) * m0 + (3 * t2 - 2 * t3) * ys[k + 1]! + (t3 - t2) * m1;
}

/** Stück der Flugbahn: Beginn und Länge entlang der Bahn, Anfang und Ende, Richtung an Anfang und Ende (x über Grund, z hoch). */
export interface PathPiece {
  s: number;
  len: number;
  x0: number;
  z0: number;
  x1: number;
  z1: number;
  tx0: number;
  tz0: number;
  tx1: number;
  tz1: number;
}

/** Kurven-Pin einer Linie, in denselben Einheiten wie die Punkte. */
export interface PathControl {
  x: number;
  z: number;
}

export interface FlightPath {
  pieces: PathPiece[];
  /** Stelle entlang der Bahn für jeden Eingabepunkt. */
  pointS: number[];
  length: number;
}

/**
 * Flugbahn aus den Punkten des Graphen (x über Grund, z Höhe). Jede Etappe ist eine kubische Kurve von Punkt zu Punkt,
 * alle laufen genau durch die Punkte und schließen ohne Knick aneinander an (glatte Ankerpunkte wie im Pfad-Editor).
 * Richtung an einem Punkt: vom Kurven-Pin der Etappe davor bzw. danach (beide: Mittel), sonst senkrecht neben einer
 * senkrechten Etappe, waagrecht an Hoch- und Tiefpunkten und neben flachen Etappen, sonst die Mitte beider Richtungen.
 * Anfasser-Länge: `smooth[i]` mal ein Drittel der Etappe (0 = gerade Linien mit Knick), mit Kurven-Pin 2/3 des Wegs zum Pin.
 * Anfasser bleiben über Grund innerhalb der Etappe, die Bahn läuft nie zurück. Gleich gerechnet wie RebuildPath im Code.
 */
export function buildFlightPath(xs: number[], zs: number[], smooth: number[], controls: (PathControl | null)[] = []): FlightPath {
  const px: number[] = [];
  const pz: number[] = [];
  const ps: number[] = [];
  const pc: (PathControl | null)[] = [];
  const map: number[] = [];
  xs.forEach((x, i) => {
    const z = zs[i]!;
    if (px.length && Math.abs(x - px[px.length - 1]!) <= 1 && Math.abs(z - pz[pz.length - 1]!) <= 1) {
      ps[ps.length - 1] = smooth[i] ?? 1;
    } else {
      px.push(x);
      pz.push(z);
      ps.push(i === 0 ? 1 : (smooth[i] ?? 1));
      pc.push(i > 0 ? (controls[i] ?? null) : null);
    }
    map.push(px.length - 1);
  });
  const n = px.length;
  const unit = (x: number, z: number): [number, number] => {
    const l = Math.hypot(x, z);
    return l > 1e-9 ? [x / l, z / l] : [1, 0];
  };
  // Linie k von Punkt k zu k+1: Richtung der Sehne, Pin (falls an und nicht auf einem Punkt)
  const chord: [number, number][] = [];
  const pin: (PathControl | null)[] = [];
  for (let k = 0; k < n - 1; k++) {
    chord.push(unit(px[k + 1]! - px[k]!, pz[k + 1]! - pz[k]!));
    const c = pc[k + 1];
    const ok = !!c && Math.hypot(c.x - px[k]!, c.z - pz[k]!) > 1 && Math.hypot(px[k + 1]! - c.x, pz[k + 1]! - c.z) > 1;
    pin.push(ok ? c! : null);
  }
  // Richtung an jedem Punkt: hinein (in) und hinaus (out); gleich, außer bei Glättung 0 ohne Pin
  const tin: [number, number][] = [];
  const tout: [number, number][] = [];
  const auto: boolean[] = [];
  for (let i = 0; i < n; i++) {
    const before = i > 0 ? pin[i - 1] : null;
    const after = i < n - 1 ? pin[i] : null;
    const fromPin = before ? unit(px[i]! - before.x, pz[i]! - before.z) : null;
    const toPin = after ? unit(after.x - px[i]!, after.z - pz[i]!) : null;
    let t: [number, number];
    let fixed = true;
    if (fromPin && toPin) t = unit(fromPin[0] + toPin[0], fromPin[1] + toPin[1]);
    else if (fromPin) t = fromPin;
    else if (toPin) t = toPin;
    else if (i === 0) t = chord[0] ?? [1, 0];
    else if (i === n - 1) t = chord[n - 2] ?? [1, 0];
    else {
      fixed = false;
      const a = chord[i - 1]!;
      const b = chord[i]!;
      if (Math.abs(a[0]) < 1e-6) t = [0, Math.sign(a[1]) || 1];
      else if (Math.abs(b[0]) < 1e-6) t = [0, Math.sign(b[1]) || 1];
      else if (a[1] * b[1] <= 0) t = [1, 0];
      else t = unit(a[0] + b[0], a[1] + b[1]);
    }
    const sharp = !fixed && i > 0 && i < n - 1 && ps[i]! <= 0;
    tin.push(sharp ? chord[i - 1]! : t);
    tout.push(sharp ? chord[i]! : t);
    auto.push(!fixed);
  }
  const pieces: PathPiece[] = [];
  const pointS = new Array<number>(n).fill(0);
  let s = 0;
  for (let k = 0; k < n - 1; k++) {
    const x0 = px[k]!;
    const z0 = pz[k]!;
    const x3 = px[k + 1]!;
    const z3 = pz[k + 1]!;
    const c = pin[k];
    const l = Math.hypot(x3 - x0, z3 - z0);
    let len0 = c ? (2 / 3) * Math.hypot(c.x - x0, c.z - z0) : (Math.min(Math.max(ps[k]!, 0), 1) * l) / 3;
    let len1 = c ? (2 / 3) * Math.hypot(x3 - c.x, z3 - c.z) : (Math.min(Math.max(ps[k + 1]!, 0), 1) * l) / 3;
    const t0 = tout[k]!;
    const t1 = tin[k + 1]!;
    // über Grund nie zurück: jeder Anfasser höchstens bis zur Mitte der Etappe
    const half = (x3 - x0) / 2;
    if (t0[0] * len0 > half) len0 = t0[0] > 1e-9 ? half / t0[0] : len0;
    if (t1[0] * len1 > half) len1 = t1[0] > 1e-9 ? half / t1[0] : len1;
    // automatische Richtungen schießen nicht über die Höhe der Punkte hinaus
    const lowZ = Math.min(z0, z3);
    const highZ = Math.max(z0, z3);
    if (auto[k] && !c) len0 = Math.min(len0, limitZ(z0, t0[1], lowZ, highZ));
    if (auto[k + 1] && !c) len1 = Math.min(len1, limitZ(z3, -t1[1], lowZ, highZ));
    const x1 = x0 + t0[0] * len0;
    const z1 = z0 + t0[1] * len0;
    const x2 = x3 - t1[0] * len1;
    const z2 = z3 - t1[1] * len1;
    const steps = len0 <= 1e-6 && len1 <= 1e-6 ? 1 : 32;
    let prevX = x0;
    let prevZ = z0;
    let prevT: [number, number] = len0 > 1e-6 ? t0 : chord[k]!;
    for (let step = 1; step <= steps; step++) {
      const t = step / steps;
      const u = 1 - t;
      const cx = u * u * u * x0 + 3 * u * u * t * x1 + 3 * u * t * t * x2 + t * t * t * x3;
      const cz = u * u * u * z0 + 3 * u * u * t * z1 + 3 * u * t * t * z2 + t * t * t * z3;
      const dxv = 3 * u * u * (x1 - x0) + 6 * u * t * (x2 - x1) + 3 * t * t * (x3 - x2);
      const dzv = 3 * u * u * (z1 - z0) + 6 * u * t * (z2 - z1) + 3 * t * t * (z3 - z2);
      const dir: [number, number] = Math.hypot(dxv, dzv) > 1e-9 ? unit(dxv, dzv) : chord[k]!;
      const pl = Math.hypot(cx - prevX, cz - prevZ);
      if (pl > 0.001) {
        pieces.push({ s, len: pl, x0: prevX, z0: prevZ, x1: cx, z1: cz, tx0: prevT[0], tz0: prevT[1], tx1: dir[0], tz1: dir[1] });
        s += pl;
      }
      prevX = cx;
      prevZ = cz;
      prevT = dir;
    }
    pointS[k + 1] = s;
  }
  return { pieces, pointS: map.map((m) => pointS[m]!), length: s };
}

/** Wie lang ein Anfasser von z aus mit Steigung dz höchstens sein darf, um in [low, high] zu bleiben. */
function limitZ(z: number, dz: number, low: number, high: number): number {
  if (dz > 1e-9) return (high - z) / dz;
  if (dz < -1e-9) return (z - low) / -dz;
  return Infinity;
}

/** Punkt der Flugbahn an der Stelle `at` (cm entlang der Bahn): Lage und Richtung. */
export function evalFlightPath(path: FlightPath, at: number): { x: number; z: number; dx: number; dz: number } {
  const { pieces } = path;
  if (!pieces.length) return { x: 0, z: 0, dx: 1, dz: 0 };
  let lo = 0;
  let hi = pieces.length - 1;
  while (lo < hi) {
    const mid = (lo + hi + 1) >> 1;
    if (pieces[mid]!.s <= at) lo = mid;
    else hi = mid - 1;
  }
  const p = pieces[lo]!;
  const t = Math.min(Math.max((at - p.s) / Math.max(p.len, 1e-6), 0), 1);
  const dx = p.tx0 + (p.tx1 - p.tx0) * t;
  const dz = p.tz0 + (p.tz1 - p.tz0) * t;
  const size = Math.max(Math.hypot(dx, dz), 1e-9);
  return { x: p.x0 + (p.x1 - p.x0) * t, z: p.z0 + (p.z1 - p.z0) * t, dx: dx / size, dz: dz / size };
}

/** Tempo an Profilposition x (cm) bei gegebenen Etappenanfängen; die Kurve läuft wie im Code durch die Quadrate. */
export function speedAt(profile: FlightProfileData, starts: number[], lengths: number[], x: number): number {
  const pts = profile.speeds
    .filter((p) => p.stage < profile.stages.length)
    .map((p) => ({ x: starts[p.stage]! + lengths[p.stage]! * p.at, y: p.speed * p.speed }))
    .sort((a, b) => a.x - b.x);
  const xs: number[] = [];
  const ys: number[] = [];
  for (const p of pts) {
    if (xs.length && p.x <= xs[xs.length - 1]! + 1) ys[ys.length - 1] = p.y;
    else {
      xs.push(p.x);
      ys.push(p.y);
    }
  }
  return Math.sqrt(Math.max(smoothCurve(xs, ys, x, [], true), 0));
}

function f(n: number): string {
  const s = String(Math.round(n * 1000) / 1000);
  return s.includes('.') ? `${s}f` : `${s}.f`;
}

/** C++-Zeilen, die FlightStages und FlightSpeeds im Konstruktor füllen. */
export function renderFlightStages(value: unknown): string {
  const profile = parseFlightProfile(value);
  const lines = ['FlightStages.Reset();'];
  for (const s of profile.stages) {
    lines.push(`FlightStages.Add(BcsAirTraffic::MakeStage(TEXT("${stageName(s.name)}"), ${s.ground}, ${s.flexible}, EBcsStageSteer::${s.steer}, ${f(s.length)}, ${f(s.endHeight)}, ${f(s.smooth)}, ${s.curve}, ${f(s.curveAt)}, ${f(s.curveHeight)}));`);
  }
  lines.push('FlightSpeeds.Reset();');
  for (const p of profile.speeds) {
    lines.push(`FlightSpeeds.Add(BcsAirTraffic::MakeSpeedPoint(${p.stage}, ${f(p.at)}, ${f(p.speed)}));`);
  }
  return lines.join('\n');
}
