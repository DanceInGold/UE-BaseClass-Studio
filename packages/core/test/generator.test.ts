import { describe, expect, it } from 'vitest';
import { join } from 'node:path';
import { catalog, exampleProject, exampleWorkspace, project, SNAPSHOTS } from './helpers.js';
import { generateProject, listSources, listValueOptions, floatLiteral } from '../src/generator.js';
import { createClass, enableFeature, disableFeature, setParam } from '../src/rules.js';
import { buildMatrixProject } from '../src/matrix.js';
import { BASE_TYPES } from '../src/types.js';
import type { GeneratedFile } from '../src/types.js';

const file = (files: GeneratedFile[], path: string): string => {
  const f = files.find((x) => x.path === path);
  if (!f) throw new Error(`${path} fehlt, vorhanden: ${files.map((x) => x.path).join(', ')}`);
  return f.content;
};
const errors = (r: { issues: { severity: string }[] }) => r.issues.filter((i) => i.severity === 'error');

describe('Snapshots', () => {
  for (const p of catalog.presets) {
    it(`Preset ${p.id}, Standardauswahl`, async () => {
      const r = generateProject(catalog, project(createClass(catalog, p.id)));
      expect(errors(r)).toEqual([]);
      for (const f of r.files) await expect(f.content).toMatchFileSnapshot(join(SNAPSHOTS, `preset-${p.id}`, f.path));
    });
  }

  it('Beispielprojekt SpaceGame (vier Klassen, verbunden)', async () => {
    const r = generateProject(catalog, exampleProject, exampleWorkspace);
    expect(errors(r)).toEqual([]);
    expect(r.issues).toEqual([]);
    for (const f of r.files) await expect(f.content).toMatchFileSnapshot(join(SNAPSHOTS, 'example-spacegame', f.path));
  });

  it('Waffe mit Replikation', async () => {
    let spec = createClass(catalog, 'weapon', 'NetTurretComponent');
    for (const id of ['sys_health', 'rep', 'rotate', 'decide']) spec = enableFeature(catalog, spec, id).spec;
    spec = setParam(spec, 'decide', 'value', 'own:Ammo');
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    for (const f of r.files) await expect(f.content).toMatchFileSnapshot(join(SNAPSHOTS, 'weapon-replicated', f.path));
  });

  it('Health mit allen Funktionen und Replikation', async () => {
    let spec = createClass(catalog, 'health', 'ShipHealthComponent');
    for (const id of ['h_collision', 'h_repair', 'sys_state', 'rep']) spec = enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    for (const f of r.files) await expect(f.content).toMatchFileSnapshot(join(SNAPSHOTS, 'health-full-replicated', f.path));
  });
});

