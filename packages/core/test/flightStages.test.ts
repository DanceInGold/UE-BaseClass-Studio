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
  bendCurve,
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

  it('Höhenkurve geht durch die Punkte, schießt nie darüber hinaus und ist mit Glättung 1 ohne Knick', () => {
    const xs = [0, 100, 300, 400];
    const ys = [0, 50, 50, 0];
    for (const smooth of [[1, 1, 1, 1], [0.5, 0.5, 0.5, 0.5], [0, 0, 0, 0]]) {
      xs.forEach((x, i) => expect(bendCurve(xs, ys, smooth, x)).toBeCloseTo(ys[i]!));
      for (let x = 0; x <= 400; x += 2) {
        const y = bendCurve(xs, ys, smooth, x);
        expect(y).toBeGreaterThanOrEqual(-1e-9);
        expect(y).toBeLessThanOrEqual(50 + 1e-9);
      }
    }
    const px = [0, 100, 200];
    const py = [0, 40, 100];
    const slope = (smooth: number[], x: number) => (bendCurve(px, py, smooth, x + 0.01) - bendCurve(px, py, smooth, x - 0.01)) / 0.02;
    expect(slope([1, 1, 1], 99.9)).toBeCloseTo(slope([1, 1, 1], 100.1), 1);
    // Glättung 0: gerade Strecken mit Knick am Punkt
    expect(slope([1, 0, 1], 99)).toBeCloseTo(0.4, 5);
    expect(slope([1, 0, 1], 101)).toBeCloseTo(0.6, 5);
    // kleinere Glättung: zwischen den Biegungen gerade
    expect(bendCurve(px, py, [0.2, 0.2, 0.2], 50)).toBeCloseTo(20, 5);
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
    expect(cpp).toContain('FlightStages.Add(BcsAirTraffic::MakeStage(TEXT("InitialClimb"), false, false, EBcsStageSteer::Straight, 150000.f, 10000.f, 1.f));');
    expect(cpp).toContain('FlightSpeeds.Add(BcsAirTraffic::MakeSpeedPoint(2, 1.f, 15000.f));');
  });
});
