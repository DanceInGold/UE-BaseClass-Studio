import { describe, expect, it } from 'vitest';
import { catalog, project } from './helpers.js';
import { generateProject } from '../src/generator.js';
import { projectPath, type PlanAction } from '../src/plan.js';
import { addRedirects, backupDir, planWrite, scriptPath, sourceCandidates, trackReplacement } from '../src/replace.js';
import { createClass } from '../src/rules.js';
import type { Project, Workspace, WorkspaceCppClass } from '../src/types.js';

const target = { module: 'SpaceGame', folder: 'Systems' };
const BACKUP = 'Saved/BaseClassStudio/Replaced/20261211-010000';
const disk = (entries: Record<string, string>) => (path: string) => entries[path];
const kinds = (actions: PlanAction[]) => actions.map((a) => `${a.kind}:${a.path}`);
const workspace = (...cppClasses: WorkspaceCppClass[]): Workspace => ({ format: 'bcs-workspace', version: 1, project: 'SpaceGame', engineVersion: '5.8', modules: ['SpaceGame'], levels: [], blueprints: [], widgets: [], cppClasses });
const cpp = (name: string, header: string, extra: Partial<WorkspaceCppClass> = {}): WorkspaceCppClass => ({ name, kind: 'ActorComponent', include: header.split('/').slice(2).join('/'), module: 'SpaceGame', properties: [], header, ...extra });
const inFolder = (p: Project): Project => ({ ...p, folder: 'Systems' });

const FOREIGN_HEADER = '#pragma once\n#include "CoreMinimal.h"\n#include "Components/ActorComponent.h"\n#include "ShipMover.generated.h"\n\nUCLASS(meta=(BlueprintSpawnableComponent))\nclass SPACEGAME_API UShipMover : public UActorComponent\n{\n\tGENERATED_BODY()\n};\n';

describe('Core Redirects in DefaultEngine.ini', () => {
  // Dieselben Fälle prüft das Plugin in Private/Tests/BcsStampTest.cpp (BaseClassStudio.FilePlan.Redirects).
  const aToB = { from: '/Script/Demo.A', to: '/Script/Demo.B' };
  const line = (a: string, b: string) => `+ClassRedirects=(OldName="/Script/Demo.${a}",NewName="/Script/Demo.${b}")`;

  it('legt Datei und Abschnitt an', () => {
    expect(addRedirects(undefined, [aToB])).toBe(`[CoreRedirects]\n${line('A', 'B')}\n`);
  });

  it('hängt einen fehlenden Abschnitt an und behält CRLF', () => {
    expect(addRedirects('[/Script/EngineSettings.GameMapsSettings]\r\nGameDefaultMap=/Game/Map\r\n', [aToB])).toBe(
      `[/Script/EngineSettings.GameMapsSettings]\r\nGameDefaultMap=/Game/Map\r\n\r\n[CoreRedirects]\r\n${line('A', 'B')}\r\n`,
    );
  });

  it('schreibt in den vorhandenen Abschnitt, vor den nächsten', () => {
    expect(addRedirects(`[CoreRedirects]\n${line('X', 'Y')}\n\n[Other]\nKey=1\n`, [aToB])).toBe(`[CoreRedirects]\n${line('X', 'Y')}\n${line('A', 'B')}\n\n[Other]\nKey=1\n`);
  });

  it('trägt nichts doppelt ein und biegt Ketten um', () => {
    const once = addRedirects(undefined, [aToB]);
    expect(addRedirects(once, [aToB])).toBe(once);
    expect(addRedirects(once, [{ from: '/Script/Demo.B', to: '/Script/Demo.C' }])).toBe(`[CoreRedirects]\n${line('A', 'C')}\n${line('B', 'C')}\n`);
  });

  it('schreibt Klassenpfade ohne Präfix', () => {
    expect(scriptPath('SpaceGame', 'UShipMover')).toBe('/Script/SpaceGame.ShipMover');
    expect(scriptPath('SpaceGame', 'AStation')).toBe('/Script/SpaceGame.Station');
  });

  it('benennt die Sicherung nach dem Zeitpunkt', () => {
    expect(backupDir(new Date(2026, 11, 11, 1, 2, 3))).toBe('Saved/BaseClassStudio/Replaced/20261211-010203');
    expect(sourceCandidates('Source/SpaceGame/Public/Ship/Mover.h')).toEqual(['Source/SpaceGame/Public/Ship/Mover.cpp', 'Source/SpaceGame/Private/Ship/Mover.cpp']);
  });
});