describe('Preset Health', () => {
  const gen = (ids: string[], off: string[] = []) => {
    let spec = createClass(catalog, 'health', 'HullHealthComponent');
    for (const id of ids) spec = enableFeature(catalog, spec, id).spec;
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return {
      h: file(r.files, 'Generated/HullHealthComponentBase.h'),
      cpp: file(r.files, 'Generated/HullHealthComponentBase.cpp'),
      shared: file(r.files, 'Generated/BCS_SharedTypes.h'),
    };
  };

  it('verträgt sich nicht mit dem Systembaustein Schaden', () => {
    const r = enableFeature(catalog, createClass(catalog, 'health'), 'sys_health');
    expect(r.blocked).toBeTruthy();
  });

  it('nimmt Panzerung komplett heraus, wenn sie aus ist', () => {
    const { shared, cpp } = gen([], ['h_armor']);
    expect(shared).not.toContain('Armor');
    expect(cpp).not.toContain('Armor');
    expect(shared).toContain('float HealthRatioAtOrBelow');
  });

  it('legt Ersatz-Kollision nur mit dem Baustein an und erkennt Treffer darauf', () => {
    expect(gen([]).cpp).not.toContain('CollisionProxies');
    const { cpp, shared } = gen(['h_collision']);
    expect(shared).toContain('TObjectPtr<UStaticMesh> CollisionMesh');
    expect(cpp).toContain('CreateCollisionProxies();');
    expect(cpp).toContain('Proxy == Component');
  });

  it('meldet den Tod an die Systembasis, wenn Zustand aktiv ist', () => {
    expect(gen([]).cpp).not.toContain('EShipSystemState');
    expect(gen(['sys_state']).cpp).toContain('SetState(EShipSystemState::Damaged);');
  });

  it('repliziert den Zonen-Zustand und frischt Clients per OnRep auf', () => {
    const { h, cpp } = gen(['rep']);
    expect(h).toContain('ReplicatedUsing=OnRep_ZoneStates');
    expect(cpp).toContain('DOREPLIFETIME(UHullHealthComponentBase, ZoneStates);');
    expect(cpp).toContain('void UHullHealthComponentBase::OnRep_ZoneStates()');
  });

  it('ist zur Laufzeit per Konsole testbar, außer in Shipping-Builds', () => {
    const { cpp, h } = gen(['h_repair']);
    for (const cmd of ['List', 'Damage', 'Kill', 'Repair', 'Debug']) expect(cpp).toContain(`TEXT("bcs.HullHealth.${cmd}")`);
    expect(cpp).toContain('#if !UE_BUILD_SHIPPING');
    expect(h).toContain('void LogZones() const;');
    expect(gen([]).cpp).not.toContain('bcs.HullHealth.Repair');
    expect(gen([], ['h_debug']).cpp).not.toContain('bcs.HullHealth');
  });

  it('nimmt Panzerung in die Reparatur auf, wenn sie aktiv ist', () => {
    expect(gen(['h_repair']).h).toContain('void RepairZone(FName Zone, float HealthAmount, float ArmorAmount);');
    expect(gen(['h_repair'], ['h_armor']).h).toContain('void RepairZone(FName Zone, float HealthAmount);');
  });
});

describe('Dateien und Konventionen (FR-G01 bis FR-G03)', () => {
  const r = generateProject(catalog, project(createClass(catalog, 'radar', 'ShipRadarComponent')));

  it('erzeugt Base, eigene Klasse und gemeinsamen Header', () => {
    expect(r.files.map((f) => `${f.owner}:${f.path}`)).toEqual([
      'tool:Generated/ShipRadarComponentBase.h',
      'tool:Generated/ShipRadarComponentBase.cpp',
      'user:ShipRadarComponent.h',
      'user:ShipRadarComponent.cpp',
      'tool:Generated/BCS_SharedTypes.h',
    ]);
  });

  it('nutzt Präfix, Export-Makro und abstrakte Base', () => {
    const h = file(r.files, 'Generated/ShipRadarComponentBase.h');
    expect(h).toContain('UCLASS(Abstract)\nclass SPACEGAME_API UShipRadarComponentBase : public USceneComponent');
    expect(h).toContain('#include "ShipRadarComponentBase.generated.h"');
    const user = file(r.files, 'ShipRadarComponent.h');
    expect(user).toContain('class SPACEGAME_API UShipRadarComponent : public UShipRadarComponentBase');
    expect(user).toContain('meta=(BlueprintSpawnableComponent)');
  });

  it('legt die Daten-Struct im gemeinsamen Header an (FR-S01)', () => {
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    expect(shared).toContain('struct SPACEGAME_API FShipRadarData');
    expect(shared).toContain('DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnShipRadarDataChanged, const FShipRadarData&, Data);');
    const h = file(r.files, 'Generated/ShipRadarComponentBase.h');
    expect(h).toContain('FShipRadarData GetData() const { return Data; }');
    expect(h).toContain('FOnShipRadarDataChanged OnShipRadarDataChanged;');
  });

  it('schaltet Tick ab, wenn kein Baustein tickt', () => {
    const cpp = file(r.files, 'Generated/ShipRadarComponentBase.cpp');
    expect(cpp).toContain('PrimaryComponentTick.bCanEverTick = false;');
    expect(file(r.files, 'Generated/ShipRadarComponentBase.h')).not.toContain('TickComponent');
  });

  it('bindet den gemeinsamen Header nur ein, wenn es gemeinsame Typen gibt', () => {
    let spec = createClass(catalog, 'none', 'PlainActor');
    spec = disableFeature(catalog, spec, 'sys_state').spec;
    const plain = generateProject(catalog, project(spec));
    expect(plain.files.map((f) => f.path)).not.toContain('Generated/BCS_SharedTypes.h');
    expect(file(plain.files, 'Generated/PlainActorBase.h')).not.toContain('BCS_SharedTypes');
  });

  it('setzt Parameter als Default ein (FR-P05)', () => {
    let spec = createClass(catalog, 'radar', 'R');
    spec = setParam(spec, 'finder', 'radius', 12345);
    spec = setParam(spec, 'finder', 'tag', 'Pirat "böse"');
    const h = file(generateProject(catalog, project(spec)).files, 'Generated/RBase.h');
    expect(h).toContain('float ScanRadius = 12345.f;');
    expect(h).toContain('FName TargetTag = TEXT("Piratboese");');
  });

  it('erzeugt keinen Code für abgeschaltete Funktionen (FR-P04)', () => {
    const spec = disableFeature(catalog, createClass(catalog, 'radar', 'R'), 'r_contacts').spec;
    const h = file(generateProject(catalog, project(spec)).files, 'Generated/RBase.h');
    expect(h).not.toContain('GetNearestDistance');
  });
});

