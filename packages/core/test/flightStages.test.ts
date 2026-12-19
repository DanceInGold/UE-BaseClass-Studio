import { describe, expect, it } from 'vitest';
import { catalog } from './helpers.js';
import { DEFAULT_FLIGHT_STAGES, parseFlightStages, profileNeeds, renderFlightStages, serializeFlightStages } from '../src/flightStages.js';

describe('Etappen des Flugprofils', () => {
  it('Standard im Baustein ac_core entspricht DEFAULT_FLIGHT_STAGES', () => {
    const p = catalog.features.find((f) => f.id === 'ac_core')!.parameter.find((d) => d.key === 'stages')!;
    expect(p.typ).toBe('flugetappen');
    expect(parseFlightStages(p.standard)).toEqual(DEFAULT_FLIGHT_STAGES);
  });

  it('genau ein Reiseflug: fehlt er, kommt einer dazu, ein zweiter wird normal', () => {
    const none = parseFlightStages(serializeFlightStages(DEFAULT_FLIGHT_STAGES.filter((s) => !s.flexible)));
    expect(none.filter((s) => s.flexible)).toHaveLength(1);
    const two = parseFlightStages(serializeFlightStages([...DEFAULT_FLIGHT_STAGES, { ...DEFAULT_FLIGHT_STAGES[3]!, name: 'Cruise2' }]));
    expect(two.filter((s) => s.flexible).map((s) => s.name)).toEqual(['Cruise']);
  });

  it('ungültige Werte werden bereinigt, Namen werden Bezeichner', () => {
    const stages = parseFlightStages('[{"name":"Mein Steig-Flug!","steer":"Kreis","length":-5,"endSpeed":"x"}]');
    expect(stages[0]).toMatchObject({ name: 'MeinSteigFlug', steer: 'Destination', length: 0, endSpeed: 0 });
    expect(parseFlightStages('kein json')).toEqual(DEFAULT_FLIGHT_STAGES);
  });

  it('erzeugt eine C++-Zeile pro Etappe', () => {
    const cpp = renderFlightStages(serializeFlightStages(DEFAULT_FLIGHT_STAGES));
    expect(cpp.split('\n')).toHaveLength(DEFAULT_FLIGHT_STAGES.length + 1);
    expect(cpp).toContain('FlightStages.Add(BcsAirTraffic::MakeStage(TEXT("InitialClimb"), false, false, EBcsStageSteer::Straight, 150000.f, 10000.f, 9000.f));');
  });

  it('berechnet die nötigen Grenzen wie der erzeugte Code', () => {
    const needs = profileNeeds(DEFAULT_FLIGHT_STAGES);
    // Climb: 150 m/s * 1100 m / 8000 m, Descent: 150 m/s * 1050 m / 10000 m, InitialClimb: (90 - 40) / 1500 * 90
    expect(needs.climb).toBeCloseTo((15000 * 110000) / 800000);
    expect(needs.descent).toBeCloseTo((15000 * 105000) / 1000000);
    expect(needs.acceleration).toBeCloseTo((5000 / 150000) * 9000);
  });
});
