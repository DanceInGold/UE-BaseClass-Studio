/**
 * Etappen des Flugprofils (Parametertyp „flugetappen“, Baustein ac_core).
 * Der Wert ist ein JSON-Text mit einer Liste von Etappen. Der Generator macht daraus C++-Zeilen für den Konstruktor,
 * die App zeigt ihn als Graphen.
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
  /** cm/s */
  endSpeed: number;
}

export const STAGE_STEER: StageSteer[] = ['Straight', 'Destination', 'Runway'];

export const DEFAULT_FLIGHT_STAGES: FlightStage[] = [
  { name: 'Takeoff', ground: true, flexible: false, steer: 'Runway', length: 80000, endHeight: 0, endSpeed: 4000 },
  { name: 'InitialClimb', ground: false, flexible: false, steer: 'Straight', length: 150000, endHeight: 10000, endSpeed: 9000 },
  { name: 'Climb', ground: false, flexible: false, steer: 'Destination', length: 800000, endHeight: 120000, endSpeed: 15000 },
  { name: 'Cruise', ground: false, flexible: true, steer: 'Destination', length: 0, endHeight: 120000, endSpeed: 15000 },
  { name: 'Descent', ground: false, flexible: false, steer: 'Destination', length: 1000000, endHeight: 15000, endSpeed: 7000 },
  { name: 'FinalApproach', ground: false, flexible: false, steer: 'Runway', length: 300000, endHeight: 0, endSpeed: 4500 },
  { name: 'Rollout', ground: true, flexible: false, steer: 'Runway', length: 100000, endHeight: 0, endSpeed: 0 },
];

const num = (v: unknown, fallback: number) => (typeof v === 'number' && Number.isFinite(v) ? Math.max(v, 0) : fallback);

/** Name als C++-Bezeichner: nur Buchstaben, Ziffern und _, sonst „Stage“. */
export function stageName(name: string): string {
  const clean = name.replace(/[^A-Za-z0-9_]/g, '');
  return clean || 'Stage';
}

/** Liest die Etappen aus dem Parameterwert. Ungültiges wird ersetzt, fehlt der Reiseflug, kommt einer dazu. */
export function parseFlightStages(value: unknown): FlightStage[] {
  let raw: unknown = value;
  if (typeof value === 'string') {
    try {
      raw = JSON.parse(value);
    } catch {
      raw = null;
    }
  }
  if (!Array.isArray(raw)) return DEFAULT_FLIGHT_STAGES.map((s) => ({ ...s }));
  const stages: FlightStage[] = raw
    .filter((s): s is Record<string, unknown> => typeof s === 'object' && s !== null)
    .map((s) => ({
      name: stageName(String(s.name ?? '')),
      ground: s.ground === true,
      flexible: s.flexible === true,
      steer: STAGE_STEER.includes(s.steer as StageSteer) ? (s.steer as StageSteer) : 'Destination',
      length: num(s.length, 0),
      endHeight: num(s.endHeight, 0),
      endSpeed: num(s.endSpeed, 0),
    }));
  // genau ein Reiseflug
  let seen = false;
  for (const s of stages) {
    if (s.flexible && seen) s.flexible = false;
    if (s.flexible) seen = true;
  }
  if (!seen) {
    const firstPost = stages.findIndex((s) => s.steer === 'Runway' && !s.ground && stages.indexOf(s) > 0);
    const at = firstPost > 0 ? firstPost : stages.length;
    const before = stages[at - 1];
    stages.splice(at, 0, { name: 'Cruise', ground: false, flexible: true, steer: 'Destination', length: 0, endHeight: before?.endHeight ?? 120000, endSpeed: before?.endSpeed ?? 15000 });
  }
  return stages;
}

export function serializeFlightStages(stages: FlightStage[]): string {
  return JSON.stringify(stages);
}

function f(n: number): string {
  const s = String(Math.round(n * 100) / 100);
  return s.includes('.') ? `${s}f` : `${s}.f`;
}

/** C++-Zeilen, die FlightStages im Konstruktor füllen. */
export function renderFlightStages(value: unknown): string {
  const lines = ['FlightStages.Reset();'];
  for (const s of parseFlightStages(value)) {
    lines.push(
      `FlightStages.Add(BcsAirTraffic::MakeStage(TEXT("${stageName(s.name)}"), ${s.ground}, ${s.flexible}, EBcsStageSteer::${s.steer}, ${f(s.length)}, ${f(s.endHeight)}, ${f(s.endSpeed)}));`,
    );
  }
  return lines.join('\n');
}

/** Was das Profil an Grenzen braucht, gleich gerechnet wie UpdateProfileLimits im erzeugten Code (ohne Zuschlag). */
export function profileNeeds(stages: FlightStage[]): { climb: number; descent: number; acceleration: number } {
  let climb = 0;
  let descent = 0;
  let acceleration = 0;
  stages.forEach((st, i) => {
    if (st.flexible || st.ground || st.length <= 1) return;
    const prev = stages[i - 1];
    const startHeight = prev && !prev.ground ? prev.endHeight : 0;
    const startSpeed = prev?.endSpeed ?? 0;
    const fastest = Math.max(startSpeed, st.endSpeed);
    const rate = (fastest * (st.endHeight - startHeight)) / st.length;
    climb = Math.max(climb, rate);
    descent = Math.max(descent, -rate);
    acceleration = Math.max(acceleration, (Math.abs(st.endSpeed - startSpeed) / st.length) * fastest);
  });
  return { climb, descent, acceleration };
}
