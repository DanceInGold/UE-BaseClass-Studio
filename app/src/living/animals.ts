import { hash, Mesh } from './land';
import { COURSE, levelAt, TAU, type Sea } from './seaWaves';

/** Vögel, Delfine und Wal der Vorschau. Anzahl, Bahnen und Pausen wie in BcsLivingAnimals.cpp, die Körper sind einfach. */
export interface Animals {
  /** Faktor auf den Schwarm. */
  birds: number;
  /** Faktor auf die Delfinfamilie. */
  dolphins: number;
  whale: boolean;
  /** Alle Delfine gleichzeitig in der Luft, zum Zählen auf einem Standbild. */
  leap?: boolean;
}

/** Möwen eines Schwarms: 12 bis 26, hier immer 18. */
export const flockSize = (amount: number) => Math.round(18 * amount);
/** Delfine einer Familie: 5 bis 9, hier immer 7. */
export const podSize = (amount: number) => Math.max(1, Math.round(7 * amount));

type P = readonly [number, number, number];

/** Alle Tiere zu einem Zeitpunkt als Dreiecke. */
export function animalMesh(animals: Animals, sea: Sea, time: number): Float32Array<ArrayBuffer> {
  const out = new Mesh();
  const flock = flockSize(animals.birds);
  for (let i = 0; i < flock; i++) {
    const r = (n: number) => hash(i, n, 41);
    const radius = 50 * (0.35 + 0.65 * r(1));
    const side = r(2) < 0.75 ? 1 : -1;
    const speed = (7.5 + 3 * r(3)) / radius;
    const at = (t: number): P => {
      const a = r(4) * TAU + side * (speed * t + 0.5 * Math.sin(t * 0.23 + r(5) * 100));
      const far = radius * (1 + 0.22 * Math.sin(t * 0.31 + r(5) * 200));
      return [Math.cos(a) * far, (6 + 24 * r(6)) * (1 + 0.25 * Math.sin(t * 0.37 + r(5) * 300)), Math.sin(a) * far];
    };
    const [p, q] = [at(time), at(time + 0.15)];
    const yaw = Math.atan2(q[2] - p[2], q[0] - p[0]);
    const [c, s] = [Math.cos(yaw), Math.sin(yaw)];
    // Schlagen und Gleiten wechseln sich ab
    const beat = Math.sin(time * TAU * 2 + r(7) * TAU) * (Math.sin(time * 0.7 + r(7) * 20) > 0 ? 0.55 : 0.06) + 0.18;
    const place = (along: number, across: number, up: number): P => [p[0] + (along * c - across * s) * 2.4, p[1] + up * 2.4, p[2] + (along * s + across * c) * 2.4];
    const [head, tail] = [place(0.34, 0, 0), place(-0.32, 0, 0)];
    for (const wing of [-1, 1]) {
      const elbow = place(0.1, wing * 0.36, Math.sin(beat) * 0.36);
      const tip = place(-0.14, wing * 0.72, Math.sin(beat) * 0.6);
      out.face(head, tail, elbow, [0.9, 0.91, 0.92]);
      out.face(elbow, tail, tip, [0.55, 0.58, 0.62]);
    }
    out.face(head, tail, place(-0.05, 0, -0.14), [0.97, 0.97, 0.95], place(0, 0, 0.2));
  }
  const [fx, fz] = [Math.cos(COURSE), Math.sin(COURSE)];
  /** Spindel entlang des Kurses: Mitte, Länge, Dicke, Neigung. */
  const body = (x: number, y: number, z: number, long: number, thick: number, pitch: number, back: P, belly: P) => {
    const ring = [[-0.5, 0], [-0.34, 0.35], [-0.05, 1], [0.22, 0.85], [0.4, 0.36], [0.5, 0.06]] as const;
    const spot = (n: number, k: number): P => {
      const [u, w] = ring[n]!;
      const [across, up] = [Math.cos((k * TAU) / 6) * w * thick, Math.sin((k * TAU) / 6) * w * thick];
      const [ahead, high] = [u * long * Math.cos(pitch) - up * Math.sin(pitch), u * long * Math.sin(pitch) + up * Math.cos(pitch)];
      return [x + fx * ahead - fz * across, y + high, z + fz * ahead + fx * across];
    };
    for (let n = 0; n + 1 < ring.length; n++) for (let k = 0; k < 6; k++) out.quad(spot(n, k), spot(n + 1, k), spot(n + 1, k + 1), spot(n, k + 1), k < 3 ? back : belly, [x, y, z]);
    // Rückenflosse und Fluke
    const point = (ahead: number, across: number, up: number): P => [x + fx * (ahead * Math.cos(pitch) - up * Math.sin(pitch)) - fz * across, y + ahead * Math.sin(pitch) + up * Math.cos(pitch), z + fz * (ahead * Math.cos(pitch) - up * Math.sin(pitch)) + fx * across];
    out.face(point(0.04 * long, 0, thick * 0.9), point(-0.12 * long, 0, thick * 0.7), point(-0.12 * long, 0, thick * 2), back, point(0, 1, 0));
    out.face(point(-0.46 * long, 0, 0), point(-0.58 * long, long * 0.13, 0), point(-0.58 * long, -long * 0.13, 0), back);
  };
  const beside = (ahead: number, across: number): [number, number] => [fx * ahead - fz * across, fz * ahead + fx * across];
  const splash = (x: number, z: number, wide: number, high: number, age: number) => {
    const y = levelAt(sea, x, z, time);
    for (let k = 0; k < 9; k++) {
      const a = k * 0.7;
      const [w, h] = [wide * (0.4 + 0.6 * Math.sqrt(age)), high * Math.sin(Math.min(1, 0.15 + age) * Math.PI) * (0.6 + 0.4 * hash(k, 1, 6))];
      out.face([x + Math.cos(a) * w * 0.5, y - 0.2, z + Math.sin(a) * w * 0.5], [x + Math.cos(a + 0.5) * w * 0.5, y - 0.2, z + Math.sin(a + 0.5) * w * 0.5], [x + Math.cos(a + 0.25) * w, y + h, z + Math.sin(a + 0.25) * w], [0.92, 0.95, 0.96]);
    }
  };
  if (!animals.whale) {
    const pod = podSize(animals.dolphins);
    for (let i = 0; i < pod; i++) {
      const calf = i % 3 === 2;
      const size = calf ? 0.75 : 1.35;
      const mother = calf ? i - 1 : i;
      // Backbords neben dem Schiff, jedes dritte ist ein Kalb dicht bei seiner Mutter
      const [x, z] = beside(4 + (hash(mother, 1, 7) - 0.5) * 26 - (calf ? 0.6 : 0), 9 + mother * 1.3 + (calf ? 1.4 : 0));
      const turn = animals.leap ? 4 + 0.06 + 0.12 * hash(mother, 2, 7) : time / 3.4 + hash(mother, 2, 7) - (calf ? 0.035 : 0);
      const part = turn - Math.floor(turn);
      const high = hash(Math.floor(turn), mother, 9) > 0.55;
      const [jump, flight] = [(high ? 1.5 : 0.75) * Math.sqrt(size), high ? 0.33 : 0.26];
      const u = part < flight ? (part / flight) * 2 - 1 : 0;
      const up = part < flight ? jump * (1 - u * u) - 0.1 : -0.1 - 1.2 * Math.sin(((part - flight) / (1 - flight)) * Math.PI);
      const lift = animals.leap ? 1.2 : 0;
      const pitch = part < flight ? Math.atan2(-4 * u * jump, 6 * flight * 3.4) : 0;
      body(x, levelAt(sea, x, z, time) + up + lift, z, 2.6 * size, 0.3 * size, pitch, [0.25, 0.3, 0.36], [0.72, 0.75, 0.77]);
      if (part > flight && part < flight + 0.25) splash(...beside(4 + (hash(mother, 1, 7) - 0.5) * 26 + 1, 9 + mother * 1.3 + (calf ? 1.4 : 0)), 1.3 * size, high ? 1.2 : 0.7, (part - flight) / 0.25);
    }
  } else {
    // Atmet alle neun Sekunden
    const breath = (time % 9) / 9;
    const [x, z] = beside(18, 42);
    const y = levelAt(sea, x, z, time);
    body(x, y - 0.55 + 0.45 * Math.sin(breath * TAU), z, 14, 1.7, 0.05 * Math.cos(breath * TAU), [0.17, 0.2, 0.23], [0.45, 0.48, 0.5]);
    if (breath > 0.1 && breath < 0.5) splash(...beside(23, 42), 1.6, 6, (breath - 0.1) / 0.4);
  }
  return out.done();
}

export interface Visit { kind: 'birds' | 'dolphins' | 'whale'; from: number; to: number }
/** Besuche der nächsten 20 Minuten an einer Küste bei ruhigem Wetter, mit denselben Pausen wie im Plugin. Zeiten in s. */
export function visits(rate: number, whales: number, long = 1200): Visit[] {
  const out: Visit[] = [];
  const row = (seed: number, first: number, least: number, most: number, make: (n: number) => Omit<Visit, 'from'>) => {
    let free = 0;
    let n = 0;
    for (let now = first; now < long; now += (least + (most - least) * hash(n, 0, seed)) / Math.max(rate, 0.05), n++) {
      if (now < free) continue;
      const next = make(n);
      free = now + next.to;
      out.push({ kind: next.kind, from: now, to: Math.min(free, long) });
    }
  };
  row(3, 12, 50, 140, (n) => ({ kind: 'birds', to: 70 + 90 * hash(n, 1, 3) + 14 }));
  row(4, 45, 100, 260, (n) => (hash(n, 2, 4) < whales ? { kind: 'whale', to: 52 } : { kind: 'dolphins', to: 80 + 50 * hash(n, 1, 4) }));
  return out;
}
