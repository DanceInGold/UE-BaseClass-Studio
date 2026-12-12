import { describe, expect, it } from 'vitest';
import { catalog, exampleProject, exampleWorkspace } from './helpers.js';
import { generateProject } from '../src/generator.js';
import { buildGraph } from '../src/graph.js';
import { planAt } from '../src/plan.js';
import { stampContent } from '../src/stamp.js';
import { diskState, markWritten, mergeProjects, mergeStatus, untrackedClasses, recordedStatus, SHARED_FILE, stampReasons, updateGroup } from '../src/status.js';
import type { ClassStamp, Project } from '../src/types.js';

const result = generateProject(catalog, exampleProject, exampleWorkspace);
const names = exampleProject.classes.map((c) => c.name);

function written(project: Project, patch?: (s: ClassStamp, name: string) => ClassStamp): Project {
  const state = markWritten(project, result, names);
  if (patch) for (const n of Object.keys(state.classes)) state.classes[n] = patch(state.classes[n]!, n);
  return { ...project, written: state };
}

describe('Projektübersicht: Status pro Klasse', () => {
  it('liefert einen Fingerabdruck pro Klasse, passend zum Kopfkommentar', () => {
    const stamp = result.stamps!['TurretComponent']!;
    expect(stamp.preset.id).toBe('turret');
    expect(Object.keys(stamp.features)).toContain('tu_core');
    const base = result.files.find((f) => f.className === 'TurretComponent' && f.path.endsWith('.h') && f.owner === 'tool')!;
    expect(base.content.split('\n')[0]).toContain(`input ${stamp.input}`);
  });

  it('ohne Vermerk ist der Stand unbekannt, mit frischem Vermerk aktuell', () => {
    expect(recordedStatus(catalog, exampleProject, result).every((s) => s.state === 'unknown')).toBe(true);
    expect(recordedStatus(catalog, written(exampleProject), result).every((s) => s.state === 'current')).toBe(true);
  });

  it('nennt Preset- und Bausteinversion, Generator und Einstellungen als Grund', () => {
    const old = written(exampleProject, (s, n) =>
      n === 'TurretComponent'
        ? { ...s, tool: '0.0.9', input: 'x', preset: { ...s.preset, version: s.preset.version - 1 }, features: { ...s.features, tu_core: s.features['tu_core']! - 1, weg: 1 }, settings: 'y' }
        : s,
    );
    const st = recordedStatus(catalog, old, result).find((s) => s.name === 'TurretComponent')!;
    expect(st.state).toBe('outdated');
    expect(st.reasons[0]).toMatch(/^Generator 0\.0\.9 → /);
    expect(st.reasons.some((r) => /^Preset .+ v\d+ → v\d+$/.test(r))).toBe(true);
    expect(st.reasons.some((r) => /^Baustein .+ v\d+ → v\d+$/.test(r))).toBe(true);
    expect(st.reasons).toContain('Baustein weg entfernt');
    expect(st.reasons).toContain('Einstellungen geändert');
  });

  it('eine neue Klasse ohne Vermerk gilt als noch nicht geschrieben', () => {
    const p = written(exampleProject);
    const { TurretComponent: _t, ...rest } = p.written!.classes;
    const st = recordedStatus(catalog, { ...p, written: { ...p.written!, classes: rest } }, result);
    expect(st.find((s) => s.name === 'TurretComponent')!.state).toBe('new');
  });

  it('die Platte gewinnt: abweichende Dateien sind veraltet, fehlende neu', () => {
    const files = result.files.map((f) => ({ ...f, path: `Source/SpaceGame/${f.path}` }));
    const disk = new Map(files.map((f) => [f.path, f.content]));
    const turret = files.find((f) => f.className === 'TurretComponent' && f.owner === 'tool')!;
    disk.set(turret.path, stampContent(turret.content.replace('Do not edit', 'Old')));
    for (const f of files.filter((f) => f.className === 'DetectionDisplayWidget')) disk.delete(f.path);
    const plan = planAt(files, (p) => disk.get(p));
    const ds = diskState(files, plan.actions);
    expect(ds.shared).toBe('unchanged');
    const st = mergeStatus(recordedStatus(catalog, written(exampleProject), result), ds);
    expect(st.find((s) => s.name === 'TurretComponent')!.state).toBe('outdated');
    expect(st.find((s) => s.name === 'DetectionDisplayWidget')!.state).toBe('new');
    expect(st.find((s) => s.name === 'ShipDetectionComponent')!.state).toBe('current');
    expect(SHARED_FILE).toMatch(/\.h$/);
  });
});

describe('Projektübersicht: abhängige Klassen', () => {
  const graph = buildGraph(catalog, exampleProject, exampleWorkspace);
  const outdated = names.map((name) => ({ name, state: 'outdated' as const, reasons: [] }));

  it('nimmt veraltete Leser und Quellen mit', () => {
    const g = updateGroup(exampleProject, graph, outdated, ['TurretComponent']);
    expect(g.names).toEqual(['ShipDetectionComponent', 'TurretComponent', 'DetectionDisplayWidget']);
    expect(g.added).toEqual([
      { name: 'ShipDetectionComponent', because: 'TurretComponent liest Werte von dieser Klasse' },
      { name: 'DetectionDisplayWidget', because: 'liest Werte von ShipDetectionComponent' },
    ]);
  });

  it('lässt aktuelle Klassen weg', () => {
    const st = outdated.map((s) => (s.name === 'DetectionDisplayWidget' ? { ...s, state: 'current' as const } : s));
    expect(updateGroup(exampleProject, graph, st, ['ShipDetectionComponent']).names).toEqual(['ShipDetectionComponent', 'TurretComponent']);
  });

  it('gelesenes C++ zieht nichts mit', () => {
    expect(updateGroup(exampleProject, graph, outdated, ['ShipDriveComponent']).names).toEqual(['ShipDriveComponent']);
  });
});

describe('Arbeitsstand zusammenführen', () => {
  const [a, b, c] = exampleProject.classes;
  const base: Project = { ...exampleProject, classes: [a!], folder: 'Systems' };
  const other: Project = { ...exampleProject, classes: [{ ...a!, baseType: 'ActorComponent' }, b!, c!], written: markWritten({ ...exampleProject, classes: [b!] }, result, [b!.name]) };

  it('keep: ergänzt fehlende Klassen, vorhandene bleiben, Vermerke wandern mit', () => {
    const r = mergeProjects(base, other, 'keep');
    expect(r.added).toEqual([b!.name, c!.name]);
    expect(r.project.classes[0]).toEqual(a);
    expect(r.project.folder).toBe('Systems');
    expect(Object.keys(r.project.written!.classes)).toEqual([b!.name]);
  });

  it('replace: gleichnamige Klassen kommen aus der zweiten Datei', () => {
    const r = mergeProjects(base, other, 'replace');
    expect(r.replaced).toEqual([a!.name]);
    expect(r.project.classes[0]!.baseType).toBe('ActorComponent');
  });

  it('findet vom Tool angelegte Klassen im Projekt, die im Arbeitsstand fehlen', () => {
    const ws = { ...exampleWorkspace, cppClasses: [...exampleWorkspace.cppClasses, { name: `U${b!.name}`, kind: b!.baseType, include: '', module: 'SpaceGame', properties: [], bcsOwned: true }, { name: 'UFremd', kind: 'ActorComponent' as const, include: '', module: 'SpaceGame', properties: [] }] };
    expect(untrackedClasses(base, ws).map((x) => x.name)).toEqual([`U${b!.name}`]);
    expect(untrackedClasses(exampleProject, ws)).toEqual([]);
  });
});