describe('Vorhandene Klasse ersetzen (Generator)', () => {
  it('meldet eine früher erzeugte eigene Klasse nicht mehr als Konflikt', () => {
    const p = inFolder(project(createClass(catalog, 'health', 'HealthComponent')));
    const r = generateProject(catalog, p, workspace(cpp('UHealthComponent', 'Source/SpaceGame/Systems/HealthComponent.h', { bcsOwned: true })));
    expect(r.issues.filter((i) => i.severity === 'error')).toEqual([]);
    expect(r.replacements).toEqual([]);
  });

  it('räumt eine eigene Klasse aus dem alten Zielordner mit weg', () => {
    const p = inFolder(project(createClass(catalog, 'health', 'HealthComponent')));
    const r = generateProject(catalog, p, workspace(cpp('UHealthComponent', 'Source/SpaceGame/Old/HealthComponent.h', { bcsOwned: true })));
    expect(r.replacements).toEqual([{ className: 'HealthComponent', newClass: 'UHealthComponent', newModule: 'SpaceGame', oldClass: 'UHealthComponent', oldModule: 'SpaceGame', oldHeader: 'Source/SpaceGame/Old/HealthComponent.h' }]);
  });

  it('verlangt die Auswahl, bevor eine fremde Klasse gleichen Namens ersetzt wird', () => {
    const ws = workspace(cpp('UShipMover', 'Source/SpaceGame/Ship/ShipMover.h'));
    const spec = createClass(catalog, 'health', 'ShipMover');
    const blocked = generateProject(catalog, inFolder(project(spec)), ws);
    expect(blocked.issues.find((i) => i.severity === 'error')?.message).toMatch(/^UShipMover gibt es im Projekt schon \(Source\/SpaceGame\/Ship\/ShipMover.h\)\. Unter „Ersetzt vorhandene Klasse“/);
    expect(blocked.replacements).toEqual([]);

    const allowed = generateProject(catalog, inFolder(project({ ...spec, replaces: 'UShipMover' })), ws);
    expect(allowed.issues.filter((i) => i.severity === 'error')).toEqual([]);
    expect(allowed.replacements).toMatchObject([{ oldClass: 'UShipMover', newClass: 'UShipMover', oldHeader: 'Source/SpaceGame/Ship/ShipMover.h' }]);
  });

  it('ersetzt eine Klasse mit anderem Namen und warnt bei anderem Grundtyp', () => {
    const ws = workspace(cpp('UShipMover', 'Source/SpaceGame/Ship/ShipMover.h'), cpp('AStation', 'Source/SpaceGame/Station.h', { kind: 'Actor' }));
    const r = generateProject(catalog, inFolder(project({ ...createClass(catalog, 'health', 'HealthComponent'), replaces: 'UShipMover' })), ws);
    expect(r.replacements).toMatchObject([{ oldClass: 'UShipMover', newClass: 'UHealthComponent' }]);
    expect(r.issues.some((i) => i.severity === 'info' && i.message.includes('Core Redirect'))).toBe(true);

    const mismatch = generateProject(catalog, inFolder(project({ ...createClass(catalog, 'health', 'HealthComponent'), replaces: 'AStation' })), ws);
    expect(mismatch.issues.some((i) => i.severity === 'warning' && i.message.startsWith('AStation ist ein Actor'))).toBe(true);
  });

  it('meldet fehlende und doppelt ersetzte Klassen', () => {
    const ws = workspace(cpp('UShipMover', 'Source/SpaceGame/Ship/ShipMover.h'));
    const gone = generateProject(catalog, project({ ...createClass(catalog, 'health', 'HealthComponent'), replaces: 'UWeg' }), ws);
    expect(gone.issues.some((i) => i.severity === 'warning' && i.message.startsWith('UWeg gibt es im Projekt nicht'))).toBe(true);
    expect(gone.replacements).toEqual([]);

    const twice = generateProject(catalog, project({ ...createClass(catalog, 'health', 'HealthComponent'), replaces: 'UShipMover' }, { ...createClass(catalog, 'power', 'PowerCoreComponent'), replaces: 'UShipMover' }), ws);
    expect(twice.issues.some((i) => i.severity === 'error' && i.message === 'UShipMover wird schon von HealthComponent ersetzt.')).toBe(true);
  });
});