describe('Determinismus (FR-G05)', () => {
  it('erzeugt bei gleicher Eingabe Byte für Byte dasselbe', () => {
    const a = generateProject(catalog, exampleProject, exampleWorkspace);
    const b = generateProject(catalog, structuredClone(exampleProject), structuredClone(exampleWorkspace));
    expect(b.files).toEqual(a.files);
  });

  it('hängt nicht von der Reihenfolge ab, in der Funktionen eingeschaltet wurden', () => {
    const base = createClass(catalog, 'weapon', 'T');
    const one = enableFeature(catalog, enableFeature(catalog, base, 'w_heat').spec, 'w_range').spec;
    const two = enableFeature(catalog, enableFeature(catalog, base, 'w_range').spec, 'w_heat').spec;
    expect(Object.keys(one.features)).not.toEqual(Object.keys(two.features));
    expect(generateProject(catalog, project(two)).files).toEqual(generateProject(catalog, project(one)).files);
  });

  it('ändert den Hash im Kopf, wenn sich die Eingabe ändert', () => {
    const head = (spec: ReturnType<typeof createClass>) => file(generateProject(catalog, project(spec)).files, 'Generated/RBase.h').split('\n')[0];
    const a = createClass(catalog, 'radar', 'R');
    expect(head(setParam(a, 'finder', 'radius', 1))).not.toBe(head(a));
    expect(head(a)).toMatch(/^\/\/ Generated by UE BaseClass Studio 0\.1\.0 - preset radar v1 - input [0-9a-f]{8} - content [0-9a-f]{8}$/);
  });
});

