import { describe, expect, it } from 'vitest';
import { catalog, exampleProject, exampleWorkspace, project } from './helpers.js';
import { generateProject } from '../src/generator.js';
import { buildGraph, layoutGraph } from '../src/graph.js';
import { checkPlacement, placementTargets, plannedBlueprints, togglePlacement } from '../src/placement.js';
import { createClass, enableFeature, setParam } from '../src/rules.js';

describe('Klassen-Graph (FR-S07)', () => {
  const graph = buildGraph(catalog, exampleProject, exampleWorkspace);

  it('zeigt jede Klasse des Arbeitsstands und gelesenes C++', () => {
    expect(graph.nodes.map((n) => `${n.kind} ${n.label}`)).toEqual([
      'generated UShipRadarComponent',
      'generated UTurretComponent',
      'generated URadarDisplayWidget',
      'generated UShipDriveComponent',
      'cpp UCargoHoldComponent',
    ]);
    const radar = graph.nodes[0]!;
    expect(radar.index).toBe(0);
    expect(radar.preset).toBe('Radar');
    expect(radar.outputs).toContain('HostileCount');
  });

  it('verbindet Leser mit ihrer Quelle, per Event oder Timer', () => {
    expect(graph.edges).toEqual([
      { from: 'gen:ShipRadarComponent', to: 'gen:TurretComponent', via: 'event', find: 'owner', fields: ['HostileCount', 'NearestDistance'] },
      { from: 'gen:ShipRadarComponent', to: 'gen:RadarDisplayWidget', via: 'event', find: 'owner', fields: expect.any(Array) },
      { from: 'cpp:UCargoHoldComponent', to: 'gen:ShipDriveComponent', via: 'timer', find: 'owner', fields: ['CargoMass'] },
    ]);
  });

  it('zeigt eine Quelle, die es nicht mehr gibt, als fehlend', () => {
    const reader = setParam(createClass(catalog, 'display', 'HudWidget'), 'consume', 'source', 'gen:Weg');
    const g = buildGraph(catalog, project(reader));
    expect(g.nodes.map((n) => `${n.kind} ${n.label}`)).toEqual(['generated UHudWidget', 'missing Weg']);
    expect(g.edges[0]).toMatchObject({ from: 'missing:gen:Weg', to: 'gen:HudWidget' });
  });

  it('ordnet Quellen links von ihren Lesern an', () => {
    expect(layoutGraph(graph)).toEqual([
      ['gen:ShipRadarComponent', 'cpp:UCargoHoldComponent'],
      ['gen:TurretComponent', 'gen:RadarDisplayWidget', 'gen:ShipDriveComponent'],
    ]);
  });

  it('kommt mit Ketten und Kreisen zurecht', () => {
    const chain = { nodes: ['a', 'b', 'c', 'd'].map((id) => ({ id, label: id, kind: 'generated' as const, outputs: [] })), edges: [] as { from: string; to: string; via: 'event'; find: string; fields: string[] }[] };
    const edge = (from: string, to: string) => ({ from, to, via: 'event' as const, find: 'owner', fields: [] });
    chain.edges = [edge('a', 'b'), edge('b', 'c'), edge('a', 'c')];
    expect(layoutGraph(chain)).toEqual([['a', 'd'], ['b'], ['c']]);

    chain.edges = [edge('a', 'b'), edge('b', 'a'), edge('b', 'c')];
    const columns = layoutGraph(chain);
    expect(columns.flat().sort()).toEqual(['a', 'b', 'c', 'd']);
    expect(columns.every((c) => c.length > 0)).toBe(true);
  });
});

