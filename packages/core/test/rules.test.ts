import { describe, expect, it } from 'vitest';
import { catalog } from './helpers.js';
import { availability, checkRules, classMultiplayer, createClass, disableFeature, enableFeature, missingStandardFeatures, removeUnknownParams, setBaseType, unknownParams } from '../src/rules.js';

const ids = (spec: { features: Record<string, unknown> }) => Object.keys(spec.features).sort();

describe('Preset anwenden (FR-P03)', () => {
  it('übernimmt Grundtyp und Standardauswahl', () => {
    const detection = createClass(catalog, 'detection');
    expect(detection.baseType).toBe('SceneComponent');
    expect(detection.name).toBe('DetectionComponent');
    expect(ids(detection)).toEqual(['e_contacts', 'e_debug', 'e_list', 'finder', 'sys_power', 'sys_state']);
  });

  it('erzeugt für jedes Preset eine regelkonforme Klasse', () => {
    for (const p of catalog.presets) expect(checkRules(catalog, createClass(catalog, p.id))).toEqual([]);
  });
});

describe('Abhängigkeiten (FR-P06)', () => {
  it('schaltet benötigte Bausteine mit ein und sagt warum', () => {
    const spec = disableFeature(catalog, createClass(catalog, 'detection'), 'finder').spec;
    const r = enableFeature(catalog, spec, 'e_list');
    expect(ids(r.spec)).toContain('finder');
    expect(r.changes.find((c) => c.featureId === 'finder')?.reason).toBe('Erfassungsliste und Auswahl benötigt Ziele finden.');
  });

  it('schaltet abhängige Bausteine mit aus, rekursiv', () => {
    const spec = createClass(catalog, 'detection');
    const r = disableFeature(catalog, spec, 'finder');
    expect(ids(r.spec)).not.toContain('e_list');
    expect(ids(r.spec)).not.toContain('e_debug');
    expect(r.changes.map((c) => c.featureId).sort()).toEqual(['e_contacts', 'e_debug', 'e_list', 'finder']);
  });

  it('schaltet Ketten über zwei Stufen ein', () => {
    const spec = createClass(catalog, 'power');
    const r = enableFeature(catalog, disableFeature(catalog, disableFeature(catalog, spec, 'p_out').spec, 'p_load').spec, 'p_over');
    expect(ids(r.spec)).toEqual(expect.arrayContaining(['p_load', 'p_out', 'p_over']));
  });
});

describe('Grundtyp (FR-P07)', () => {
  it('sperrt Ausrichten für Actor Components mit Grund', () => {
    const spec = createClass(catalog, 'nav');
    const a = availability(catalog, spec).find((x) => x.feature.id === 'rotate');
    expect(a?.available).toBe(false);
    expect(a?.lockedReason).toBe('Braucht eine Transformation, also Actor oder Scene Component.');
    expect(enableFeature(catalog, spec, 'rotate').blocked).toMatch(/Transformation/);
  });

  it('blendet die Systembasis für Widgets aus (FR-P09)', () => {
    const spec = createClass(catalog, 'display');
    const sys = availability(catalog, spec).filter((x) => x.feature.gruppe === 'system');
    expect(sys.every((x) => !x.available)).toBe(true);
    expect(sys[0]?.lockedReason).toBe('Die Systembasis gibt es nicht für Widgets.');
  });

  it('schaltet beim Wechsel ab, was nicht mehr passt', () => {
    let spec = createClass(catalog, 'none');
    spec = enableFeature(catalog, spec, 'rotate').spec;
    const r = setBaseType(catalog, spec, 'ActorComponent');
    expect(ids(r.spec)).not.toContain('rotate');
    expect(r.changes[0]?.reason).toBe('Passt nicht zu Actor Component.');
  });

  it('sperrt Themen-Bausteine anderer Presets', () => {
    const spec = createClass(catalog, 'detection');
    expect(enableFeature(catalog, spec, 'tu_ammo').blocked).toBe('Gehört zu einem anderen Preset.');
  });

  it('schließt die allgemeine Ausrichtung und Zielsuche im Turmsystem aus, es nimmt die Ziele vom Erfassungssystem', () => {
    const spec = createClass(catalog, 'turret');
    expect(enableFeature(catalog, spec, 'rotate').blocked).toBeTruthy();
    expect(enableFeature(catalog, spec, 'finder').blocked).toBeTruthy();
  });

  it('bietet allgemeine Bausteine in jedem Preset an (FR-P10)', () => {
    for (const p of catalog.presets) {
      const offered = availability(catalog, createClass(catalog, p.id)).map((a) => a.feature.id);
      expect(offered).toEqual(expect.arrayContaining(['finder', 'rotate', 'debug', 'consume', 'decide', 'rep']));
    }
  });
});