describe('Schnittstellen (FR-S02, FR-S05)', () => {
  it('bietet generierte Klassen und vorhandenes C++ als Quelle an', () => {
    const keys = listSources(catalog, exampleProject, 'TurretComponent', exampleWorkspace).map((s) => s.key);
    expect(keys).toEqual(['gen:ShipRadarComponent', 'gen:ShipDriveComponent', 'cpp:AShipPawn', 'cpp:UHealthComponent', 'cpp:UCargoHoldComponent']);
  });

  it('bietet eigene und gelesene Werte für die Entscheidung an', () => {
    const keys = listValueOptions(catalog, exampleProject, 'TurretComponent', exampleWorkspace).map((v) => v.key);
    expect(keys).toContain('own:Ammo');
    expect(keys).toContain('in:HostileCount');
  });

  it('bindet sich bei generierten Quellen an das Event', () => {
    const r = generateProject(catalog, exampleProject, exampleWorkspace);
    const cpp = file(r.files, 'Generated/TurretComponentBase.cpp');
    expect(cpp).toContain('ShipRadarSource->OnShipRadarDataChanged.AddDynamic(this, &ThisClass::HandleShipRadarData);');
    expect(cpp).toContain('const float Value = static_cast<float>(LastShipRadarData.HostileCount);');
  });

  it('liest vorhandenes C++ per Timer', () => {
    const r = generateProject(catalog, exampleProject, exampleWorkspace);
    const cpp = file(r.files, 'Generated/ShipDriveComponentBase.cpp');
    expect(cpp).toContain('#include "CargoHoldComponent.h"');
    expect(cpp).toContain('SrcCargoMass = CargoHoldSource->CargoMass;');
  });

  it('findet die Quelle per Tag', () => {
    let spec = createClass(catalog, 'display', 'HudWidget');
    spec = setParam(spec, 'consume', 'source', 'cpp:AShipPawn');
    spec = setParam(spec, 'consume', 'find', 'tag');
    spec = setParam(spec, 'consume', 'fields', ['CurrentSpeed']);
    const cpp = file(generateProject(catalog, project(spec), exampleWorkspace).files, 'Generated/HudWidgetBase.cpp');
    expect(cpp).toContain('UGameplayStatics::GetAllActorsWithTag(this, TEXT("Friendly"), Tagged);');
    expect(cpp).toContain('if (AShipPawn* Found = Cast<AShipPawn>(Candidate))');
  });

  describe('Quelle finden (FR-S03)', () => {
    const reader = (base: 'UserWidget' | 'ActorComponent', source: string, find: string) => {
      let spec = createClass(catalog, 'display', base === 'UserWidget' ? 'HudWidget' : 'HudLogic', base);
      if (!('consume' in spec.features)) spec = enableFeature(catalog, spec, 'consume').spec;
      spec = setParam(spec, 'consume', 'source', source);
      spec = setParam(spec, 'consume', 'find', find);
      const fields = listSources(catalog, project(spec), spec.name, exampleWorkspace).find((s) => s.key === source)!.fields.slice(0, 1).map((f) => f.name);
      spec = setParam(spec, 'consume', 'fields', fields);
      const r = generateProject(catalog, project(spec), exampleWorkspace);
      expect(r.issues.filter((i) => i.severity === 'error')).toEqual([]);
      const name = `${spec.name}Base`;
      return { h: file(r.files, `Generated/${name}.h`), cpp: file(r.files, `Generated/${name}.cpp`) };
    };

    it('Actor einer Klasse: die Quelle ist selbst der Actor', () => {
      const { h, cpp } = reader('UserWidget', 'cpp:AShipPawn', 'class');
      expect(cpp).toContain('ShipPawnSource = Cast<AShipPawn>(UGameplayStatics::GetActorOfClass(this, AShipPawn::StaticClass()));');
      expect(cpp).toContain('#include "Kismet/GameplayStatics.h"');
      expect(h).not.toContain('SourceActorClass');
    });

    it('Actor einer Klasse: die Quelle ist ein Component, die Actor-Klasse wird im Editor gewählt', () => {
      const { h, cpp } = reader('ActorComponent', 'cpp:UHealthComponent', 'class');
      expect(h).toContain('#include "Templates/SubclassOf.h"');
      expect(h).toContain('UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Input")\n\tTSubclassOf<AActor> SourceActorClass;');
      expect(cpp).toContain('if (AActor* SourceOwner = UGameplayStatics::GetActorOfClass(this, SourceActorClass))');
      expect(cpp).toContain('HealthSource = SourceOwner->FindComponentByClass<UHealthComponent>();');
    });

    it('Referenz: bei platzierten Klassen pro Instanz im Level', () => {
      const { h, cpp } = reader('ActorComponent', 'cpp:UHealthComponent', 'reference');
      expect(h).toContain('class AActor;');
      expect(h).toContain('UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category="Input")\n\tTObjectPtr<AActor> SourceActor;');
      expect(cpp).toContain('if (SourceActor)\n\t{\n\t\tHealthSource = SourceActor->FindComponentByClass<UHealthComponent>();');
      expect(cpp).toContain('#include "GameFramework/Actor.h"');
      expect(cpp).not.toContain('GameplayStatics');
    });

    it('Referenz: bei Widgets beim Erzeugen gesetzt', () => {
      const { h, cpp } = reader('UserWidget', 'cpp:AShipPawn', 'reference');
      expect(h).toContain('meta=(ExposeOnSpawn="true"))\n\tTObjectPtr<AActor> SourceActor;');
      expect(h).not.toContain('EditInstanceOnly');
      expect(cpp).toContain('ShipPawnSource = Cast<AShipPawn>(SourceActor.Get());');
    });
  });

  it('warnt, wenn die Quelle fehlt, statt kaputten Code zu erzeugen', () => {
    const spec = setParam(createClass(catalog, 'display', 'HudWidget'), 'consume', 'source', 'gen:Weg');
    const r = generateProject(catalog, project(spec));
    expect(r.issues.map((i) => i.message)).toContain('„Werte lesen von …“ hat keine gültige Quelle. Es wird kein Lese-Code erzeugt.');
    expect(file(r.files, 'Generated/HudWidgetBase.h')).not.toContain('Source;');
  });
});