describe('Vorhandene Klasse ersetzen (Plan)', () => {
  const gen = (name: string, replaces?: string) => generateProject(catalog, inFolder(project({ ...createClass(catalog, 'health', name), ...(replaces ? { replaces } : {}) }))).files;

  it('verschiebt eine fremde Klasse am selben Ort und legt die neue an, ohne Redirect', () => {
    const files = gen('ShipMover');
    const header = 'Source/SpaceGame/Systems/ShipMover.h';
    const source = 'Source/SpaceGame/Systems/ShipMover.cpp';
    const plan = planWrite(files, target, disk({ [header]: FOREIGN_HEADER, [source]: '#include "ShipMover.h"\n' }), {
      backupDir: BACKUP,
      replacements: [{ className: 'ShipMover', newClass: 'UShipMover', newModule: 'SpaceGame', oldClass: 'UShipMover', oldModule: 'SpaceGame', oldHeader: header }],
    });
    expect(plan.actions.slice(0, 2)).toEqual([
      { kind: 'removeFile', path: header, backup: `${BACKUP}/${header}` },
      { kind: 'removeFile', path: source, backup: `${BACKUP}/${source}` },
    ]);
    expect(plan.actions.find((a) => a.path === header && a.kind !== 'removeFile')).toEqual({ kind: 'createFile', path: header });
    expect(plan.actions.some((a) => a.kind === 'addRedirect')).toBe(false);
    expect(plan.needsFullBuild).toBe(true);
  });

  it('nimmt beim Umbenennen einer eigenen Klasse die Base mit und trägt einen Redirect ein', () => {
    const old = generateProject(catalog, inFolder(project(createClass(catalog, 'health', 'HullComponent')))).files;
    const existing = Object.fromEntries(old.map((f) => [projectPath(target, f), f.content]));
    existing['Source/SpaceGame/Systems/Generated/Fremd.h'] = '#pragma once\n';
    const plan = planWrite(gen('HealthComponent', 'UHullComponent'), target, disk(existing), {
      backupDir: BACKUP,
      replacements: [{ className: 'HealthComponent', newClass: 'UHealthComponent', newModule: 'SpaceGame', oldClass: 'UHullComponent', oldModule: 'SpaceGame', oldHeader: 'Source/SpaceGame/Systems/HullComponent.h' }],
    });
    expect(kinds(plan.actions.filter((a) => a.kind === 'removeFile'))).toEqual([
      'removeFile:Source/SpaceGame/Systems/HullComponent.h',
      'removeFile:Source/SpaceGame/Systems/HullComponent.cpp',
      'removeFile:Source/SpaceGame/Systems/Generated/HullComponentBase.h',
      'removeFile:Source/SpaceGame/Systems/Generated/HullComponentBase.cpp',
    ]);
    expect(plan.actions.at(-1)).toEqual({ kind: 'addRedirect', path: 'Config/DefaultEngine.ini', from: '/Script/SpaceGame.HullComponent', to: '/Script/SpaceGame.HealthComponent' });
    // Gemeinsame Typen gehören allen Klassen und werden überschrieben, nicht verschoben.
    expect(plan.actions.find((a) => a.path.endsWith('BCS_SharedTypes.h'))?.kind).toBe('overwriteFile');
  });

  it('findet die .cpp unter Private/ oder per Suche und lässt vorhandene Redirects in Ruhe', () => {
    const header = 'Source/SpaceGame/Public/Ship/ShipMover.h';
    const replacements = [{ className: 'HealthComponent', newClass: 'UHealthComponent', newModule: 'SpaceGame', oldClass: 'UShipMover', oldModule: 'SpaceGame', oldHeader: header }];
    const ini = addRedirects(undefined, [{ from: '/Script/SpaceGame.ShipMover', to: '/Script/SpaceGame.HealthComponent' }]);
    const privatePlan = planWrite(gen('HealthComponent'), target, disk({ [header]: FOREIGN_HEADER, 'Source/SpaceGame/Private/Ship/ShipMover.cpp': '//\n', 'Config/DefaultEngine.ini': ini }), { backupDir: BACKUP, replacements });
    expect(kinds(privatePlan.actions.filter((a) => a.kind === 'removeFile'))).toEqual([`removeFile:${header}`, 'removeFile:Source/SpaceGame/Private/Ship/ShipMover.cpp']);
    expect(privatePlan.actions.some((a) => a.kind === 'addRedirect')).toBe(false);

    const elsewhere = 'Source/SpaceGame/Impl/ShipMover.cpp';
    const found = planWrite(gen('HealthComponent'), target, disk({ [header]: FOREIGN_HEADER, [elsewhere]: '//\n' }), { backupDir: BACKUP, replacements, find: () => [elsewhere] });
    expect(found.actions.some((a) => a.kind === 'removeFile' && a.path === elsewhere)).toBe(true);
    expect(() => planWrite(gen('HealthComponent'), target, disk({ [header]: FOREIGN_HEADER }), { backupDir: BACKUP, replacements, find: () => [elsewhere, 'Source/SpaceGame/X/ShipMover.cpp'] })).toThrow(/mehrere ShipMover.cpp/);
  });

  it('verschiebt keine Datei mit weiteren Typen und nichts außerhalb des Moduls', () => {
    const header = 'Source/SpaceGame/Ship/ShipMover.h';
    const base = { className: 'HealthComponent', newClass: 'UHealthComponent', newModule: 'SpaceGame', oldClass: 'UShipMover', oldModule: 'SpaceGame' };
    const shared = `${FOREIGN_HEADER}\nUSTRUCT(BlueprintType)\nstruct FMoverData { GENERATED_BODY() };\n`;
    expect(() => planWrite(gen('HealthComponent'), target, disk({ [header]: shared }), { backupDir: BACKUP, replacements: [{ ...base, oldHeader: header }] })).toThrow(/weitere Typen/);
    expect(() => planWrite(gen('HealthComponent'), target, disk({}), { backupDir: BACKUP, replacements: [{ ...base, oldHeader: 'Config/../Source/SpaceGame/X.h' }] })).toThrow(/nicht im Modul/);
    expect(() => planWrite(gen('HealthComponent'), target, disk({}), { backupDir: BACKUP, replacements: [{ ...base, oldHeader: 'Source/Other/X.h' }] })).toThrow(/nicht im Modul/);
    expect(() => planWrite(gen('HealthComponent'), target, disk({ [header]: '#pragma once\nclass UAnderes;\n' }), { backupDir: BACKUP, replacements: [{ ...base, oldHeader: header }] })).toThrow(/enthält die Klasse UShipMover nicht/);
  });
});

