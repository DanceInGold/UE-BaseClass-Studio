import { describe, expect, it } from 'vitest';
import { catalog, project } from './helpers.js';
import { buildCatalog, checkCatalog } from '../src/catalog.js';
import { generateProject } from '../src/generator.js';
import { buildMatrixProject } from '../src/matrix.js';
import { createClass } from '../src/rules.js';
import { checkUhtRules, VERIFIED_UNITS } from '../src/uht.js';

// Einmal für beide Prüfungen: Das Erzeugen aller Kombinationen dauert auf langsamen Runnern rund eine Minute
const matrix = generateProject(catalog, buildMatrixProject(catalog));

describe('UHT-Regeln: Einheiten', () => {
  it('lässt die mit UE 5.8 geprüften Einheiten durch', () => {
    for (const u of VERIFIED_UNITS) expect(checkUhtRules(`UPROPERTY(meta=(Units="${u}"))`)).toEqual([]);
  });

  it('meldet kW, wie es der echte Build getan hat', () => {
    const found = checkUhtRules('// x\nUPROPERTY(EditAnywhere, meta=(ClampMin="0", Units="kW"))\nfloat PowerDraw = 25.f;');
    expect(found).toHaveLength(1);
    expect(found[0]?.line).toBe(2);
    expect(found[0]?.message).toContain('Units="kW" kennt Unreal nicht');
  });

  it('prüft auch ForceUnits und leere Angaben', () => {
    expect(checkUhtRules('meta=(ForceUnits="Parsec")')).toHaveLength(1);
    expect(checkUhtRules('meta=(Units="")')).toHaveLength(1);
  });

  it('lässt sich von ähnlichen Namen nicht täuschen', () => {
    expect(checkUhtRules('FString DisplayUnits = "kW"; // kein Meta')).toEqual([]);
  });

  it('fällt schon bei der Katalog-Prüfung auf', () => {
    const base = catalog.featureById.get('sys_power')!;
    const broken = { ...base, slots: { publicProperties: ['UPROPERTY(EditAnywhere, Category="System", meta=(Units="kW"))\nfloat PowerDraw = 1.f;'] } };
    const msgs = checkCatalog(buildCatalog([], [broken])).map((i) => i.message);
    expect(msgs.some((m) => m.includes('Units="kW"'))).toBe(true);
  });

  it('fällt im erzeugten Code auf, auch wenn die Einheit aus einem Parameter kommt', () => {
    const power = catalog.featureById.get('sys_power')!;
    const tricky = {
      ...power,
      parameter: [...power.parameter, { key: 'unit', label: 'Einheit', typ: 'string' as const, standard: 'kW' }],
      slots: { publicProperties: ['UPROPERTY(EditAnywhere, Category="System", meta=(Units="{{param.unit}}"))\nfloat PowerDraw = 1.f;'] },
    };
    const local = buildCatalog(catalog.presets, catalog.features.map((f) => (f.id === 'sys_power' ? tricky : f)));
    expect(checkCatalog(local)).toEqual([]);
    const r = generateProject(local, project(createClass(local, 'detection')));
    expect(r.issues.filter((i) => i.code === 'uht').map((i) => i.message)[0]).toMatch(/DetectionComponentBase\.h, Zeile \d+: Units="kW"/);
  });

  it('findet in keiner Kombination der Testmatrix eine ungeprüfte Einheit', () => {
    expect(matrix.issues.filter((i) => i.code === 'uht')).toEqual([]);
    const used = new Set(matrix.files.flatMap((f) => [...f.content.matchAll(/Units="([^"]*)"/g)].map((m) => m[1])));
    expect([...used].sort()).toEqual([...VERIFIED_UNITS].sort());
  });
});

describe('UHT-Regeln: Engine-Funktionen, die es in UE 5.8 nicht gibt', () => {
  it('meldet IsMovable, wie es der echte Build getan hat (C2039)', () => {
    const found = checkUhtRules('void X()\n{\n\tif (!Mesh->IsMovable())\n\t{\n\t}\n}');
    expect(found).toHaveLength(1);
    expect(found[0]?.line).toBe(3);
    expect(found[0]?.message).toContain('IsMovable() gibt es in UE 5.8 nicht');
  });

  it('kommt in keiner Kombination der Testmatrix vor', () => {
    expect(matrix.files.filter((f) => f.content.includes('IsMovable(')).map((f) => f.path)).toEqual([]);
  });
});