describe('Prüfungen', () => {
  it('meldet doppelte Namen, Kollisionen mit dem Projekt und ungültige Bezeichner (FR-P01)', () => {
    const a = createClass(catalog, 'radar', 'ShipPawn', 'Actor');
    const b = createClass(catalog, 'radar', 'ShipPawn', 'Actor');
    const c = createClass(catalog, 'none', '1Kaputt');
    const msgs = generateProject(catalog, project(a, b, c), exampleWorkspace).issues.filter((i) => i.severity === 'error').map((i) => i.message);
    expect(msgs).toContain('Der Klassenname ShipPawn ist doppelt vergeben.');
    expect(msgs).toContain('AShipPawn gibt es im Projekt schon.');
    expect(msgs).toContain('Nur Buchstaben, Ziffern und Unterstrich, beginnend mit einem Buchstaben.');
  });

  it('meldet kollidierende Kurznamen', () => {
    const a = createClass(catalog, 'radar', 'RadarComponent');
    const b = createClass(catalog, 'radar', 'RadarActor', 'Actor');
    const msgs = generateProject(catalog, project(a, b)).issues.map((i) => i.message);
    expect(msgs.some((m) => m.includes('Kurzname Radar kollidiert'))).toBe(true);
  });
});

describe('Alle Kombinationen der Testmatrix', () => {
  const matrix = buildMatrixProject(catalog);
  const r = generateProject(catalog, matrix);

  it('deckt jedes Preset mit jedem erlaubten Grundtyp ab', () => {
    expect(matrix.classes.length).toBeGreaterThan(150);
    for (const p of catalog.presets) {
      for (const t of BASE_TYPES) {
        const offered = catalog.features.some((f) => f.grundtypen.includes(t) && (f.gruppe !== 'thema' || p.funktionen.includes(f.id)));
        if (offered) expect(matrix.classes.some((c) => c.preset === p.id && c.baseType === t), `${p.id}/${t}`).toBe(true);
      }
    }
  });

  it('erzeugt ohne Fehler', () => {
    expect(errors(r)).toEqual([]);
  });

  it('enthält keine offenen Platzhalter und nur ASCII', () => {
    for (const f of r.files) {
      expect(f.content, f.path).not.toMatch(/\{\{|\}\}/);
      expect(f.content, f.path).toMatch(/^[\x09\x0a\x20-\x7e]*$/);
    }
  });

  it('hat ausgeglichene Klammern und keine doppelten Leerzeilen', () => {
    for (const f of r.files) {
      const code = f.content.replace(/"(?:[^"\\]|\\.)*"/g, '""').replace(/\/\/.*$/gm, '');
      for (const [open, close] of [['{', '}'], ['(', ')'], ['[', ']']] as const) {
        expect(code.split(open).length, `${f.path} ${open}${close}`).toBe(code.split(close).length);
      }
      expect(f.content, f.path).not.toMatch(/\n\n\n/);
      expect(f.content, `${f.path}: mit Leerzeichen statt Tab eingerückt`).not.toMatch(/^ {4}/m);
    }
  });
});

describe('Zahlen', () => {
  it('schreibt float-Literale wie Unreal', () => {
    expect(floatLiteral(8000)).toBe('8000.f');
    expect(floatLiteral(0.5)).toBe('0.5f');
    expect(floatLiteral(-2)).toBe('-2.f');
    expect(floatLiteral(1e-7)).toBe('1e-7f');
  });
});
