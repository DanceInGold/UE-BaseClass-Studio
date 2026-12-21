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
  { name: 'Takeoff', ground: true, flexible: false, steer: 'Runway', length: 80000, endHeight: 0, smooth: 1 },
  { name: 'InitialClimb', ground: false, flexible: false, steer: 'Straight', length: 150000, endHeight: 10000, smooth: 1 },
  { name: 'Climb', ground: false, flexible: false, steer: 'Destination', length: 800000, endHeight: 120000, smooth: 1 },
  { name: 'Cruise', ground: false, flexible: true, steer: 'Destination', length: 0, endHeight: 120000, smooth: 1 },
  { name: 'Descent', ground: false, flexible: false, steer: 'Destination', length: 1000000, endHeight: 15000, smooth: 1 },
  { name: 'FinalApproach', ground: false, flexible: false, steer: 'Runway', length: 300000, endHeight: 0, smooth: 1 },
  { name: 'Rollout', ground: true, flexible: false, steer: 'Runway', length: 100000, endHeight: 0, smooth: 1 },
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
    stages.splice(at, 0, { name: 'Cruise', ground: false, flexible: true, steer: 'Destination', length: 0, endHeight: before?.endHeight ?? 120000, smooth: 1 });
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

/**
 * Höhenkurve: gerade zwischen den Punkten, um jeden Punkt eine Biegung, deren halbe Breite `smooth[i]` mal die halbe
 * kürzere Nachbarstrecke ist (0 = scharfer Knick, 1 = ganz rund). Läuft immer genau durch die Punkte, schießt nie
 * darüber hinaus, an den Enden und an Hoch- und Tiefpunkten waagrecht. Gleich gerechnet wie EvalBendCurve im erzeugten Code.
 */
export function bendCurve(xs: number[], ys: number[], smooth: number[], x: number): number {
  const n = xs.length;
  if (n === 0) return 0;
  if (n === 1 || x <= xs[0]!) return ys[0]!;
  if (x >= xs[n - 1]!) return ys[n - 1]!;
  let k = 0;
  while (k < n - 2 && x > xs[k + 1]!) k++;
  const secant = (i: number) => (ys[i + 1]! - ys[i]!) / (xs[i + 1]! - xs[i]!);
  const slope = (i: number) => {
    if (i <= 0 || i >= n - 1) return 0;
    const a = secant(i - 1);
    const b = secant(i);
    return a * b <= 0 ? 0 : (2 * a * b) / (a + b);
  };
  const width = (i: number) => {
    const share = Math.min(Math.max(smooth[i] ?? 1, 0), 1);
    let shorter = Infinity;
    if (i > 0) shorter = Math.min(shorter, xs[i]! - xs[i - 1]!);
    if (i < n - 1) shorter = Math.min(shorter, xs[i + 1]! - xs[i]!);
    return share * 0.5 * shorter;
  };
  const hermite = (x0: number, y0: number, m0: number, x1: number, y1: number, m1: number) => {
    const w = x1 - x0;
    const t = (x - x0) / w;
    const t2 = t * t;
    const t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * y0 + (t3 - 2 * t2 + t) * m0 * w + (3 * t2 - 2 * t3) * y1 + (t3 - t2) * m1 * w;
  };
  const line = secant(k);
  const x0 = xs[k]!;
  const x1 = xs[k + 1]!;
  const after = width(k);
  const before = width(k + 1);
  if (x < x0 + after) return hermite(x0, ys[k]!, slope(k), x0 + after, ys[k]! + line * after, line);
  if (x > x1 - before) return hermite(x1 - before, ys[k + 1]! - line * before, line, x1, ys[k + 1]!, slope(k + 1));
  return ys[k]! + line * (x - x0);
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
    lines.push(`FlightStages.Add(BcsAirTraffic::MakeStage(TEXT("${stageName(s.name)}"), ${s.ground}, ${s.flexible}, EBcsStageSteer::${s.steer}, ${f(s.length)}, ${f(s.endHeight)}, ${f(s.smooth)}));`);
  }
  lines.push('FlightSpeeds.Reset();');
  for (const p of profile.speeds) {
    lines.push(`FlightSpeeds.Add(BcsAirTraffic::MakeSpeedPoint(${p.stage}, ${f(p.at)}, ${f(p.speed)}));`);
  }
  return lines.join('\n');
}