describe('Ausschlüsse (FR-P08)', () => {
  it('verhindert Kombinationen, die sich ausschließen', () => {
    const local = {
      ...catalog,
      featureById: new Map(catalog.featureById),
    };
    const debug = catalog.featureById.get('debug')!;
    local.featureById.set('debug', { ...debug, schliesstAus: ['rep'] });
    let spec = disableFeature(local, createClass(local, 'nav'), 'n_debug').spec;
    spec = enableFeature(local, spec, 'rep').spec;
    const r = enableFeature(local, spec, 'debug');
    expect(r.blocked).toBe('Debug-Anzeige und Konsolenbefehle verträgt sich nicht mit Replikation.');
    expect(r.spec).toBe(spec);
  });
});

describe('Multiplayer-Status (FR-P15)', () => {
  it('ist der schlechteste der aktiven Bausteine', () => {
    expect(classMultiplayer(catalog, createClass(catalog, 'detection')).status).toBe('ja');
    const weapon = classMultiplayer(catalog, createClass(catalog, 'turret'));
    expect(weapon.status).toBe('eingeschraenkt');
    expect(weapon.limitedBy).toEqual(['tu_fire', 'tu_shot']);
    expect(classMultiplayer(catalog, createClass(catalog, 'display')).status).toBe('lokal');
  });

  it('stimmt für die Standardauswahl mit der Angabe im Preset überein', () => {
    for (const p of catalog.presets) {
      if (p.id === 'nav') continue; // Preset weist im Hinweis auf den eingeschränkten Autopiloten hin, der nicht Standard ist
      expect(classMultiplayer(catalog, createClass(catalog, p.id)).status, p.id).toBe(p.multiplayer.status);
    }
  });
});

describe('Regelprüfung beim Laden', () => {
  it('meldet fehlende Abhängigkeiten, falsche Grundtypen und Parameter', () => {
    const issues = checkRules(catalog, {
      name: 'X', preset: 'detection', baseType: 'ActorComponent',
      features: { e_contacts: {}, rotate: {}, finder: { radius: 'weit', foo: 1 } },
    });
    const codes = issues.map((i) => i.code).sort();
    expect(codes).toEqual(['locked', 'param', 'unknown-param']);
    expect(checkRules(catalog, { name: 'X', preset: 'detection', baseType: 'SceneComponent', features: { e_contacts: {} } })[0]?.code).toBe('requires');
  });
});

describe('Veraltete Parameter', () => {
  it('findet und entfernt nur Parameter, die der Baustein nicht kennt', () => {
    const spec = { name: 'X', preset: 'aircraft', baseType: 'Actor' as const, features: { ac_core: { takeoffRoll: 80000, cruiseSpeed: 1, alignToRunway: false }, ac_debug: {} } };
    expect(unknownParams(catalog, spec).map((u) => u.key)).toEqual(['takeoffRoll', 'cruiseSpeed']);
    const clean = removeUnknownParams(catalog, spec);
    expect(clean.features.ac_core).toEqual({ alignToRunway: false });
    expect(spec.features.ac_core).toHaveProperty('takeoffRoll');
    expect(checkRules(catalog, clean).some((i) => i.code === 'unknown-param')).toBe(false);
  });
});

describe('Standard-Bausteine, die an bestehenden Klassen fehlen', () => {
  it('nennt Bausteine, die mit einer neuen Preset-Version dazukamen', () => {
    const spec = createClass(catalog, 'terminal_station');
    expect(missingStandardFeatures(catalog, spec)).toEqual([]);
    const before = { ...spec, features: { ts_core: {}, ts_cursor: {}, ts_terminal: {}, ts_debug: {} } };
    expect(missingStandardFeatures(catalog, before).map((f) => f.id).sort()).toEqual(['ts_control', 'ts_zoom']);
  });

  it('nennt nichts, was sich mit der Auswahl ausschließt', () => {
    const map = createClass(catalog, 'terminal_content');
    const helm = enableFeature(catalog, disableFeature(catalog, map, 'tc_map').spec, 'tc_helm').spec;
    expect(missingStandardFeatures(catalog, helm).map((f) => f.id)).not.toContain('tc_map');
  });
});