describe('Umbenennen merkt sich die alte Klasse (App)', () => {
  const ws = workspace(cpp('UHullComponent', 'Source/SpaceGame/Systems/HullComponent.h', { bcsOwned: true }), cpp('UFremd', 'Source/SpaceGame/Fremd.h'));
  const hull = createClass(catalog, 'health', 'HullComponent');

  it('setzt replaces beim ersten Umbenennen und hebt es beim Zurückbenennen auf', () => {
    const renamed = trackReplacement(hull, { ...hull, name: 'HullComponen' }, ws);
    expect(renamed.replaces).toBe('UHullComponent');
    const further = trackReplacement(renamed, { ...renamed, name: 'HealthComponent' }, ws);
    expect(further.replaces).toBe('UHullComponent');
    expect(trackReplacement(further, { ...further, name: 'HullComponent' }, ws).replaces).toBeUndefined();
  });

  it('greift auch beim Wechsel des Präfixes, aber nicht bei fremden oder neuen Klassen', () => {
    expect(trackReplacement(hull, { ...hull, baseType: 'Actor' }, ws).replaces).toBe('UHullComponent');
    const fresh = createClass(catalog, 'health', 'Neu');
    expect(trackReplacement(fresh, { ...fresh, name: 'Neu2' }, ws).replaces).toBeUndefined();
    const fremd = createClass(catalog, 'health', 'Fremd');
    expect(trackReplacement(fremd, { ...fremd, name: 'Fremd2' }, ws).replaces).toBeUndefined();
    expect(trackReplacement(hull, { ...hull, name: 'X' }, null).replaces).toBeUndefined();
  });
});
