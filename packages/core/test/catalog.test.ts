import { describe, expect, it } from 'vitest';
import { catalog, catalogIssues } from './helpers.js';
import { buildCatalog, checkCatalog, loadCatalog } from '../src/catalog.js';
import type { Feature } from '../src/types.js';

describe('Mitgelieferter Katalog', () => {
  it('ist gültig (Schema, Verweise, Templates)', () => {
    expect(catalogIssues).toEqual([]);
  });

  it('enthält die Presets in Katalog-Reihenfolge', () => {
    expect(catalog.presets.map((p) => p.id)).toEqual(['detection', 'turret', 'nav', 'drive', 'power', 'display', 'terminal', 'terminal_content', 'health', 'contact_damage', 'ship_movement', 'sinking', 'terminal_station', 'drone_camera', 'camera', 'crew_character', 'airport', 'aircraft', 'effect', 'world', 'spawner', 'ship_ai', 'main_menu', 'none']);
  });

  it('kennzeichnet jedes Preset und jeden Baustein für Multiplayer (FR-P15)', () => {
    for (const x of [...catalog.presets, ...catalog.features]) {
      expect(['ja', 'eingeschraenkt', 'nein', 'lokal']).toContain(x.multiplayer.status);
      expect(x.multiplayer.hinweis.length).toBeGreaterThan(0);
    }
  });

  it('hat Systembasis und acht allgemeine Bausteine', () => {
    expect(catalog.features.filter((f) => f.gruppe === 'system').map((f) => f.id)).toEqual(['sys_state', 'sys_power', 'sys_health']);
    expect(catalog.features.filter((f) => f.gruppe === 'allgemein').map((f) => f.id)).toEqual(['finder', 'rotate', 'cam', 'mouse_control', 'debug', 'consume', 'decide', 'rep']);
  });
});

describe('Katalog-Prüfung', () => {
  const base: Feature = {
    schemaVersion: 1, id: 'a', version: 1, label: 'A', beschreibung: '', gruppe: 'allgemein', grundtypen: ['Actor'],
    benoetigt: [], schliesstAus: [], multiplayer: { status: 'ja', hinweis: 'x' }, parameter: [], ausgaben: [], slots: {},
  };

  it('findet Zyklen und unbekannte Verweise', () => {
    const c = buildCatalog([], [{ ...base, id: 'a', benoetigt: ['b'] }, { ...base, id: 'b', benoetigt: ['a'] }, { ...base, id: 'c', benoetigt: ['zzz'] }]);
    const msgs = checkCatalog(c).map((i) => i.message).join('\n');
    expect(msgs).toMatch(/Zyklische Abhängigkeit/);
    expect(msgs).toMatch(/unbekannten Baustein zzz/);
  });

  it('findet kaputte Templates', () => {
    const c = buildCatalog([], [{ ...base, slots: { definitions: ['{{#if x}}offen'] } }]);
    expect(checkCatalog(c)[0]?.message).toMatch(/nicht geschlossen/);
  });

  it('lässt spätere Dateien frühere überschreiben (Projekt vor mitgeliefert)', () => {
    const { catalog: c } = loadCatalog([
      { name: 'eins', data: { ...base, label: 'Alt' } },
      { name: 'zwei', data: { ...base, label: 'Neu' } },
    ]);
    expect(c.featureById.get('a')?.label).toBe('Neu');
  });
});