describe('Platzierung (FR-A04)', () => {
  const radar = exampleProject.classes.find((c) => c.name === 'ShipRadarComponent')!;
  const turret = exampleProject.classes.find((c) => c.name === 'TurretComponent')!;
  const widget = exampleProject.classes.find((c) => c.name === 'RadarDisplayWidget')!;
  const ship = '/Game/Ships/BP_PlayerShip';

  it('bietet Components die Actor-Blueprints und Widgets die Widget-Blueprints an', () => {
    expect(placementTargets(radar, exampleWorkspace).map((t) => t.name)).toEqual(exampleWorkspace.blueprints.map((b) => b.name));
    expect(placementTargets(widget, exampleWorkspace).map((t) => t.name)).toEqual(exampleWorkspace.widgets.map((w) => w.name));
    expect(placementTargets(createClass(catalog, 'radar', 'RadarStation', 'Actor'), exampleWorkspace)).toEqual([]);
    expect(placementTargets(radar, undefined)).toEqual([]);
  });

  it('erkennt, wo die Klasse laut Workspace schon hängt', () => {
    const workspace = structuredClone(exampleWorkspace);
    workspace.blueprints[0]!.components.push({ name: 'Radar', class: 'UShipRadarComponent' });
    workspace.widgets[1]!.parent = 'URadarDisplayWidget';
    expect(placementTargets(radar, workspace).filter((t) => t.present).map((t) => t.name)).toEqual([workspace.blueprints[0]!.name]);
    expect(placementTargets(widget, workspace).filter((t) => t.present).map((t) => t.name)).toEqual(['WBP_RadarScreen']);
  });

  it('merkt sich die Planung an der Klasse und räumt sie wieder weg', () => {
    const path = exampleWorkspace.blueprints[0]!.path;
    const planned = togglePlacement(togglePlacement(radar, path, true), path, true);
    expect(plannedBlueprints(planned)).toEqual([path]);
    expect(togglePlacement(planned, path, false)).toEqual(radar);
    expect('placement' in togglePlacement(planned, path, false)).toBe(false);
  });

  it('ändert den erzeugten Code nicht', () => {
    const path = exampleWorkspace.blueprints[0]!.path;
    const before = generateProject(catalog, exampleProject, exampleWorkspace);
    const after = generateProject(catalog, { ...exampleProject, classes: exampleProject.classes.map((c) => togglePlacement(c, c.baseType === 'UserWidget' ? exampleWorkspace.widgets[0]!.path : path, true)) }, exampleWorkspace);
    expect(after.files).toEqual(before.files);
    expect(after.issues).toEqual([]);
  });

  it('warnt, wenn ein eingeplanter Blueprint fehlt', () => {
    const p = project(togglePlacement(radar, '/Game/Ships/BP_Gone', true));
    expect(checkPlacement(p, exampleWorkspace).map((i) => i.message)).toEqual(['Platzierung: BP_Gone gibt es im Projekt nicht (mehr) oder passt nicht zum Grundtyp.']);
    // Ohne Workspace lässt sich das nicht beurteilen.
    expect(checkPlacement(p, undefined)).toEqual([]);
  });

  it('warnt, wenn die Quelle am selben Actor gesucht wird, dort aber nicht eingeplant ist', () => {
    const [a, b] = exampleWorkspace.blueprints.map((x) => x.path) as [string, string];
    expect(a).toBe(ship);
    const p = project(togglePlacement(radar, a, true), togglePlacement(togglePlacement(turret, a, true), b, true));
    const issues = generateProject(catalog, p, exampleWorkspace).issues.filter((i) => i.code === 'placement');
    expect(issues).toEqual([
      { severity: 'warning', code: 'placement', className: 'TurretComponent', featureId: 'consume', message: 'Platzierung: TurretComponent sucht ShipRadarComponent am selben Actor, aber an BP_EnemyFrigate ist ShipRadarComponent nicht eingeplant.' },
    ]);

    // Sucht der Leser per Tag, darf die Quelle woanders hängen.
    const byTag = project(p.classes[0]!, setParam(p.classes[1]!, 'consume', 'find', 'tag'));
    expect(checkPlacement(byTag, exampleWorkspace)).toEqual([]);
    // Ist die Quelle noch nirgends eingeplant, gibt es nichts zu vergleichen.
    expect(checkPlacement(project(radar, p.classes[1]!), exampleWorkspace)).toEqual([]);
  });

  it('lässt sich mit eingeschaltetem Lesen neu anlegen', () => {
    const fresh = enableFeature(catalog, createClass(catalog, 'weapon', 'Gun'), 'consume').spec;
    expect(checkPlacement(project(fresh), exampleWorkspace)).toEqual([]);
  });
});
