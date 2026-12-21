import { describe, expect, it } from 'vitest';
import { catalog } from './helpers.js';
import {
  DEFAULT_FLIGHT_STAGES,
  DEFAULT_SPEED_POINTS,
  defaultFlightProfile,
  insertStage,
  parseFlightProfile,
  removeStage,
  renderFlightStages,
  serializeFlightProfile,
  buildFlightPath,
  evalFlightPath,
  type PathControl,
  smoothCurve,
  swapStages,
} from '../src/flightStages.js';

describe('Flugprofil: Etappen und Tempo-Punkte', () => {
  it('Standard im Baustein ac_core entspricht dem Standardprofil', () => {
    const p = catalog.features.find((f) => f.id === 'ac_core')!.parameter.find((d) => d.key === 'stages')!;
    expect(p.typ).toBe('flugetappen');
    expect(parseFlightProfile(p.standard)).toEqual({ stages: DEFAULT_FLIGHT_STAGES, speeds: DEFAULT_SPEED_POINTS });
  });

  it('genau ein Reiseflug: fehlt er, kommt einer dazu und die Tempo-Punkte rücken mit', () => {
    const base = defaultFlightProfile();
    const without = { stages: base.stages.filter((s) => !s.flexible), speeds: [{ stage: 4, at: 1, speed: 500 }] };
    const fixed = parseFlightProfile(serializeFlightProfile(without));
    expect(fixed.stages.filter((s) => s.flexible)).toHaveLength(1);
    // Cruise vor FinalApproach eingefügt, der Punkt auf Rollout (vorher 5) rückt auf 6
    expect(fixed.stages[fixed.speeds[0]!.stage]!.name).toBe('FinalApproach');
    const two = parseFlightProfile(serializeFlightProfile({ ...base, stages: [...base.stages, { ...base.stages[3]!, name: 'Cruise2' }] }));
    expect(two.stages.filter((s) => s.flexible).map((s) => s.name)).toEqual(['Cruise']);
  });

  it('alte Form (Liste mit endSpeed) wird zu Tempo-Punkten', () => {
    const legacy = JSON.stringify([
      { name: 'Takeoff', ground: true, flexible: false, steer: 'Runway', length: 1000, endHeight: 0, endSpeed: 4000 },
      { name: 'Cruise', ground: false, flexible: true, steer: 'Destination', length: 0, endHeight: 100, endSpeed: 9000 },
    ]);
    expect(parseFlightProfile(legacy).speeds).toEqual([
      { stage: 0, at: 0, speed: 0 },
      { stage: 0, at: 1, speed: 4000 },
      { stage: 1, at: 1, speed: 9000 },
    ]);
  });

  it('ungültige Werte werden bereinigt, Namen werden Bezeichner', () => {
    const p = parseFlightProfile('{"stages":[{"name":"Mein Steig-Flug!","steer":"Kreis","length":-5}],"speeds":[{"stage":7,"at":3,"speed":-1}]}');
    expect(p.stages[0]).toMatchObject({ name: 'MeinSteigFlug', steer: 'Destination', length: 0 });
    // Reiseflug kommt dazu, der Punkt landet in der letzten Etappe, at und speed in Grenzen
    expect(p.speeds).toEqual([{ stage: 1, at: 1, speed: 0 }]);
    expect(parseFlightProfile('kein json')).toEqual(defaultFlightProfile());
  });

  it('Einfügen, Löschen und Tauschen halten die Tempo-Punkte an ihren Etappen', () => {
    const base = defaultFlightProfile();
    const inserted = insertStage(base, 2, { ...base.stages[1]!, name: 'Custom1' });
    expect(inserted.speeds.find((p) => p.speed === 15000 && p.at === 1)!.stage).toBe(3);
    const removed = removeStage(base, 1);
    expect(removed.speeds.some((p) => p.speed === 9000)).toBe(false);
    expect(removed.speeds.find((p) => p.speed === 4500)!.stage).toBe(4);
    const swapped = swapStages(base, 4, 5);
    expect(swapped.speeds.find((p) => p.speed === 7000)!.stage).toBe(5);
  });

  it('glatte Kurve geht durch die Punkte und schießt nie darüber hinaus', () => {
    const xs = [0, 100, 300, 400];
    const ys = [0, 50, 50, 0];
    xs.forEach((x, i) => expect(smoothCurve(xs, ys, x)).toBeCloseTo(ys[i]!));
    for (let x = 0; x <= 400; x += 5) {
      const y = smoothCurve(xs, ys, x);
      expect(y).toBeGreaterThanOrEqual(-1e-9);
      expect(y).toBeLessThanOrEqual(50 + 1e-9);
    }
    // ohne Knick: links und rechts eines Punktes fast gleiche Steigung
    const slope = (x: number) => (smoothCurve([0, 100, 200], [0, 40, 100], x + 0.01) - smoothCurve([0, 100, 200], [0, 40, 100], x - 0.01)) / 0.02;
    expect(slope(99.9)).toBeCloseTo(slope(100.1), 1);
  });

  it('Flugbahn: Etappe ohne Länge steigt senkrecht, Glättung 0 geht genau durch die Punkte', () => {
    // erste Etappe: Länge 0, 10 m hoch; dann 100 m nach vorne auf 20 m
    const sharp = buildFlightPath([0, 0, 10000], [0, 1000, 2000], [0, 0, 0]);
    expect(sharp.length).toBeCloseTo(1000 + Math.hypot(10000, 1000), 3);
    for (const at of [0, 300, 999]) {
      const p = evalFlightPath(sharp, at);
      expect(p.x).toBeCloseTo(0, 6);
      expect(p.dx).toBeCloseTo(0, 6);
      expect(p.dz).toBeCloseTo(1, 6);
      expect(p.z).toBeCloseTo(at, 6);
    }
    expect(evalFlightPath(sharp, 1000).z).toBeCloseTo(1000, 6);
    expect(sharp.pointS).toEqual([0, 1000, sharp.length]);
  });

  it('Flugbahn: Biegung ohne Knick, x läuft nie zurück, Bahn bleibt zwischen den Punkthöhen', () => {
    const path = buildFlightPath([0, 0, 10000, 20000], [0, 1000, 2000, 0], [1, 1, 1, 1]);
    let lastX = -1;
    let last = evalFlightPath(path, 0);
    for (let at = 0; at <= path.length; at += path.length / 2000) {
      const p = evalFlightPath(path, at);
      expect(p.x).toBeGreaterThanOrEqual(lastX - 1e-6);
      expect(p.z).toBeGreaterThanOrEqual(-1e-6);
      expect(p.z).toBeLessThanOrEqual(2000 + 1e-6);
      // Richtung ändert sich in kleinen Schritten
      expect(Math.hypot(p.dx - last.dx, p.dz - last.dz)).toBeLessThan(0.2);
      lastX = p.x;
      last = p;
    }
    // beginnt senkrecht nach oben
    expect(evalFlightPath(path, 10).dz).toBeCloseTo(1, 6);
  });

  it('Flugbahn: Kurven-Pin macht aus der Linie einen Bogen durch beide Punkte', () => {
    // senkrecht aus dem Start, waagrecht am Ende: Pin über dem Start auf Endhöhe
    const path = buildFlightPath([0, 0, 73800], [0, 1000, 45000], [0, 1, 1], [null, null, { x: 0, z: 45000 }]);
    const start = evalFlightPath(path, path.pointS[1]! + 1);
    expect(start.dx).toBeCloseTo(0, 3);
    expect(start.dz).toBeCloseTo(1, 3);
    const end = evalFlightPath(path, path.length - 0.01);
    expect(end.x).toBeCloseTo(73800, 0);
    expect(end.z).toBeCloseTo(45000, 0);
    expect(end.dz).toBeCloseTo(0, 1);
    let lastX = -1;
    for (let at = 0; at <= path.length; at += path.length / 1000) {
      const p = evalFlightPath(path, at);
      expect(p.x).toBeGreaterThanOrEqual(lastX - 1e-6);
      expect(p.z).toBeLessThanOrEqual(45000 + 1e-6);
      lastX = p.x;
    }
  });

  it('Flugbahn: an jedem Punkt ohne Knick, auch neben Kurven-Pins, nie rückwärts über Grund', () => {
    const xs = [0, 0, 73800, 223800, 400000, 500000];
    const zs = [0, 1000, 45000, 120000, 120000, 3500];
    const cases: (PathControl | null)[][] = [
      [],
      [null, null, { x: 0, z: 45000 }],
      [null, null, { x: 0, z: 45000 }, null, { x: 300000, z: 120000 }],
      [null, null, null, { x: 150000, z: 120000 }, { x: 260000, z: 120000 }],
    ];
    for (const pins of cases) {
      const path = buildFlightPath(xs, zs, [1, 0, 1, 1, 1, 1], pins);
      xs.forEach((x, i) => {
        const p = evalFlightPath(path, path.pointS[i]!);
        expect(p.x).toBeCloseTo(x, 0);
        expect(p.z).toBeCloseTo(zs[i]!, 0);
      });
      let last = evalFlightPath(path, 0);
      for (let at = 0; at <= path.length; at += 200) {
        const p = evalFlightPath(path, at);
        expect(p.x).toBeGreaterThanOrEqual(last.x - 1e-6);
        last = p;
      }
      // kein Knick an den Punkten 2 bis 4 (am 10-m-Punkt ist Glättung 0 ein gewollter Knick)
      for (const i of [2, 3, 4]) {
        const a = evalFlightPath(path, path.pointS[i]! - 1);
        const b = evalFlightPath(path, path.pointS[i]! + 1);
        expect(Math.hypot(a.dx - b.dx, a.dz - b.dz)).toBeLessThan(0.02);
      }
    }
  });

  it('liest die Glättung pro Etappe, Standard 1, begrenzt auf 0 bis 1', () => {
    const p = parseFlightProfile(JSON.stringify({ stages: [
      { name: 'A', ground: false, flexible: false, steer: 'Straight', length: 100, endHeight: 10 },
      { name: 'B', ground: false, flexible: true, steer: 'Destination', length: 0, endHeight: 10, smooth: 0.3 },
      { name: 'C', ground: false, flexible: false, steer: 'Destination', length: 100, endHeight: 0, smooth: 7 },
    ], speeds: [] }));
    expect(p.stages.map((s) => s.smooth)).toEqual([1, 0.3, 1]);
  });

  it('erzeugt C++-Zeilen für Etappen und Tempo-Punkte', () => {
    const cpp = renderFlightStages(serializeFlightProfile(defaultFlightProfile()));
    expect(cpp.split('\n')).toHaveLength(DEFAULT_FLIGHT_STAGES.length + DEFAULT_SPEED_POINTS.length + 2);
    expect(cpp).toContain('FlightStages.Add(BcsAirTraffic::MakeStage(TEXT("InitialClimb"), false, false, EBcsStageSteer::Straight, 150000.f, 10000.f, 1.f, false, 0.5f, 0.f));');
    expect(cpp).toContain('FlightSpeeds.Add(BcsAirTraffic::MakeSpeedPoint(2, 1.f, 15000.f));');
  });
});
