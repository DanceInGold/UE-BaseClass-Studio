import { describe, expect, it } from 'vitest';
import { join } from 'node:path';
import { readFileSync } from 'node:fs';
import { buildCatalog, checkCatalog } from '../src/catalog.js';
import { catalog, exampleProject, exampleWorkspace, project, SNAPSHOTS } from './helpers.js';
import { generateProject, listSources, listValueOptions, floatLiteral, isDebugFeature, unitText } from '../src/generator.js';
import { classNames } from '../src/names.js';
import { createClass, enableFeature, disableFeature, setParam } from '../src/rules.js';
import { buildMatrixProject } from '../src/matrix.js';
import { BASE_TYPES } from '../src/types.js';
import type { GeneratedFile, Project } from '../src/types.js';
import { createTerminalContent } from '../src/terminal.js';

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

  it('Turmsystem mit Replikation', async () => {
    let spec = createClass(catalog, 'turret', 'NetTurretComponent');
    for (const id of ['sys_health', 'rep', 'tu_heat', 'decide']) spec = enableFeature(catalog, spec, id).spec;
    spec = setParam(spec, 'decide', 'value', 'own:Ammo');
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    for (const f of r.files) await expect(f.content).toMatchFileSnapshot(join(SNAPSHOTS, 'turret-replicated', f.path));
  });

  it('Health mit allen Funktionen und Replikation', async () => {
    let spec = createClass(catalog, 'health', 'ShipHealthComponent');
    for (const id of ['h_collision', 'h_repair', 'sys_state', 'rep']) spec = enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    for (const f of r.files) await expect(f.content).toMatchFileSnapshot(join(SNAPSHOTS, 'health-full-replicated', f.path));
  });
});

describe('Preset Effekt-Komponente', () => {
  const gen = (off: string[] = []) => {
    let spec = createClass(catalog, 'effect', 'EffectComponent');
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return {
      h: file(r.files, 'Generated/EffectComponentBase.h'),
      cpp: file(r.files, 'Generated/EffectComponentBase.cpp'),
      shared: file(r.files, 'Generated/BCS_SharedTypes.h'),
    };
  };

  it('teilt Auslöser und Effekte zwischen Gruppen, eine Gruppe nimmt mehrere Landebahnen', () => {
    const { h, shared } = gen();
    expect(h).toContain('TArray<FEffectTrigger> Triggers;');
    expect(h).toContain('TArray<FEffectTimedEffect> Effects;');
    expect(h).toContain('TArray<FEffectGroup> Groups;');
    const group = shared.slice(shared.indexOf('FEffectGroup\n'));
    expect(group).toMatch(/GetOptions="GetRunwayOptions"\)\)\s+TArray<FName> Runways;/);
    expect(group).toMatch(/GetOptions="GetEffectSocketOptions"\)\)\s+TArray<FName> EffectSockets;/);
    expect(group).toContain('bool bOwnEffects = false;');
  });

  it('bietet nur Sockets des Meshes an, an dem die Komponente hängt', () => {
    const { cpp } = gen();
    expect(cpp).toContain('for (USceneComponent* Parent = GetAttachParent(); Parent; Parent = Parent->GetAttachParent())');
    expect(cpp).toContain('for (const FName& Socket : Carrier->GetAllSocketNames())');
  });

  it('lässt abgeschaltete Bausteine ohne Reste weg', () => {
    const { h, cpp, shared } = gen(['fx_value', 'fx_runway', 'fx_motion']);
    const all = h + cpp + shared;
    for (const word of ['IBcsAircraft', 'BcsTerminal', 'Runway', 'Motion', 'Hinge']) expect(all, word).not.toContain(word);
    expect(shared).toContain('EEffectTriggerType Type = EEffectTriggerType::Manual;');
  });

  it('startet Gruppen ohne Auslöser mit dem Actor, auch ohne die Auslöser-Bausteine', () => {
    for (const { cpp } of [gen(), gen(['fx_value', 'fx_runway'])]) {
      expect(cpp).toMatch(/if \(List\.Num\(\) == 0\)\s+\{[^}]*OutCauses\.Add\(Existence\);/);
      expect(cpp).toMatch(/if \(Groups\.Num\(\) == 0 && Effects\.Num\(\) > 0\)/);
    }
  });

  it('nimmt das Mesh einer Klappe einmal und setzt es an jeden Bewegungs-Socket der Gruppen', () => {
    const { h, cpp, shared } = gen();
    expect(h).toContain('TArray<FEffectMotion> Motions;');
    const motion = shared.slice(shared.indexOf('FEffectMotion\n'), shared.indexOf('FEffectGroup\n'));
    expect(motion).toContain('TObjectPtr<UStaticMesh> Mesh = nullptr;');
    expect(motion).not.toContain('FName Socket;');
    const group = shared.slice(shared.indexOf('FEffectGroup\n'));
    expect(group).toMatch(/GetOptions="GetEffectSocketOptions"\)\)\s+TArray<FName> MotionSockets;/);
    expect(group).toContain('bool bOwnMotions = false;');
    expect(cpp).toContain('for (const FName& Socket : Groups[GroupIndex].MotionSockets)');
    expect(cpp).toContain('Placed->SetStaticMesh(Config.Mesh);');
  });

  it('setzt Klappen auf Wunsch an die Kreuzung von Landebahn und Scharnier-Linie, je Bahn einzeln ausgelöst', () => {
    const { cpp, shared } = gen();
    const group = shared.slice(shared.indexOf('FEffectGroup\n'));
    for (const field of ['float MotionHeightOffset = 0.f;', 'bool bMotionAtCrossing = false;', 'bool bMotionPerRunway = false;']) expect(group).toContain(field);
    expect(cpp).toContain('Place.Location = SocketWorld.GetLocation() + Line * Distance + Height;');
    expect(cpp).toContain('StartMotions(Index, Places, false);');
    // Ohne Landebahnen bleibt nur der Socket mit Höhe
    const off = gen(['fx_runway']);
    expect(off.shared + off.cpp).not.toMatch(/bMotionAtCrossing|GetRunwayOptions/);
    expect(off.shared).toContain('float MotionHeightOffset = 0.f;');
  });

  it('erkennt jeden Start, auch ohne Startlauf, und nennt im Log, welche Gruppen er auslöst', () => {
    const { cpp } = gen();
    expect(cpp).toContain('const bool bStarts = Flight.bStarting && Trigger.RunwayEvent == EEffectRunwayEvent::Takeoff;');
    expect(cpp).toContain('LogFlightStart(*Plane, Status, Flight.StartSocket);');
    expect(cpp).toContain('has NO Takeoff trigger');
  });

  it('löst aus, sobald eine Landebahn im Terminal gewählt ist', () => {
    const { cpp, shared } = gen();
    expect(shared).toContain('\tSelected UMETA(');
    expect(cpp).toContain('if (AirportInterface->IsBcsRunwaySelected(Runway))');
  });

  it('schließt die Kamera aus, weil beide Socket-Achsen haben', () => {
    expect(enableFeature(catalog, createClass(catalog, 'effect', 'EffectComponent'), 'cam').blocked).toBeTruthy();
  });
});

describe('Landebahn wählen und abwählen', () => {
  it('nimmt eine gewählte Landebahn beim zweiten Klick zurück und meldet die Auswahl an den Flughafen', () => {
    const r = generateProject(catalog, project(createTerminalContent(catalog, 'tc_atc', 'TerminalTowerContent')));
    expect(errors(r)).toEqual([]);
    const cpp = file(r.files, 'Generated/TerminalTowerContentBase.cpp');
    expect(cpp).toContain('ClickRunway(StartRunways[Flight]);');
    expect(cpp).toContain('DeselectRunway(Back);');
    // Sonst ginge die Wahl einer zweiten Bahn sofort wieder verloren
    expect(cpp).toMatch(/PickedRunway = Runway;\n[^\n]*\n\tbPickedRunwayQueued = false;/);
    expect(cpp).not.toContain('if (!(bQueued && bOneFlightPerRunway))');
    expect(cpp).toContain('AirportInterface->SetBcsSelectedRunways(this, Selected);');
    expect(cpp).toContain('GetRunwayStarts(PickedRunway) > PickedRunwayStarts');
    expect(cpp).toContain('TEXT("bcs.TerminalTower.DeselectRunway")');
  });

  it('führt die gewählten Landebahnen an der Flughafen-Komponente, auch ohne Terminal', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'airport', 'AirportComponent')));
    expect(errors(r)).toEqual([]);
    expect(file(r.files, 'Generated/AirportComponentBase.h')).toContain('bool SelectRunway(FName Airport, FName Socket, bool bSelect);');
    expect(file(r.files, 'Generated/AirportComponentBase.cpp')).toContain('TEXT("bcs.Airport.Select")');
    // Der Start hebt die Auswahl sofort auf, sonst blieben Klappen offen
    expect(file(r.files, 'Generated/AirportComponentBase.cpp')).toMatch(/::StartBcsRunwayCooldown\([\s\S]*Entry\.Selected\.RemoveAll[\s\S]*\+\+Start\.Count/);
    expect(file(r.files, 'Generated/AirportComponentBase.cpp')).toContain('selection taken back from');
    // Ohne passende Bahn nie stumm
    expect(file(r.files, 'Generated/AirportComponentBase.cpp')).toContain('but the airport does not have this runway');
  });

  it('meldet den Start vom Flugzeug selbst, egal wer es startet', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'aircraft', 'TransportAircraft')));
    expect(errors(r)).toEqual([]);
    const cpp = file(r.files, 'Generated/TransportAircraftBase.cpp');
    expect(cpp).toMatch(/if \(bNeedsStartAirport\)\n\t\{\n\t\tReportStart\(\);/);
    expect(cpp).toContain('AirportInterface->StartBcsRunwayCooldown(FlightPlan.StartRunway);');
  });

  it('lässt nach dem Start keinen wartenden Flug die Landebahn weiter wählen', () => {
    const r = generateProject(catalog, project(createTerminalContent(catalog, 'tc_atc', 'TerminalTowerContent')));
    const cpp = file(r.files, 'Generated/TerminalTowerContentBase.cpp');
    // Derselbe Klick in einer zweiten Warteschlange ohne gemeinsamen Tag
    expect(cpp).toContain('DropPickCopies(Flight.PickSerial);');
    expect(cpp).toContain('Leader->Flights[Added].PickSerial = ReceivingSerial;');
    expect(cpp).toContain('Flight.StartsBefore = GetRunwayStarts(StartRunway);');
    expect(cpp).toContain('if (IsFlightSelecting(Index))');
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
    // Die Schnittstelle für Schaden bei Berührung nennt Panzerung immer, Einstellungen und Zustand der Zonen nicht
    expect(shared).not.toMatch(/MaxArmor|ArmorAbsorption|ArmorRatio|float Armor\b/);
    expect(cpp).not.toMatch(/MaxArmor|ArmorAbsorption|ArmorRatio|\.Armor\b/);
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
    // Ohne Debug-Baustein bleibt nur der An/Aus-Schalter, den jedes Component hat
    expect(gen([], ['h_debug']).cpp).not.toMatch(/bcs\.HullHealth\.(?!Enable\b)/);
  });

  it('nimmt Panzerung in die Reparatur auf, wenn sie aktiv ist', () => {
    expect(gen(['h_repair']).h).toContain('void RepairZone(FName Zone, float HealthAmount, float ArmorAmount);');
    expect(gen(['h_repair'], ['h_armor']).h).toContain('void RepairZone(FName Zone, float HealthAmount);');
  });
});

describe('Preset Erfassungssystem', () => {
  const gen = (ids: string[] = [], off: string[] = [], tweak?: (spec: ReturnType<typeof createClass>) => ReturnType<typeof createClass>) => {
    let spec = createClass(catalog, 'detection', 'HullDetectionComponent');
    for (const id of ids) spec = enableFeature(catalog, spec, id).spec;
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    if (tweak) spec = tweak(spec);
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return {
      h: file(r.files, 'Generated/HullDetectionComponentBase.h'),
      cpp: file(r.files, 'Generated/HullDetectionComponentBase.cpp'),
      shared: file(r.files, 'Generated/BCS_SharedTypes.h'),
    };
  };

  it('gibt Liste, Auswahl und Status für ein Terminal in der Daten-Struct aus', () => {
    const { shared, cpp } = gen();
    expect(shared).toContain('TArray<FDetectedActor> DetectedActors;');
    expect(shared).toContain('TObjectPtr<AActor> SelectedTarget;');
    expect(shared).toContain('EDetectionStatus DetectionStatus = EDetectionStatus::Offline;');
    expect(shared).toContain('float SelectedDistance = 0.f;');
    expect(shared).toContain('float ScanRadius = 0.f;');
    expect(cpp).toContain('NewData.DetectedActors = GetDetectedActors();');
  });

  it('sortiert die Ziele nach Entfernung und wählt standardmäßig das nächste', () => {
    const { cpp } = gen();
    expect(cpp).toContain('// Nearest first');
    expect(cpp).toContain('SelectedActor = bAutoSelect ? GetNearestTarget() : nullptr;');
    expect(cpp).toContain('RefreshDetection();');
  });

  it('lässt die Liste leer und den Status auf Gestört, wenn das System gestört ist', () => {
    const jammed = gen(['e_jam']);
    expect(jammed.cpp).toContain('return EDetectionStatus::Jammed;');
    expect(jammed.cpp).toContain('if (bJammed)\n\t{\n\t\treturn false;');
    expect(gen().cpp).not.toContain('EDetectionStatus::Jammed;');
    expect(gen([], ['sys_state']).cpp).not.toContain('IsOnline');
  });

  it('filtert nach Tag, Klasse, beidem oder gar nicht', () => {
    const tag = gen();
    expect(tag.h).toContain('FName TargetTag');
    expect(tag.h).not.toContain('TargetClass');
    expect(tag.cpp).toContain('UGameplayStatics::GetAllActorsWithTag(this, TargetTag, Found);');
    const cls = gen([], [], (sp) => setParam(setParam(sp, 'finder', 'useTag', false), 'finder', 'useClass', true));
    expect(cls.h).toContain('TSubclassOf<AActor> TargetClass;');
    expect(cls.h).not.toContain('TargetTag');
    expect(cls.cpp).toContain('TActorIterator<AActor> It(GetWorld(), TargetClass)');
    const both = gen([], [], (sp) => setParam(sp, 'finder', 'useClass', true));
    expect(both.cpp).toContain('if (It->ActorHasTag(TargetTag))');
    const none = gen([], [], (sp) => setParam(sp, 'finder', 'useTag', false));
    expect(none.cpp).toContain('for (TActorIterator<AActor> It(GetWorld()); It; ++It)');
    expect(none.cpp).not.toContain('GetAllActorsWithTag');
  });

  it('nimmt sich selbst aus der Liste', () => {
    expect(gen().cpp).toContain('Actor != Self');
  });

  it('erfasst zerstörte Actors nicht mehr', () => {
    const { cpp, h } = gen();
    expect(h).toContain('bool bIgnoreDestroyed = true;');
    expect(h).toContain('FName DestroyedField = TEXT("bDead");');
    const scan = cpp.slice(cpp.indexOf('::ScanForTargets()'));
    // Vor dem Aufnehmen geprüft, danach löst RefreshDetection auch eine Handauswahl
    expect(scan.indexOf('if (bIgnoreDestroyed && IsTargetDestroyed(Actor))')).toBeGreaterThan(0);
    expect(scan.indexOf('IsTargetDestroyed(Actor)')).toBeLessThan(scan.indexOf('Targets.Add(Actor)'));
    expect(scan.indexOf('Targets.Add(Actor)')).toBeLessThan(scan.indexOf('RefreshDetection();'));
    // Derselbe Name wie im Preset Lebenspunkte
    const health = readFileSync(join(SNAPSHOTS, 'preset-health', 'Generated', 'HealthComponentBase.h'), 'utf8');
    expect(health).toMatch(/UPROPERTY\([^\n]*\)\n\tbool bDead = false;/);
  });

  it('ist zur Laufzeit per Konsole testbar, außer in Shipping-Builds', () => {
    const { cpp, h } = gen(['e_jam']);
    for (const cmd of ['List', 'Select', 'Next', 'Clear', 'Jam', 'Debug']) expect(cpp).toContain(`TEXT("bcs.HullDetection.${cmd}")`);
    expect(cpp).toContain('#if !UE_BUILD_SHIPPING');
    expect(h).toContain('void LogDetection() const;');
    expect(gen().cpp).not.toContain('bcs.HullDetection.Jam');
    expect(gen([], ['e_debug']).cpp).not.toMatch(/bcs\.HullDetection\.(?!Enable\b)/);
  });

  it('verträgt sich nicht mit der allgemeinen Debug-Anzeige, die denselben Befehl hat', () => {
    expect(enableFeature(catalog, createClass(catalog, 'detection'), 'debug').blocked).toBeTruthy();
  });
});

describe('Allgemeine Ausrichtung liest das Erfassungssystem', () => {
  const build = (tweak: (spec: ReturnType<typeof createClass>) => ReturnType<typeof createClass>) => {
    let spec = createClass(catalog, 'none', 'AimComponent', 'SceneComponent');
    for (const id of ['rotate', 'consume']) spec = enableFeature(catalog, spec, id).spec;
    spec = tweak(spec);
    const det = createClass(catalog, 'detection', 'ShipDetectionComponent');
    return generateProject(catalog, { ...project(det), classes: [det, spec] });
  };

  it('dreht sich zum gewählten Ziel der Erfassung, ganz ohne eigene Zielsuche', () => {
    const r = build((sp) => {
      let s = setParam(sp, 'rotate', 'targetFrom', 'input');
      s = setParam(s, 'consume', 'source', 'gen:ShipDetectionComponent');
      s = setParam(s, 'consume', 'fields', ['SelectedTarget']);
      return s;
    });
    expect(errors(r)).toEqual([]);
    expect(r.issues).toEqual([]);
    const cpp = file(r.files, 'Generated/AimComponentBase.cpp');
    expect(cpp).toContain('AActor* Target = LastShipDetectionData.SelectedTarget.Get();');
    expect(cpp).not.toContain('GetBestTarget');
  });

  it('warnt, wenn das gelesene Ziel fehlt oder gar keine Zielquelle da ist', () => {
    const noField = build((sp) => setParam(setParam(sp, 'rotate', 'targetFrom', 'input'), 'consume', 'source', 'gen:ShipDetectionComponent'));
    expect(noField.issues.map((i) => i.code)).toContain('aim');
    const noFinder = build((sp) => sp);
    expect(noFinder.issues.map((i) => i.code)).toContain('aim');
    expect(file(noFinder.files, 'Generated/AimComponentBase.cpp')).toContain('AActor* Target = nullptr;');
  });

  it('nutzt weiter die eigene Zielsuche, wenn nichts anderes gewählt ist', () => {
    const r = build((sp) => enableFeature(catalog, sp, 'finder').spec);
    expect(file(r.files, 'Generated/AimComponentBase.cpp')).toContain('AActor* Target = GetBestTarget();');
  });
});

/** Zeilen mit Konsolenbefehl oder CVar, die nicht in einem `#if !UE_BUILD_SHIPPING` stehen. */
function unguardedConsoleLines(cpp: string): string[] {
  const stack: boolean[] = [];
  const out: string[] = [];
  for (const line of cpp.split('\n')) {
    const t = line.trim();
    if (t.startsWith('#if')) stack.push(t.includes('!UE_BUILD_SHIPPING'));
    else if (t.startsWith('#else')) stack[stack.length - 1] = false;
    else if (t.startsWith('#endif')) stack.pop();
    else if (/FAutoConsoleCommand|TAutoConsoleVariable/.test(t) && !stack.includes(true)) out.push(t);
  }
  return out;
}

/** Hilfetexte aller Konsolenbefehle einer Datei, z. B. `bcs.Drive.Fuel <Amount> [ActorFilter]: …`. */
const commandHelps = (cpp: string): string[] => [...cpp.matchAll(/TEXT\("(bcs\.\w+\.\w+[^"]*?): /g)].map((m) => m[1]!);

describe('Debug-Konvention für alle Presets (Projektanweisung)', () => {
  const allOn = (presetId: string, base?: Parameters<typeof createClass>[3]) => {
    let spec = createClass(catalog, presetId, 'ProbeComponent', base);
    for (const id of catalog.presetById.get(presetId)!.funktionen) {
      const r = enableFeature(catalog, spec, id);
      if (!r.blocked) spec = r.spec;
    }
    for (const id of ['sys_state', 'sys_power', 'sys_health']) {
      const r = enableFeature(catalog, spec, id);
      if (!r.blocked) spec = r.spec;
    }
    return spec;
  };
  const generated = (spec: ReturnType<typeof createClass>) => {
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    const n = classNames(spec.name, spec.baseType);
    return { short: n.short, h: file(r.files, `Generated/${n.baseFile}.h`), cpp: file(r.files, `Generated/${n.baseFile}.cpp`) };
  };

  for (const p of catalog.presets) {
    describe(`Preset ${p.label}`, () => {
      const spec = createClass(catalog, p.id, 'ProbeComponent');

      it('hat einen Debug-Baustein in der Standardauswahl', () => {
        expect(Object.keys(spec.features).filter(isDebugFeature)).toHaveLength(1);
      });

      it('hat List-Befehl, CVar Debug und eine BlueprintCallable Log-Funktion', () => {
        const { short, h, cpp } = generated(spec);
        expect(cpp).toContain(`TEXT("bcs.${short}.List")`);
        expect(cpp).toContain(`TEXT("bcs.${short}.Debug")`);
        expect(h).toMatch(/UFUNCTION\(BlueprintCallable, Category="Debug"\)\s+void Log\w+\(\) const;/);
      });

      it('baut Befehle und CVar nur außerhalb von Shipping, auch mit allen Funktionen', () => {
        for (const s of [spec, allOn(p.id)]) {
          const { cpp } = generated(s);
          expect(unguardedConsoleLines(cpp)).toEqual([]);
        }
      });

      it('nimmt bei jedem Befehl einen optionalen Filter an', () => {
        const { short, cpp } = generated(allOn(p.id));
        const helps = commandHelps(cpp);
        expect(helps.length).toBeGreaterThan(0);
        for (const help of helps) {
          expect(help.startsWith(`bcs.${short}.`)).toBe(true);
          // CreateInput legt Assets für die Klasse an, nicht für einzelne Instanzen
          if (help.startsWith(`bcs.${short}.CreateInput`)) continue;
          expect(help).toMatch(/\[(Actor)?Filter\]$/);
        }
      });
    });
  }

  it('schließt mehrere Debug-Bausteine in einer Klasse aus, damit kein Befehl doppelt registriert wird', () => {
    for (const p of catalog.presets) {
      const spec = createClass(catalog, p.id);
      const own = Object.keys(spec.features).find(isDebugFeature)!;
      if (own !== 'debug') expect(enableFeature(catalog, spec, 'debug').blocked, p.id).toBeTruthy();
    }
  });

  it('meldet gleiche Kurznamen auch, wenn nur Debug-Befehle sie brauchen', () => {
    const a = disableFeature(catalog, createClass(catalog, 'power', 'CoreComponent'), 'p_out').spec;
    const b = { ...createClass(catalog, 'nav', 'CoreActor', 'Actor') };
    const r = generateProject(catalog, project(a, b));
    expect(r.issues.some((i) => i.code === 'name' && i.message.includes('Kurzname Core'))).toBe(true);
  });
});

describe('Preset Antrieb, Debug', () => {
  const gen = (ids: string[] = [], off: string[] = []) => {
    let spec = createClass(catalog, 'drive', 'MainDriveComponent');
    for (const id of ids) spec = enableFeature(catalog, spec, id).spec;
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { h: file(r.files, 'Generated/MainDriveComponentBase.h'), cpp: file(r.files, 'Generated/MainDriveComponentBase.cpp') };
  };

  it('setzt Gashebel, Treibstoff, Boost und Zustand per Konsole', () => {
    const { cpp, h } = gen(['d_boost']);
    for (const cmd of ['List', 'Throttle', 'Fuel', 'Boost', 'State', 'Debug']) expect(cpp).toContain(`TEXT("bcs.MainDrive.${cmd}")`);
    expect(cpp).toContain('Item.SetThrottle(Value);');
    expect(cpp).toContain('Item.Fuel = FMath::Clamp(Amount, 0.f, Item.FuelCapacity);');
    expect(h).toContain('void LogDrive() const;');
  });

  it('lässt Befehle weg, deren Funktion fehlt', () => {
    const { cpp } = gen([], ['d_fuel', 'sys_state']);
    expect(cpp).not.toContain('bcs.MainDrive.Fuel');
    expect(cpp).not.toContain('bcs.MainDrive.Boost');
    expect(cpp).not.toContain('bcs.MainDrive.State');
    expect(cpp).not.toContain('EShipSystemState');
    expect(gen([], ['d_debug']).cpp).not.toMatch(/bcs\.MainDrive\.(?!Enable\b)/);
  });
});

describe('Preset Navigation, Debug', () => {
  const gen = (ids: string[] = []) => {
    let spec = createClass(catalog, 'nav', 'HelmComponent');
    for (const id of ids) spec = enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { h: file(r.files, 'Generated/HelmComponentBase.h'), cpp: file(r.files, 'Generated/HelmComponentBase.cpp') };
  };

  it('schaltet Wegpunkte, Autopilot und Zustand per Konsole und zeichnet Wegpunkte und Kollisionsstrahl', () => {
    const { cpp, h } = gen(['n_auto', 'n_warn']);
    for (const cmd of ['List', 'Next', 'Add', 'Clear', 'Autopilot', 'State', 'Debug']) expect(cpp).toContain(`TEXT("bcs.Helm.${cmd}")`);
    expect(cpp).toContain('DrawDebugSphere(GetWorld(), Waypoints[Index], AcceptRadius');
    expect(cpp).toContain('bCollisionWarning ? FColor::Red : FColor::Cyan');
    expect(h).toContain('void LogNavigation() const;');
    expect(gen().cpp).not.toContain('bcs.Helm.Autopilot');
  });
});

describe('Preset Energie, Debug', () => {
  it('ändert die Last per Konsole und zeigt Leistung und Last an', () => {
    let spec = createClass(catalog, 'power', 'ReactorComponent');
    spec = enableFeature(catalog, spec, 'p_over').spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    const cpp = file(r.files, 'Generated/ReactorComponentBase.cpp');
    for (const cmd of ['List', 'Load', 'ResetLoad', 'State', 'Debug']) expect(cpp).toContain(`TEXT("bcs.Reactor.${cmd}")`);
    expect(cpp).toContain('Item.RegisterLoad(Delta);');
    expect(cpp).toContain('OVERLOADED');
    expect(file(r.files, 'Generated/ReactorComponentBase.h')).toContain('void LogPower() const;');
  });
});

describe('Preset Anzeige, Debug', () => {
  const build = (ids: string[] = []) => {
    let spec = createClass(catalog, 'display', 'HudWidget');
    for (const id of ids) spec = enableFeature(catalog, spec, id).spec;
    spec = setParam(spec, 'consume', 'source', 'gen:ShipDetectionComponent');
    spec = setParam(spec, 'consume', 'fields', ['DetectionStatus']);
    const det = createClass(catalog, 'detection', 'ShipDetectionComponent');
    const r = generateProject(catalog, { ...project(det), classes: [det, spec] });
    expect(errors(r)).toEqual([]);
    return { h: file(r.files, 'Generated/HudWidgetBase.h'), cpp: file(r.files, 'Generated/HudWidgetBase.cpp') };
  };

  it('loggt Quelle und Bindungen und setzt Status und Warnung per Konsole', () => {
    const { cpp, h } = build(['ui_status', 'ui_warn']);
    for (const cmd of ['List', 'Status', 'Warn', 'Debug']) expect(cpp).toContain(`TEXT("bcs.Hud.${cmd}")`);
    expect(cpp).toContain('TEXT("  source UShipDetectionComponentBase: %s")');
    expect(cpp).toContain('TEXT("  DetectionStatusText: %s"), DetectionStatusText ? TEXT("bound") : TEXT("NOT BOUND")');
    expect(cpp).toContain('Item->GetOwningPlayerPawn()');
    expect(h).toContain('void LogDisplay() const;');
    expect(build().cpp).not.toContain('bcs.Hud.Warn');
  });
});

describe('Allgemeine Debug-Anzeige (Preset Leer und Klassen ohne eigenen Debug-Baustein)', () => {
  const gen = (ids: string[] = [], base?: Parameters<typeof createClass>[3]) => {
    let spec = createClass(catalog, 'none', 'Station', base);
    for (const id of ids) spec = enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { h: file(r.files, 'Generated/StationBase.h'), cpp: file(r.files, 'Generated/StationBase.cpp') };
  };

  it('braucht keine Zielsuche mehr und loggt Zustand und Lebenspunkte', () => {
    const { cpp, h } = gen(['sys_health']);
    for (const cmd of ['List', 'State', 'Damage', 'Debug']) expect(cpp).toContain(`TEXT("bcs.Station.${cmd}")`);
    expect(cpp).toContain('Item.ApplySystemDamage(Amount);');
    expect(cpp).not.toContain('ScanRadius');
    expect(h).toContain('void LogState() const;');
  });

  it('zeichnet mit Zielsuche weiter Suchradius und Linie zum Ziel', () => {
    const { cpp } = gen(['finder']);
    expect(cpp).toContain('DrawDebugSphere(GetWorld(), GetActorLocation(), ScanRadius');
    expect(cpp).toContain('targets within %.0f cm');
  });
});

describe('Dateien und Konventionen (FR-G01 bis FR-G03)', () => {
  const r = generateProject(catalog, project(createClass(catalog, 'detection', 'ShipDetectionComponent')));

  it('erzeugt Base, eigene Klasse und gemeinsamen Header', () => {
    expect(r.files.map((f) => `${f.owner}:${f.path}`)).toEqual([
      'tool:Generated/ShipDetectionComponentBase.h',
      'tool:Generated/ShipDetectionComponentBase.cpp',
      'user:ShipDetectionComponent.h',
      'user:ShipDetectionComponent.cpp',
      'tool:Generated/BCS_SharedTypes.h',
    ]);
  });

  it('nutzt Präfix, Export-Makro und abstrakte Base', () => {
    const h = file(r.files, 'Generated/ShipDetectionComponentBase.h');
    expect(h).toContain('UCLASS(Abstract)\nclass SPACEGAME_API UShipDetectionComponentBase : public USceneComponent');
    expect(h).toContain('#include "ShipDetectionComponentBase.generated.h"');
    const user = file(r.files, 'ShipDetectionComponent.h');
    expect(user).toContain('class SPACEGAME_API UShipDetectionComponent : public UShipDetectionComponentBase');
    expect(user).toContain('meta=(BlueprintSpawnableComponent)');
  });

  it('legt die Daten-Struct im gemeinsamen Header an (FR-S01)', () => {
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    expect(shared).toContain('struct SPACEGAME_API FShipDetectionData');
    expect(shared).toContain('DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnShipDetectionDataChanged, const FShipDetectionData&, Data);');
    const h = file(r.files, 'Generated/ShipDetectionComponentBase.h');
    expect(h).toContain('FShipDetectionData GetData() const { return Data; }');
    expect(h).toContain('FOnShipDetectionDataChanged OnShipDetectionDataChanged;');
  });

  it('schaltet Tick ab, wenn kein Baustein tickt', () => {
    const spec = disableFeature(catalog, createClass(catalog, 'detection', 'ShipDetectionComponent'), 'e_debug').spec;
    const quiet = generateProject(catalog, project(spec));
    expect(file(quiet.files, 'Generated/ShipDetectionComponentBase.cpp')).toContain('PrimaryComponentTick.bCanEverTick = false;');
    expect(file(quiet.files, 'Generated/ShipDetectionComponentBase.h')).not.toContain('TickComponent');
  });

  it('bindet den gemeinsamen Header nur ein, wenn es gemeinsame Typen gibt', () => {
    let spec = createClass(catalog, 'none', 'PlainActor');
    spec = disableFeature(catalog, spec, 'sys_state').spec;
    const plain = generateProject(catalog, project(spec));
    expect(plain.files.map((f) => f.path)).not.toContain('Generated/BCS_SharedTypes.h');
    expect(file(plain.files, 'Generated/PlainActorBase.h')).not.toContain('BCS_SharedTypes');
  });

  it('setzt Parameter als Default ein (FR-P05)', () => {
    let spec = createClass(catalog, 'detection', 'R');
    spec = setParam(spec, 'finder', 'radius', 12345);
    spec = setParam(spec, 'finder', 'tag', 'Pirat "böse"');
    const h = file(generateProject(catalog, project(spec)).files, 'Generated/RBase.h');
    expect(h).toContain('float ScanRadius = 12345.f;');
    expect(h).toContain('FName TargetTag = TEXT("Piratboese");');
  });

  it('erzeugt keinen Code für abgeschaltete Funktionen (FR-P04)', () => {
    const spec = disableFeature(catalog, createClass(catalog, 'detection', 'R'), 'e_contacts').spec;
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
    const base = createClass(catalog, 'turret', 'T');
    const one = enableFeature(catalog, enableFeature(catalog, base, 'tu_heat').spec, 'decide').spec;
    const two = enableFeature(catalog, enableFeature(catalog, base, 'decide').spec, 'tu_heat').spec;
    expect(Object.keys(one.features)).not.toEqual(Object.keys(two.features));
    expect(generateProject(catalog, project(two)).files).toEqual(generateProject(catalog, project(one)).files);
  });

  it('ändert den Hash im Kopf, wenn sich die Eingabe ändert', () => {
    const head = (spec: ReturnType<typeof createClass>) => file(generateProject(catalog, project(spec)).files, 'Generated/RBase.h').split('\n')[0];
    const a = createClass(catalog, 'detection', 'R');
    expect(head(setParam(a, 'finder', 'radius', 1))).not.toBe(head(a));
    expect(head(a)).toMatch(/^\/\/ Generated by UE BaseClass Studio 0\.1\.0 - preset detection v5 - input [0-9a-f]{8} - content [0-9a-f]{8}$/);
  });
});

describe('Schnittstellen (FR-S02, FR-S05)', () => {
  it('bietet generierte Klassen und vorhandenes C++ als Quelle an', () => {
    const keys = listSources(catalog, exampleProject, 'TurretComponent', exampleWorkspace).map((s) => s.key);
    expect(keys).toEqual(['gen:ShipDetectionComponent', 'gen:ShipDriveComponent', 'cpp:AShipPawn', 'cpp:UHealthComponent', 'cpp:UCargoHoldComponent']);
  });

  it('bietet eigene und gelesene Werte für die Entscheidung an', () => {
    const keys = listValueOptions(catalog, exampleProject, 'TurretComponent', exampleWorkspace).map((v) => v.key);
    expect(keys).toContain('own:Ammo');
    expect(keys).toContain('in:HostileCount');
  });

  it('bindet sich bei generierten Quellen an das Event', () => {
    const r = generateProject(catalog, exampleProject, exampleWorkspace);
    const cpp = file(r.files, 'Generated/TurretComponentBase.cpp');
    expect(cpp).toContain('ShipDetectionSource->OnShipDetectionDataChanged.AddDynamic(this, &ThisClass::HandleShipDetectionData);');
    expect(cpp).toContain('const float Value = static_cast<float>(LastShipDetectionData.HostileCount);');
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

  it('warnt, wenn die Quelle fehlt, statt kaputten Code zu erzeugen', () => {
    const spec = setParam(createClass(catalog, 'display', 'HudWidget'), 'consume', 'source', 'gen:Weg');
    const r = generateProject(catalog, project(spec));
    expect(r.issues.map((i) => i.message)).toContain('„Werte lesen von …“ hat keine gültige Quelle. Es wird kein Lese-Code erzeugt.');
    expect(file(r.files, 'Generated/HudWidgetBase.h')).not.toContain('Source;');
  });
});

describe('Prüfungen', () => {
  it('meldet doppelte Namen, Kollisionen mit dem Projekt und ungültige Bezeichner (FR-P01)', () => {
    const a = createClass(catalog, 'detection', 'ShipPawn', 'Actor');
    const b = createClass(catalog, 'detection', 'ShipPawn', 'Actor');
    const c = createClass(catalog, 'none', '1Kaputt');
    const msgs = generateProject(catalog, project(a, b, c), exampleWorkspace).issues.filter((i) => i.severity === 'error').map((i) => i.message);
    expect(msgs).toContain('Der Klassenname ShipPawn ist doppelt vergeben.');
    expect(msgs.some((m) => m.startsWith('AShipPawn gibt es im Projekt schon.'))).toBe(true);
    expect(msgs).toContain('Nur Buchstaben, Ziffern und Unterstrich, beginnend mit einem Buchstaben.');
  });

  it('meldet kollidierende Kurznamen', () => {
    const a = createClass(catalog, 'detection', 'DetectionComponent');
    const b = createClass(catalog, 'detection', 'DetectionActor', 'Actor');
    const msgs = generateProject(catalog, project(a, b)).issues.map((i) => i.message);
    expect(msgs.some((m) => m.includes('Kurzname Detection kollidiert'))).toBe(true);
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

describe('Preset Terminal', () => {
  const gen = (off: string[] = [], tweak: (spec: ReturnType<typeof createClass>) => ReturnType<typeof createClass> = (s) => s) => {
    let spec = createClass(catalog, 'terminal', 'TerminalWidget');
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    spec = tweak(spec);
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { r, h: file(r.files, 'Generated/TerminalWidgetBase.h'), cpp: file(r.files, 'Generated/TerminalWidgetBase.cpp'), shared: file(r.files, 'Generated/BCS_SharedTypes.h') };
  };

  it('ist ein Widget mit Grundgerüst, Übergabe und Debug als Standard', () => {
    const spec = createClass(catalog, 'terminal', 'TerminalWidget');
    expect(spec.baseType).toBe('UserWidget');
    expect(Object.keys(spec.features).sort()).toEqual(['tm_aim', 'tm_core', 'tm_debug', 'tm_queue']);
  });

  it('arbeitet eine Aufgaben-Warteschlange ab: Einträge mit Anzahl Aktivierungen, editierbar, per Konsole testbar', () => {
    const { h, cpp, shared } = gen();
    expect(h).toContain('class SPACEGAME_API UTerminalWidgetBase : public UUserWidget, public IBcsTerminalHost, public IBcsTerminalQueue');
    for (const fn of ['int32 AddQueueTask(AActor* Entry, int32 Activations);', 'bool MoveQueueTask(int32 Index, int32 Direction);', 'bool RemoveQueueTask(int32 Index);', 'bool SetQueueTaskActivations(int32 Index, int32 Activations);', 'bool RunQueue();', 'void StopQueue();', 'void LogQueue() const;']) {
      expect(h).toContain(fn);
    }
    expect(h).toContain('int32 DefaultActivations = 5;');
    expect(shared).toContain('struct SPACEGAME_API FBcsQueueTask');
    expect(shared).toContain('class SPACEGAME_API IBcsTerminalQueue');
    // Zählt über den Zähler des Turmsystems, löst nur aus, wenn kein Sperrgrund (z. B. Nachladen) vorliegt
    expect(h).toContain('FName ActivationCountField = TEXT("Activations");');
    expect(cpp).toContain('BcsQueueCall::CallWithoutParameters(Turret, BlockReasonFunction, nullptr, &Blocked)');
    expect(cpp).toContain('TickQueue(DeltaTime);');
    // Solange die Warteschlange läuft, geht eine neue Auswahl nicht ans Turmsystem
    expect(cpp).toContain('if (bAutoHandOver && !bSelectionFromSync && !bQueueRunning)');
    for (const cmd of ['Queue', 'QueueAdd', 'QueueRun', 'QueueStop', 'QueueMove', 'QueueSet', 'QueueRemove', 'QueueClear']) expect(cpp).toContain(`TEXT("bcs.Terminal.${cmd}")`);
    // Ein zweiter Turm, der auf eigene Ziele schießt, darf weder auslösen noch mitzählen
    expect(cpp).toContain('ReadNewActivations(Entry)');
    expect(cpp).toMatch(/if \(IsTurretOnEntry\(Turret, Entry\)\)\n\t\t\{\n\t\t\tNew \+=/);
    expect(cpp.indexOf('if (!IsTurretOnEntry(Turret, Entry))')).toBeLessThan(cpp.indexOf('CallWithoutParameters(Turret, TriggerFunction'));
    const without = gen(['tm_queue']);
    expect(without.cpp).not.toContain('bQueueRunning');
    expect(without.cpp).not.toContain('bcs.Terminal.Queue');
    expect(without.h).not.toContain('IBcsTerminalQueue');
  });

  it('hat eine flache Fensterliste mit Platz, Inhalten, Taste und Reitern', () => {
    const { h, shared } = gen();
    expect(h).toContain('TArray<FBcsTerminalWindow> Windows;');
    expect(h).toContain('meta=(TitleProperty="Slot")');
    for (const field of ['FName Slot;', 'TArray<FBcsTerminalWindowContent> Contents;', 'FKey SwitchKey;', 'bool bShowTabs = true;']) expect(shared).toContain(field);
    expect(shared).toContain('meta=(GetOptions="GetWindowSlotOptions")');
    expect(shared).toContain('meta=(MustImplement="/Script/SpaceGame.BcsTerminalContent")');
    // Pro Inhalt nur Klasse, Quellfilter, andere Actors und Only These Actors (Klassen, Namen), keine weitere Verschachtelung
    const content = shared.slice(shared.indexOf('struct SPACEGAME_API FBcsTerminalWindowContent'), shared.indexOf('struct SPACEGAME_API FBcsTerminalWindow\n'));
    expect(content.match(/UPROPERTY\(/g)?.length).toBe(5);
  });

  it('hat eine Helligkeit für alle Fenster und Inhalte, einstellbar im Editor, Blueprint und per Konsole', () => {
    const { h, cpp } = gen();
    expect(h).toMatch(/Category="Terminal", meta=\(ClampMin="0", UIMax="2"\)\)\s+float Brightness = 1\.f;/);
    expect(h).toContain('void SetBrightness(float NewBrightness);');
    expect(cpp).toContain('SetColorAndOpacity(FLinearColor(Brightness, Brightness, Brightness, GetColorAndOpacity().A));');
    expect(cpp).toContain('TEXT("bcs.Terminal.Brightness")');
    expect(gen(['tm_debug']).cpp).not.toContain('bcs.Terminal.Brightness');
  });

  it('kennt Inhalte nur über die Schnittstelle und ist selbst Gastgeber', () => {
    const { h, shared, cpp } = gen();
    expect(h).toContain('class SPACEGAME_API UTerminalWidgetBase : public UUserWidget, public IBcsTerminalHost');
    expect(shared).toContain('#include "UObject/Interface.h"');
    expect(shared.indexOf('#include "UObject/Interface.h"')).toBeLessThan(shared.indexOf('#include "BCS_SharedTypes.generated.h"'));
    expect(shared).toContain('class SPACEGAME_API IBcsTerminalContent');
    expect(shared).toContain('class SPACEGAME_API IBcsTerminalHost');
    expect(cpp).toContain('Cast<IBcsTerminalContent>(Content)');
    expect(cpp).not.toContain('RefreshContacts');
  });

  it('wechselt Inhalte per Reiter, Taste, Blueprint und Standardpositionen', () => {
    const { h, cpp } = gen();
    for (const fn of ['bool SetWindowContent(FName WindowSlot, int32 Index);', 'bool SetWindowContentByLabel(FName WindowSlot, const FString& ContentLabel);', 'bool NextWindowContent(FName WindowSlot);', 'void ResetWindows();', 'bool HandleTerminalKey(FKey Key);']) {
      expect(h).toContain(fn);
    }
    for (const pos of ['Full', 'Left', 'Right', 'Top', 'Bottom', 'TopLeft', 'TopRight', 'BottomLeft', 'BottomRight', 'Center']) expect(cpp).toContain(`TEXT("${pos}")`);
    expect(cpp).toContain('Content->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);');
    expect(cpp).toContain('IsUnderLocation(ScreenPosition)');
  });

  it('hält die Auswahl für alle Fenster und übergibt sie, außer die automatische Übergabe ist aus', () => {
    expect(gen().h).toContain('bool bAutoHandOver = true;');
    expect(gen([], (s) => setParam(s, 'tm_aim', 'autoHandOver', false)).h).toContain('bool bAutoHandOver = false;');
    const { cpp, h } = gen();
    expect(cpp).toContain('HandOverToTurret(Contact);');
    expect(cpp).toContain('Contract->OnTerminalSelectionChanged(SelectedContact.Get());');
    expect(h).toContain('FName ContactListField = TEXT("DetectedActors");');
    expect(h).toContain('FName AimFunction = TEXT("SetAimTarget");');
    expect(gen(['tm_aim']).h).not.toContain('HandOverToTurret');
  });

  it('liest Werte per Name aus den Komponenten, nicht über feste Klassen', () => {
    const { shared } = gen();
    expect(shared).toContain('namespace BcsTerminal');
    expect(shared).toContain('FindPropertyByName(TEXT("Data"))');
  });

  it('ist zur Laufzeit per Konsole testbar, außer in Shipping-Builds', () => {
    const { cpp, h } = gen();
    for (const cmd of ['List', 'Refresh', 'Windows', 'Show', 'Contents', 'Select', 'Next', 'Clear', 'HandOver', 'AimClear', 'Debug']) expect(cpp).toContain(`TEXT("bcs.Terminal.${cmd}")`);
    expect(cpp).toContain('#if !UE_BUILD_SHIPPING');
    expect(h).toContain('void LogTerminal() const;');
    expect(gen(['tm_debug']).cpp).not.toContain('bcs.Terminal');
  });

  it('verträgt sich mit Inhalten, Erfassungs- und Turmsystem im selben Projekt', () => {
    const terminal = createClass(catalog, 'terminal', 'TerminalWidget');
    const map = createClass(catalog, 'terminal_content', 'TerminalMapContent');
    const nav = enableFeature(catalog, disableFeature(catalog, createClass(catalog, 'terminal_content', 'TerminalNavContent'), 'tc_map').spec, 'tc_nav').spec;
    const status = enableFeature(catalog, disableFeature(catalog, createClass(catalog, 'terminal_content', 'TerminalStatusContent'), 'tc_map').spec, 'tc_status').spec;
    const detection = createClass(catalog, 'detection', 'ShipDetectionComponent');
    const turret = createClass(catalog, 'turret', 'TurretComponent');
    const r = generateProject(catalog, { ...project(terminal), classes: [terminal, map, nav, status, detection, turret] });
    expect(errors(r)).toEqual([]);
    expect(r.issues).toEqual([]);
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    for (const t of ['struct SPACEGAME_API FTerminalContact', 'struct SPACEGAME_API FDetectedActor', 'enum class ETerminalSystemState', 'class SPACEGAME_API IBcsTerminalContent', 'namespace BcsTerminal']) {
      expect(shared.split(t).length - 1).toBe(1);
    }
  });
});

describe('Preset Terminal-Inhalt', () => {
  const gen = (type: 'tc_map' | 'tc_nav' | 'tc_status' | 'tc_helm' | 'tc_queue' | 'tc_aircraft' = 'tc_map', name = 'TerminalMapContent') => {
    let spec = createClass(catalog, 'terminal_content', name);
    if (type !== 'tc_map') spec = enableFeature(catalog, disableFeature(catalog, spec, 'tc_map').spec, type).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { spec, h: file(r.files, `Generated/${name}Base.h`), cpp: file(r.files, `Generated/${name}Base.cpp`) };
  };

  it('hat pro Klasse genau einen Inhaltstyp, Standard ist die Karte mit Seekarte', () => {
    expect(Object.keys(gen().spec.features).sort()).toEqual(['tc_chart', 'tc_core', 'tc_debug', 'tc_map']);
    // Ein anderer Typ statt der Karte
    expect(Object.keys(gen('tc_nav', 'TerminalNavContent').spec.features).sort()).toEqual(['tc_core', 'tc_debug', 'tc_nav']);
  });

  it('gibt und nimmt Actors über Kanäle, jeder Typ nur seine eigenen', () => {
    const map = gen();
    expect(map.h).toContain('public IBcsTerminalContent, public IBcsTerminalExchange');
    expect(map.h).toContain('TArray<FBcsExchangeInput> ExchangeInputs;');
    expect(map.cpp).toContain('AddMapChannels(OutOutputs, OutInputs);');
    expect(map.cpp).not.toContain('AddQueueChannels');
    // Inhalte lesen ihre Exchange Inputs bei jedem Auffrischen, ein genommener Actor wird gezeigt
    expect(map.cpp).toMatch(/::RefreshContent\(\)\s*\{\s*UpdateSourceActors\(\);\s*UpdateOnlyActors\(\);\s*UpdateScreenTags\(\);\s*UpdateExchangeInputs\(\);/);
    expect(map.cpp).toContain('if (ReceivedActor.IsValid())');
    expect(map.cpp).toContain('TEXT("bcs.TerminalMap.Exchange")');
    expect(map.cpp).toContain('TEXT("bcs.TerminalMap.Send")');
    const nav = gen('tc_nav', 'TerminalNavContent');
    expect(nav.h).toContain('public IBcsTerminalExchange');
    expect(nav.cpp).not.toMatch(/Add\w+Channels\(/);
    const tasks = gen('tc_queue', 'TerminalTasksContent');
    expect(tasks.cpp).toContain('bUsed = ReceiveQueueExchange(Channel, Actor);');
  });

  it('begrenzt Inhalte auf bestimmte Actors (Only These Actors)', () => {
    const terminal = generateProject(catalog, project(createClass(catalog, 'terminal', 'TerminalWidget')));
    expect(errors(terminal)).toEqual([]);
    expect(file(terminal.files, 'Generated/BCS_SharedTypes.h')).toContain('TArray<TSubclassOf<AActor>> OnlyActorClasses;');
    expect(file(terminal.files, 'Generated/TerminalWidgetBase.cpp')).toContain('Contract->SetContentOnlyActors(Entry.OnlyActorClasses, Entry.OnlyActors);');
    const status = gen('tc_status', 'TerminalStatusContent');
    expect(status.h).toContain('TArray<TSubclassOf<AActor>> OnlyActorClasses;');
    expect(status.cpp).toContain('TEXT("bcs.TerminalStatus.OnlyActors")');
    expect(status.cpp).toContain('for (UObject* Source : GetContentSources())');
    // Die Karte liest weiter das eigene Erfassungssystem und lässt nur Kontakte weg
    const map = gen();
    expect(map.cpp).toContain('for (UObject* Source : GetUnfilteredSources())');
    expect(map.cpp).toContain('!IsActorAllowed(ContactActor)');
    const list = gen('tc_aircraft', 'TerminalAircraftContent');
    expect(list.cpp).toContain('if (!Aircraft || !IsActorAllowed(Aircraft))');
    expect(list.cpp).toContain('!Cast<IBcsAircraft>(Aircraft) || !IsActorAllowed(Aircraft)');
  });

  it('erfüllt die Inhalt-Schnittstelle und frischt nur den eigenen Typ auf', () => {
    const map = gen();
    expect(map.h).toContain('class SPACEGAME_API UTerminalMapContentBase : public UUserWidget, public IBcsTerminalContent');
    expect(map.h).toContain('FText Label = FText::FromString(TEXT("Map"));');
    expect(map.cpp).toContain('RefreshContacts();');
    expect(map.cpp).not.toContain('RefreshNav();');
    const status = gen('tc_status', 'TerminalStatusContent');
    expect(status.h).toContain('FText Label = FText::FromString(TEXT("Status"));');
    expect(status.cpp).toContain('RefreshSystems();');
  });

  it('Aufgaben: Eintrag übernehmen, Anzahl, bestätigen, Liste bearbeiten, über die Warteschlange des Terminals', () => {
    const { h, cpp, spec } = gen('tc_queue', 'TerminalTasksContent');
    expect(Object.keys(spec.features).sort()).toEqual(['tc_core', 'tc_debug', 'tc_queue']);
    expect(h).toContain('FText Label = FText::FromString(TEXT("Tasks"));');
    for (const fn of ['bool TakeSelectedEntry();', 'int32 ConfirmTask();', 'void ChangeDraftActivations(int32 Delta);', 'bool MoveTaskUp(int32 Index);', 'bool MoveTaskDown(int32 Index);', 'bool RemoveTask(int32 Index);', 'bool RunQueue();']) {
      expect(h).toContain(fn);
    }
    expect(cpp).toContain('Cast<IBcsTerminalQueue>(Terminal.Get())');
    expect(cpp).toContain('RefreshQueue();');
    expect(cpp).toContain('LogQueueContent();');
    expect(cpp).toContain('TEXT("bcs.TerminalTasks.Confirm")');
    expect(gen().cpp).not.toContain('bcs.TerminalMap.Confirm');
    for (const other of ['tc_map', 'tc_nav', 'tc_status', 'tc_helm', 'tc_camera', 'tc_values']) expect(enableFeature(catalog, spec, other).blocked, other).toBeTruthy();
  });

  it('Aufgaben: Auswahl wahlweise von einem anderen Terminal, Standard bleibt das eigene', () => {
    const { h, cpp } = gen('tc_queue', 'TerminalTasksContent');
    expect(h).toContain('FName SelectionSourceTag;');
    expect(h).toContain('FString SelectionSourceName;');
    expect(h).toContain('Category="Queue|Selection"');
    for (const fn of ['void SetSelectionSourceTerminal(UUserWidget* NewSource);', 'UUserWidget* GetSelectionSourceTerminal() const;', 'UUserWidget* FindSelectionSource();', 'AActor* GetSourceSelection() const;']) {
      expect(h).toContain(fn);
    }
    // Ohne Tag, Name und Referenz bleibt die Auswahl des eigenen Terminals
    expect(cpp).toMatch(/if \(SelectionSourceTag\.IsNone\(\) && SelectionSourceName\.IsEmpty\(\)\)\s*\{\s*return Terminal\.Get\(\);/);
    expect(cpp).toContain('return GetTerminalSelection();');
    // Übernehmen und Bestätigen lesen die Auswahl der Quelle
    expect(cpp).toContain('AActor* Selected = GetSourceSelection();');
    expect(cpp).toContain('DraftEntry.IsValid() ? DraftEntry.Get() : GetSourceSelection();');
    // Andere Terminals: Bildschirm im Level per Widget Component, Tag an Component oder Actor
    expect(cpp).toContain('TObjectIterator<UWidgetComponent>');
    // Die Suche ist die gemeinsame des Datenaustauschs (tc_core), nur Terminals außer dem eigenen
    expect(cpp).toContain('Owner->ActorHasTag(Tag)');
    expect(cpp).toContain('FoundSelectionSource = SearchExchangeScreen(SelectionSourceTag, SelectionSourceName, true);');
    expect(cpp).toContain('#include "Components/WidgetComponent.h"');
    expect(cpp).toContain('TEXT("bcs.TerminalTasks.Source")');
    expect(gen().cpp).not.toContain('TEXT("bcs.TerminalMap.Source")');
    expect(gen().cpp).not.toContain('SelectionSourceTag');
  });

  it('Aufgaben-Inhalt und Terminal mit Warteschlange teilen sich Schnittstelle und Aufgaben-Struct', () => {
    const terminal = createClass(catalog, 'terminal', 'TerminalWidget');
    const tasks = createTerminalContent(catalog, 'tc_queue', 'TerminalTasksContent');
    const turret = createClass(catalog, 'turret', 'TurretComponent');
    const r = generateProject(catalog, { ...project(terminal), classes: [terminal, tasks, turret] });
    expect(errors(r)).toEqual([]);
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    for (const t of ['struct SPACEGAME_API FBcsQueueTask', 'class SPACEGAME_API IBcsTerminalQueue', 'enum class EBcsQueueTaskState']) expect(shared.split(t).length - 1).toBe(1);
    // Das Turmsystem zählt jede Aktivierung als Ausgabe, die Warteschlange liest sie per Name
    expect(shared).toMatch(/int32 Activations\b/);
    expect(file(r.files, 'Generated/TurretComponentBase.h')).toContain('int32 GetActivationCount() const { return ShotCounter; }');
  });

  it('wählt über das Terminal, damit alle Fenster mitziehen', () => {
    const { cpp } = gen();
    expect(cpp).toContain('return SetTerminalSelection(Contact);');
    expect(cpp).toContain('Host->SetHostSelection(Contact)');
  });

  it('hat Debug-Befehle unter dem Kurznamen ohne Content', () => {
    const { cpp, h } = gen();
    for (const cmd of ['List', 'Refresh', 'Zoom', 'Debug']) expect(cpp).toContain(`TEXT("bcs.TerminalMap.${cmd}")`);
    expect(h).toContain('void LogTerminalMap() const;');
    expect(gen('tc_nav', 'TerminalNavContent').cpp).not.toContain('bcs.TerminalNav.Zoom');
  });

  it('HELM liest die Werte der Schiffsbewegung und der Drohnenkamera per Name', () => {
    const { h, cpp, spec } = gen('tc_helm', 'TerminalHelmContent');
    expect(Object.keys(spec.features).sort()).toEqual(['tc_core', 'tc_debug', 'tc_helm']);
    expect(h).toContain('FText Label = FText::FromString(TEXT("Helm"));');
    expect(cpp).toContain('RefreshHelm();');
    expect(cpp).toContain('LogHelm();');
    for (const [prop, value] of [
      ['HeadingField', 'Heading'],
      ['SpeedField', 'SpeedKnots'],
      ['MaxSpeedField', 'MaxSpeedKnots'],
      ['ThrottleField', 'Throttle'],
      ['OrderedThrottleField', 'OrderedThrottle'],
      ['RudderField', 'Rudder'],
      ['OrderedRudderField', 'OrderedRudder'],
      ['MaxRudderField', 'MaxRudderAngle'],
      ['HeelField', 'Heel'],
      ['TurnRateField', 'TurnRate'],
      ['DroneStateField', 'DroneState'],
    ]) {
      expect(h).toContain(`FName ${prop} = TEXT("${value}");`);
    }
    expect(cpp).toContain('BcsTerminal::CallFunction(Source, TEXT("ToggleDrone"), Player)');
  });

  it('HELM zeichnet Kompassband, Kompassrose, Krängung, Ruder, Fahrhebel und Text, jedes Teil abschaltbar', () => {
    const { h, cpp } = gen('tc_helm', 'TerminalHelmContent');
    for (const part of ['Tape', 'Rose', 'Heel', 'Rudder', 'Throttle', 'Info']) {
      expect(h).toContain(`bool bShow${part} = true;`);
      expect(h).toContain(`TObjectPtr<UWidget> Helm${part};`);
    }
    for (const fn of ['DrawCompassTape', 'DrawCompassRose', 'DrawHeel', 'DrawRudder', 'DrawThrottle', 'DrawInfo']) expect(cpp).toContain(`${fn}(Context, Min, Size, Scale);`);
    expect(h).toContain('float TapeSpan = 90.f;');
    expect(h).toContain('bool bRoseHeadingUp = true;');
    // Der Kurzname ohne Content, Drohne per Konsole
    expect(cpp).toContain('TEXT("bcs.TerminalHelm.Drone")');
    expect(h).toContain('void LogTerminalHelm() const;');
  });

  it('Helligkeit pro Inhalt, eigene Zeichnungen und Bilder folgen der Helligkeit des Terminals', () => {
    for (const [type, name] of [['tc_map', 'TerminalMapContent'], ['tc_helm', 'TerminalHelmContent']] as const) {
      const { h, cpp } = gen(type, name);
      expect(h).toContain('float Brightness = 1.f;');
      expect(h).toContain('void SetContentBrightness(float NewBrightness);');
      expect(cpp).toContain('BeginContentPaint(InWidgetStyle);');
      expect(cpp).toContain('InWidgetStyle.GetColorAndOpacityTint()');
      expect(cpp).toContain(`TEXT("bcs.${name.replace('Content', '')}.Brightness")`);
    }
  });

  it('Symbole lassen sich durch eigene Bilder ersetzen, ohne Bild bleibt die Zeichnung', () => {
    const helm = gen('tc_helm', 'TerminalHelmContent');
    for (const brush of ['HullImage', 'ShipImage', 'RoseImage']) {
      expect(helm.h).toContain(`FSlateBrush ${brush};`);
      expect(helm.cpp).toContain(`HasContentImage(${brush})`);
    }
    expect(helm.cpp).toContain('DrawContentImage(Context, HullImage, Center');
    const map = gen();
    for (const brush of ['ShipImage', 'ContactImage']) expect(map.h).toContain(`FSlateBrush ${brush};`);
    expect(map.cpp).toContain('FSlateDrawElement::MakeRotatedBox');
  });

  it('HELM schließt die anderen Inhaltstypen aus', () => {
    const { spec } = gen('tc_helm', 'TerminalHelmContent');
    // Ein zweiter Inhaltstyp lässt sich nicht dazuschalten
    expect(enableFeature(catalog, spec, 'tc_map').blocked).toBeTruthy();
  });
});

describe('Kamera für Terminal (allgemeiner Baustein cam)', () => {
  const gen = (presetId: string, name: string, ids: string[] = ['cam'], base?: Parameters<typeof createClass>[3]) => {
    let spec = createClass(catalog, presetId, name, base);
    for (const id of ids) {
      const r = enableFeature(catalog, spec, id);
      expect(r.blocked).toBeUndefined();
      spec = r.spec;
    }
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    const n = classNames(spec.name, spec.baseType);
    return { spec, short: n.short, h: file(r.files, `Generated/${n.baseFile}.h`), cpp: file(r.files, `Generated/${n.baseFile}.cpp`), shared: file(r.files, 'Generated/BCS_SharedTypes.h') };
  };

  it('ist standardmäßig aus und nur für Scene Component und Actor', () => {
    expect('cam' in createClass(catalog, 'turret', 'TurretComponent').features).toBe(false);
    expect(enableFeature(catalog, createClass(catalog, 'health', 'HealthComponent'), 'cam').blocked).toBeTruthy();
    expect(enableFeature(catalog, createClass(catalog, 'terminal', 'TerminalWidget'), 'cam').blocked).toBeTruthy();
  });

  it('erfüllt IBcsCameraSource und sitzt am Socket Camera… oder am gewählten Mesh', () => {
    const { h, cpp, shared } = gen('turret', 'TurretComponent');
    expect(h).toContain('class SPACEGAME_API UTurretComponentBase : public USceneComponent, public IBcsCameraSource');
    expect(shared).toContain('class SPACEGAME_API IBcsCameraSource');
    expect(h).toContain('meta=(GetOptions="GetCameraMeshOptions"))\n\tFName CameraMesh;');
    expect(h).toContain('meta=(GetOptions="GetCameraSocketOptions"))\n\tFName CameraSocket;');
    expect(h).toContain('FTransform CameraOffset;');
    expect(cpp).toContain('SocketName.ToString().StartsWith(TEXT("Camera"))');
    expect(cpp).toContain('CameraCapture->SetupAttachment(Parent, Socket);');
    expect(cpp).toContain('return CameraOffset * GetCameraSocketFrame(Socket) * Base;');
    // Am Actor ohne Socket die Wurzel, am Component das Component selbst
    expect(cpp).toContain('return const_cast<UTurretComponentBase*>(this);');
    expect(gen('none', 'CameraMastActor').cpp).toContain('return GetRootComponent();');
  });

  it('nimmt nur auf, solange jemand zusieht, mit Bildrate, günstiger Qualität und Obergrenze', () => {
    const { h, cpp } = gen('turret', 'TurretComponent');
    expect(cpp).toContain('CameraCapture->bCaptureEveryFrame = false;');
    expect(cpp).toContain('if (CameraViewers.Num() == 0 || !IsCameraAvailable())');
    expect(cpp).toContain('BcsCamera::TakeSlot(this, GetMaxActiveCameras())');
    expect(cpp).toContain('TEXT("bcs.Camera.MaxActive")');
    expect(cpp).toContain('CameraCapture->CaptureScene();');
    expect(h).toContain('EBcsCameraQuality CameraQuality = EBcsCameraQuality::Cheap;');
    expect(h).toContain('float CaptureRate = 30.f;');
    expect(cpp).toContain('Flags.SetLumenGlobalIllumination(bFull);');
    expect(cpp).toContain('Flags.SetEyeAdaptation(false);');
    // Mit Zustand nimmt eine Kamera offline nicht auf
    expect(cpp).toContain('return bCameraEnabled && IsBcsEnabled() && IsOnline();');
  });

  it('ist per Konsole und Blueprint testbar, außer in Shipping-Builds', () => {
    const { h, cpp } = gen('turret', 'TurretComponent');
    expect(cpp).toContain('TEXT("bcs.Turret.Camera")');
    expect(unguardedConsoleLines(cpp)).toEqual([]);
    expect(h).toMatch(/UFUNCTION\(BlueprintCallable, Category="Debug"\)\s+void LogCamera\(\) const;/);
    expect(cpp).toContain('TEXT("bcs.Turret.Debug")');
    expect(cpp).toContain('DrawDebugCamera(GetWorld()');
    expect(cpp).toContain('UDebugDrawService::Register(TEXT("Game")');
  });

  it('Create Sockets From Meshes legt für Camera-Sockets keinen Turm-Socket an und füllt die Kamera', () => {
    const withCam = gen('turret', 'TurretComponent');
    expect(withCam.cpp).toContain('CameraSocket = FName(*SocketPart);');
    const without = gen('turret', 'TurretComponent', []);
    expect(without.cpp).toContain('SocketPart.StartsWith(TEXT("Camera"))');
    expect(without.cpp).not.toContain('CameraSocket = FName(*SocketPart);');
  });
});

describe('Socket-Achsen (tu_core und cam)', () => {
  const count = (text: string, part: string) => text.split(part).length - 1;
  const gen = (presetId: string, ids: string[], change: (s: ReturnType<typeof createClass>) => ReturnType<typeof createClass> = (s) => s) => {
    let spec = createClass(catalog, presetId);
    for (const id of ids) spec = enableFeature(catalog, spec, id).spec;
    spec = change(spec);
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    const n = classNames(spec.name, spec.baseType);
    return { short: n.short, h: file(r.files, `Generated/${n.baseFile}.h`), cpp: file(r.files, `Generated/${n.baseFile}.cpp`), shared: file(r.files, 'Generated/BCS_SharedTypes.h') };
  };

  it('gilt für alle Sockets, Standard Blender-Export, einmal pro Klasse auch mit Turm und Kamera', () => {
    const { h, cpp, shared, short } = gen('turret', ['cam']);
    expect(shared).toContain('enum class EBcsSocketAxes : uint8');
    expect(shared).toContain('inline FQuat Frame(EBcsSocketAxes Axes, EBcsSocketAxis CustomForward, EBcsSocketAxis CustomUp)');
    expect(count(h, 'EBcsSocketAxes SocketAxes = EBcsSocketAxes::BlenderExport;')).toBe(1);
    expect(count(h, 'void SetSocketAxes(EBcsSocketAxes NewAxes);')).toBe(1);
    expect(count(cpp, `TEXT("bcs.${short}.SocketAxes")`)).toBe(1);
    // Turm: Auto-Achsen, Effekte und Projektile folgen der Einstellung, die Kamera auch
    expect(cpp).toContain('Runtime.AxisVector = ResolveAxis(Config.Axis, Up);');
    expect(cpp).toContain('const FTransform Point = GetAlignedSocketTransform(Index);');
    expect(cpp).toContain('BcsEffects::Spawn(GetWorld(), Effect, GetAlignedSocketTransform(Index)');
    expect(cpp).toContain('CameraCapture->SetRelativeTransform(CameraOffset * GetCameraSocketFrame(Socket));');
    expect(cpp).toMatch(/void UTurretComponentBase::ApplySocketAxes\(\)\n\{\n\tUpdateSocketAxes\(\);\n\tif \(CameraCapture\)/);
  });

  it('bringt die Kamera ohne Turm selbst mit und ist im Preset wählbar', () => {
    const { h, cpp, short } = gen('none', ['cam'], (s) => setParam(s, 'cam', 'socketAxes', 'Unreal'));
    expect(h).toContain('EBcsSocketAxes SocketAxes = EBcsSocketAxes::Unreal;');
    expect(h).toContain('EBcsSocketAxis SocketForwardAxis = EBcsSocketAxis::X;');
    expect(cpp).toContain(`TEXT("bcs.${short}.SocketAxes")`);
    expect(cpp).not.toContain('UpdateSocketAxes();');
  });
});

describe('Mehrere Erfassungssysteme am Actor (tu_core)', () => {
  const r = generateProject(catalog, { ...project(createClass(catalog, 'turret', 'TurretComponent')) });
  const cpp = r.files.find((f) => f.path.endsWith('TurretComponentBase.cpp'))!.content;

  it('nimmt Ziele aus allen Listen, nicht nur aus der ersten gefundenen', () => {
    const read = cpp.slice(cpp.indexOf('::ReadAllowedTargets()\n{'), cpp.indexOf('::ReadDetectionSelection() const\n{'));
    expect(read).toContain('for (const TWeakObjectPtr<UActorComponent>& Detection : DetectionComponents)');
    expect(read).toContain('AllowedTargets.AddUnique(Actor);');
  });

  it('bestimmt das erste nach der Reihenfolge im Blueprint, die im gepackten Spiel gleich bleibt', () => {
    const find = cpp.slice(cpp.indexOf('::FindDetections()\n{'), cpp.indexOf('::ReadAllowedTargets()\n{'));
    expect(find).toContain('Owner->BlueprintCreatedComponents.IndexOfByKey(Component)');
  });
});

describe('Komponenten in der Reihenfolge des Blueprints (BcsTerminal)', () => {
  it('ist in allen Bausteinen gleich, damit sie sich eine Definition teilen', () => {
    const codes = ['ai_core', 'fx_value', 'sp_core', 'tc_core', 'tm_core'].map(
      (id) => JSON.stringify(catalog.featureById.get(id)).match(/inline TArray<UObject\*> GetSources.*?FindField\(/)?.[0],
    );
    expect(codes[0]).toContain('for (UActorComponent* Component : Actor->BlueprintCreatedComponents)');
    expect(new Set(codes).size).toBe(1);
  });

  it('das eigene Schiff hat Vorrang vor anderen Actors mit demselben TargetActorTag', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'terminal', 'TerminalWidget')));
    const cpp = r.files.find((f) => f.path.endsWith('TerminalWidgetBase.cpp'))!.content;
    const find = cpp.slice(cpp.indexOf('::ResolveTaggedActor()\n{'));
    expect(find.indexOf('OwnPawn->ActorHasTag(TargetActorTag)')).toBeGreaterThan(0);
    expect(find.indexOf('OwnPawn->ActorHasTag(TargetActorTag)')).toBeLessThan(find.indexOf('TActorIterator<AActor>'));
  });
});

describe('Flughafen und Tower im gepackten Spiel', () => {
  const r = generateProject(catalog, project(createTerminalContent(catalog, 'tc_atc', 'TowerContent')));
  const cpp = file(r.files, 'Generated/TowerContentBase.cpp');
  const body = (head: string) => {
    const from = cpp.indexOf(head);
    expect(from).toBeGreaterThan(-1);
    return cpp.slice(from, cpp.indexOf('\n}\n', from));
  };

  it('Bildschirme und Flughäfen kommen in fester Reihenfolge, die des eigenen Schiffs zuerst', () => {
    for (const head of ['::SearchExchangeScreens(', '::ScanAirports()\n{']) {
      const code = body(head);
      expect(code).toContain('IsComponentBefore(A, B, OwnActor)');
      expect(code.indexOf('.Sort(')).toBeGreaterThan(code.indexOf('TObjectIterator<'));
    }
    expect(body('::IsComponentBefore(')).toContain('OwnerA->BlueprintCreatedComponents');
  });

  it('passen mehrere Bildschirme zur Zielquelle, zählt der erste, der ein Ziel gibt', () => {
    expect(body('::FindDestinationSource()\n{')).toContain('SearchExchangeScreens(DestinationSourceTag, DestinationSourceName, false, Screens)');
    const read = body('::ReadDestinationSource(');
    expect(read.match(/for \(UObject\* Source : Sources\)/g)).toHaveLength(2);
    expect(read).toContain('Partners.Contains(');
  });

  it('sucht die Zielquelle weiter, auch wenn schon ein Bildschirm gefunden ist', () => {
    expect(body('::UpdateDestinationSource()\n{')).toContain('if (bChanged || Now >= NextDestinationSearchTime)');
  });

  it('das Startbahn-Raster gibt keine Bahn der Liste als Ziel aus', () => {
    expect(body('::GetAtcExchange(')).toContain('AtcView == EBcsAtcView::Runways ? GetPassedDestination() : GetSelectedDestinationActor()');
  });

  it('der Flughafen liest seine Meshes in der Reihenfolge des Blueprints', () => {
    const airport = generateProject(catalog, project(createClass(catalog, 'airport', 'AirportComponent')));
    const code = file(airport.files, 'Generated/AirportComponentBase.cpp');
    const scan = code.slice(code.indexOf('::RescanRunways()\n{'));
    expect(scan.indexOf('Meshes.Sort(')).toBeGreaterThan(0);
    expect(scan.indexOf('Meshes.Sort(')).toBeLessThan(scan.indexOf('GetAllSocketNames()'));
  });
});

describe('Feste Reihenfolge auch bei Kamera, Effekt-Auslöser und Terminal im gepackten Spiel', () => {
  const definitions = (id: string, head: string) => {
    const all = catalog.featureById.get(id)!.slots!.definitions as string | string[];
    const text = [all].flat().join('\n');
    const from = text.indexOf(head);
    expect(from).toBeGreaterThan(-1);
    return text.slice(from, text.indexOf('\n}\n', from));
  };

  it('die Kamera nimmt das erste Mesh mit Sockel nach der Reihenfolge im Blueprint', () => {
    const code = definitions('cam', '::CollectCameraMeshes(TArray');
    expect(code).toContain('CameraOwner->BlueprintCreatedComponents');
    expect(code.indexOf('Meshes.Sort(')).toBeLessThan(code.indexOf('OutMeshes.Add(Mesh)'));
  });

  it('mehrere Actors mit demselben Tag kommen in fester Reihenfolge', () => {
    expect(definitions('fx_value', '::FindValueSource(')).toContain('Actors.Sort(');
    expect(definitions('tm_core', '::ResolveTaggedActor()')).toContain('It->GetName() < TaggedActor->GetName()');
    for (const head of ['::FindSourceActors()', '::UpdateOnlyActors()']) {
      expect(definitions('tc_core', head)).toContain('SortActors(Found, GetContentActor())');
    }
  });
});

describe('Physikneutrale Turmteile (tu_core)', () => {
  const gen = (change: (s: ReturnType<typeof createClass>) => ReturnType<typeof createClass> = (s) => s) => {
    const spec = change(createClass(catalog, 'turret', 'TurretComponent'));
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { h: file(r.files, 'Generated/TurretComponentBase.h'), cpp: file(r.files, 'Generated/TurretComponentBase.cpp') };
  };

  it('ist standardmäßig an: kein Welding, keine Simulation, Kollision nur für Abfragen', () => {
    const { h, cpp } = gen();
    expect(h).toContain('bool bPhysicsNeutralParts = true;');
    expect(h).toContain('ETurretPartCollision PartCollision = ETurretPartCollision::QueryOnly;');
    expect(cpp).toContain('ApplyPartPhysics();\n\tResolveSockets();');
    expect(cpp).toContain('Mesh->BodyInstance.bAutoWeld = false;');
    expect(cpp).toContain('Mesh->UnWeldFromParent();');
    expect(cpp).toContain('Mesh->SetSimulatePhysics(false);');
    expect(cpp).toContain('TEXT("bcs.Turret.Physics")');
    expect(h).toContain('void LogPartPhysics() const;');
  });

  it('ist abschaltbar', () => {
    const { h } = gen((s) => setParam(setParam(s, 'tu_core', 'physicsNeutral', false), 'tu_core', 'partCollision', 'NoCollision'));
    expect(h).toContain('bool bPhysicsNeutralParts = false;');
    expect(h).toContain('PartCollision = ETurretPartCollision::NoCollision;');
  });
});

describe('Terminal-Inhalt Kamerasicht', () => {
  const content = () => enableFeature(catalog, disableFeature(catalog, createClass(catalog, 'terminal_content', 'TerminalCameraContent'), 'tc_map').spec, 'tc_camera').spec;
  const gen = () => {
    const spec = content();
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { spec, h: file(r.files, 'Generated/TerminalCameraContentBase.h'), cpp: file(r.files, 'Generated/TerminalCameraContentBase.cpp') };
  };

  it('ist ein eigener Inhaltstyp, der die anderen ausschließt', () => {
    const { spec, h } = gen();
    expect(Object.keys(spec.features).sort()).toEqual(['tc_camera', 'tc_core', 'tc_debug']);
    expect(h).toContain('FText Label = FText::FromString(TEXT("Camera"));');
    expect(enableFeature(catalog, spec, 'tc_map').blocked).toBeTruthy();
  });

  it('sieht der Kamera nur zu, solange das Fenster den Inhalt zeigt', () => {
    const { cpp } = gen();
    expect(cpp).toContain('bContentShown = bShown;\n\t// The camera only captures while a window shows it\n\tUpdateCameraWatch();');
    expect(cpp).toContain('UObject* Wanted = bContentShown ? GetShownCamera() : nullptr;');
    expect(cpp).toContain('Watched->AcquireCameraView(this);');
    expect(cpp).toMatch(/void UTerminalCameraContentBase::NativeDestruct\(\)\n\{\n\tif \(IBcsCameraSource\* Watched/);
  });

  it('zeichnet Bild, Mittelmarkierung und Markierung der gemeinsamen Auswahl', () => {
    const { h, cpp } = gen();
    for (const p of ['bool bShowCrosshair = true;', 'bool bShowTargetMarker = true;', 'bool bShowInfo = true;', 'FKey NextCameraKey = FKey(TEXT("C"));']) expect(h).toContain(p);
    expect(cpp).toContain('FSlateDrawElement::MakeBox(');
    expect(cpp).toContain('const AActor* Selected = GetTerminalSelection();');
    expect(cpp).toContain('ProjectToCamera(*Camera, Aspect, Selected->GetActorLocation(), Picture)');
  });

  it('schaltet per Taste durch die Kameras, das Terminal reicht die Taste weiter', () => {
    const { cpp } = gen();
    expect(cpp).toContain('return NextCameraKey.IsValid() && Key == NextCameraKey && NextCamera();');
    expect(cpp).toContain('bool UTerminalCameraContentBase::HandleContentKey(const FKey& Key)\n{\n\treturn HandleCameraKey(Key);');
    expect(cpp).toContain('TEXT("bcs.TerminalCamera.NextCamera")');
    const terminal = generateProject(catalog, project(createClass(catalog, 'terminal', 'TerminalWidget')));
    const tcpp = file(terminal.files, 'Generated/TerminalWidgetBase.cpp');
    expect(tcpp).toContain('bUsed |= Contract->HandleContentKey(Key);');
    expect(tcpp).toContain('TEXT("bcs.Terminal.Cameras")');
  });

  it('verträgt sich mit Terminal, Turmsystem mit Kamera und Erfassungssystem mit Kamera im selben Projekt', () => {
    const terminal = createClass(catalog, 'terminal', 'TerminalWidget');
    const turret = enableFeature(catalog, createClass(catalog, 'turret', 'TurretComponent'), 'cam').spec;
    const detection = enableFeature(catalog, createClass(catalog, 'detection', 'ShipDetectionComponent'), 'cam').spec;
    const r = generateProject(catalog, { ...project(terminal), classes: [terminal, content(), createClass(catalog, 'terminal_content', 'TerminalMapContent'), turret, detection] });
    expect(errors(r)).toEqual([]);
    expect(r.issues).toEqual([]);
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    for (const t of ['class SPACEGAME_API IBcsCameraSource', 'namespace BcsCamera', 'enum class EBcsCameraQuality', 'class SPACEGAME_API IBcsTerminalContent']) {
      expect(shared.split(t).length - 1).toBe(1);
    }
  });
});

describe('Ausgaben mit Anzeigenamen und Einheit (für die Werteliste)', () => {
  it('markiert die Data-Struktur und schreibt Anzeigename und Einheit in die Felder', () => {
    const spec = enableFeature(catalog, createClass(catalog, 'detection', 'ShipDetectionComponent'), 'e_sweep').spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    expect(shared).toContain('USTRUCT(BlueprintType, meta=(BcsData))\nstruct SPACEGAME_API FShipDetectionData');
    // Umlaute werden für den generierten Code umschrieben, Units nur für Einheiten, die UHT kennt
    expect(shared).toContain('meta=(DisplayName="Naechster Kontakt", Units="cm", BcsUnit="cm"))\n\tfloat NearestDistance');
    expect(shared).toContain('meta=(DisplayName="Abtastwinkel", Units="deg", BcsUnit="deg"))\n\tfloat SweepAngle');
    expect(shared).toContain('meta=(DisplayName="Kontakte"))\n\tint32 ContactCount');
  });

  it('gibt Einheiten, die UHT nicht prüft, nur als BcsUnit aus', () => {
    const outputs = catalog.features.flatMap((b) => b.ausgaben ?? []);
    expect(outputs.length).toBeGreaterThan(40);
    for (const o of outputs) expect(o.label, o.name).toBeTruthy();
    const kw = outputs.find((o) => o.einheit === 'kW');
    expect(kw).toBeDefined();
    expect(unitText('kW')).toBe('kW');
    expect(unitText('°/s')).toBe('deg/s');
    expect(unitText('cm/s²')).toBe('cm/s2');
  });
});

describe('Terminal-Inhalt Werteliste', () => {
  const content = (extra: string[] = []) => {
    let spec = enableFeature(catalog, disableFeature(catalog, createClass(catalog, 'terminal_content', 'TerminalValuesContent'), 'tc_map').spec, 'tc_values').spec;
    for (const id of extra) spec = enableFeature(catalog, spec, id).spec;
    return spec;
  };
  const gen = () => {
    const spec = content();
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { spec, r, h: file(r.files, 'Generated/TerminalValuesContentBase.h'), cpp: file(r.files, 'Generated/TerminalValuesContentBase.cpp') };
  };

  it('ist ein eigener Inhaltstyp, der die anderen ausschließt', () => {
    const { spec, h } = gen();
    expect(Object.keys(spec.features).sort()).toEqual(['tc_core', 'tc_debug', 'tc_values']);
    expect(h).toContain('FText Label = FText::FromString(TEXT("Values"));');
    for (const other of ['tc_map', 'tc_nav', 'tc_status', 'tc_helm', 'tc_camera']) expect(enableFeature(catalog, spec, other).blocked, other).toBeTruthy();
  });

  it('bietet im Dropdown alle Ausgaben der generierten Klassen an und übernimmt Name und Einheit', () => {
    const { r, h, cpp } = gen();
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    expect(shared).toContain('struct SPACEGAME_API FBcsValueRow');
    expect(shared).toContain('meta=(GetOptions="GetValueOptions"))\n\tFName Value;');
    expect(h).toContain('TArray<FBcsValueRow> Rows;');
    expect(cpp).toContain('if (!It->HasMetaData(TEXT("BcsData")))');
    expect(cpp).toContain('Field->GetMetaData(TEXT("BcsUnit"))');
    expect(cpp).toMatch(/#if WITH_EDITOR\nvoid UTerminalValuesContentBase::PostEditChangeProperty/);
  });

  it('liest die Zeilen bei jeder Aktualisierung und zeigt sie nach Typ an', () => {
    const { cpp } = gen();
    expect(cpp).toContain('\tRefreshValues();\n');
    expect(cpp).toContain('Line.Text = (bOn ? ValuesYesText : ValuesNoText).ToString();');
    expect(cpp).toContain('FScriptArrayHelper Entries(ArrayProperty, Value);');
    expect(cpp).toContain('Line.Number = Number * Row.Scale;');
    expect(cpp).toContain('ValueListText->SetText(FText::FromString(Text));');
    expect(cpp).toContain('\tLogValues();\n');
  });

  it('bleibt ASCII und verträgt sich mit Erfassungssystem und Turmsystem im selben Projekt', () => {
    const detection = createClass(catalog, 'detection', 'ShipDetectionComponent');
    const turret = createClass(catalog, 'turret', 'TurretComponent');
    const r = generateProject(catalog, { ...project(content()), classes: [content(), createClass(catalog, 'terminal', 'TerminalWidget'), detection, turret] });
    expect(errors(r)).toEqual([]);
    expect(r.issues).toEqual([]);
    for (const f of r.files) if (/\.(h|cpp)$/.test(f.path)) expect(/[^\x00-\x7F]/.test(f.content), f.path).toBe(false);
    expect(file(r.files, 'Generated/BCS_SharedTypes.h').split('USTRUCT(BlueprintType, meta=(BcsData))').length - 1).toBe(2);
  });
});

describe('Flugzeug: Absturz', () => {
  const gen = (off: string[] = []) => {
    let spec = createClass(catalog, 'aircraft', 'Aircraft');
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { h: file(r.files, 'Generated/AircraftBase.h'), cpp: file(r.files, 'Generated/AircraftBase.cpp'), shared: file(r.files, 'Generated/BCS_SharedTypes.h') };
  };

  it('stürzt ab, sobald die Lebenspunkte bDead melden', () => {
    const { h, cpp } = gen();
    expect(h).toContain('bool bCrashOnDeath = true;');
    expect(h).toContain('FName DeadField = TEXT("bDead");');
    expect(cpp).toMatch(/::WatchHealth\(\)[\s\S]*if \(bJustDied && bCrashOnDeath\)\n\t\{\n\t\tStartCrash\(\);/);
    // Der Name muss zu dem passen, was der Baustein Lebenspunkte veröffentlicht
    const health = generateProject(catalog, project(createClass(catalog, 'health', 'HealthComponent')));
    expect(file(health.files, 'Generated/HealthComponentBase.h')).toMatch(/UPROPERTY\([^\n]*\)\n\tbool bDead = false;/);
  });

  it('schaltet die Flugbahn beim Absturz ab', () => {
    const { cpp } = gen();
    // StepFlight läuft nur, solange IsFlying wahr ist
    expect(cpp).toMatch(/::IsFlying\(\) const\n\{\n[^\n]*EBcsFlightPhase::Crashing && FlightPhase != EBcsFlightPhase::Crashed;/);
    expect(cpp).toMatch(/::StartCrash\(\)[\s\S]*CurrentStage = INDEX_NONE;[\s\S]*SetFlightPhase\(EBcsFlightPhase::Crashing\);/);
  });

  it('gibt Tower und zufällige Flüge nach dem Einschlag frei', () => {
    const tower = generateProject(catalog, project(createTerminalContent(catalog, 'tc_atc', 'TerminalTowerContent')));
    expect(file(tower.files, 'Generated/TerminalTowerContentBase.cpp')).toContain('Flight.Phase == EBcsFlightPhase::Crashed');
    const flights = catalog.features.find((f) => f.id === 'ap_flights')!.slots.definitions!.join('\n');
    expect(flights).toContain('!= EBcsFlightPhase::Crashed');
  });

  it('ist per Konsole testbar und lässt sich abwählen', () => {
    expect(gen().cpp).toContain('TEXT("bcs.Aircraft.Crash")');
    expect(gen(['ac_debug']).cpp).not.toContain('TEXT("bcs.Aircraft.Crash")');
    const without = gen(['ac_crash']);
    expect(without.h + without.cpp).not.toMatch(/bCrashing|StartCrash|ReadDead|FBcsEffect/);
  });
});

describe('Terminal-Inhalt Flugzeugliste', () => {
  const gen = (extra: string[] = []) => {
    let spec = createTerminalContent(catalog, 'tc_aircraft', 'TerminalAircraftContent');
    for (const id of extra) spec = disableFeature(catalog, spec, id).spec;
    const aircraft = createClass(catalog, 'aircraft', 'Aircraft');
    const r = generateProject(catalog, { ...project(spec), classes: [spec, aircraft, createTerminalContent(catalog, 'tc_atc', 'TerminalTowerContent'), createClass(catalog, 'airport', 'AirportComponent')] });
    expect(errors(r)).toEqual([]);
    return {
      spec,
      r,
      h: file(r.files, 'Generated/TerminalAircraftContentBase.h'),
      cpp: file(r.files, 'Generated/TerminalAircraftContentBase.cpp'),
      aircraft: file(r.files, 'Generated/AircraftBase.cpp'),
      shared: file(r.files, 'Generated/BCS_SharedTypes.h'),
    };
  };

  it('ist ein eigener Inhaltstyp, der die anderen ausschließt', () => {
    const { spec, h } = gen();
    expect(Object.keys(spec.features).sort()).toEqual(['tc_aircraft', 'tc_core', 'tc_debug']);
    expect(h).toContain('FText Label = FText::FromString(TEXT("Aircraft"));');
    for (const other of ['tc_map', 'tc_nav', 'tc_status', 'tc_helm', 'tc_camera', 'tc_values', 'tc_queue', 'tc_gauges', 'tc_atc']) {
      expect(enableFeature(catalog, spec, other).blocked, other).toBeTruthy();
      expect(enableFeature(catalog, createTerminalContent(catalog, other, 'Other'), 'tc_aircraft').blocked, other).toBeTruthy();
    }
  });

  it('liest jedes Flugzeug über IBcsAircraft, die Typen des Flugverkehrs gibt es nur einmal', () => {
    const { cpp, aircraft, shared, r } = gen();
    expect(cpp).toContain('for (TActorIterator<AActor> It(World); It; ++It)');
    expect(cpp).toContain('Flight->GetBcsFlightStatus(Status)');
    expect(cpp).toContain('if (bOnlyActive && !Entry.bSelected && !IsActivePhase(Entry.Status.Phase))');
    expect(aircraft).toContain('::GetBcsFlightStatus(FBcsFlightStatus& OutStatus) const');
    expect(aircraft).toContain('\tAssignFlightNumber();\n');
    // Eigene Flugzeuge ohne Statusdaten bauen weiter
    expect(shared).toContain('virtual bool GetBcsFlightStatus(FBcsFlightStatus& OutStatus) const { return false; }');
    expect(shared.split('struct SPACEGAME_API FBcsFlightStatus\n').length - 1).toBe(1);
    for (const f of r.files) if (/\.(h|cpp)$/.test(f.path)) expect(/[^\x00-\x7F]/.test(f.content), f.path).toBe(false);
  });

  it('Flugzeug, Flughafen, Tower, Liste und Effekt-Komponente teilen denselben Stand der Flugverkehr-Typen', () => {
    const codes = ['ac_core', 'ap_core', 'tc_atc', 'tc_aircraft', 'fx_runway'].map((id) => catalog.features.find((f) => f.id === id)!.slots.sharedTypes!.find((t) => t.key === 'BcsAirTraffic')!.code);
    expect(new Set(codes).size).toBe(1);
  });

  it('gibt das gewählte Flugzeug auf dem Kanal Aircraft und nimmt eins von dort', () => {
    const { cpp } = gen();
    expect(cpp).toContain('\tAddAircraftChannels(OutOutputs, OutInputs);\n');
    expect(cpp).toContain('OutOutputs.Add(FName(TEXT("AircraftList")));');
    expect(cpp).toContain('bUsed = ReceiveAircraftExchange(Channel, Actor);');
    // Nur auf Wunsch fürs ganze Terminal: Das kann die Auswahl an Erfassungs- und Turmsystem weitergeben
    expect(gen().h).toContain('bool bSelectOnTerminal = false;');
    expect(cpp).toContain('ApplyAircraftTerminalSelection(Selected);');
    // Dieselbe Liste auf Bildschirmen mit gleichem Tag zieht mit
    expect(cpp).toContain('Other->SelectAircraft(Aircraft);');
  });

  it('ist per Konsole testbar', () => {
    const { cpp } = gen();
    expect(cpp).toContain('TEXT("bcs.TerminalAircraft.Select")');
    expect(cpp).toContain('\tLogAircraftList();\n');
    expect(gen(['tc_debug']).cpp).not.toContain('TEXT("bcs.TerminalAircraft.Select")');
  });
});

describe('Terminal-Inhalt Anzeigen', () => {
  const gen = (extra: string[] = []) => {
    let spec = createTerminalContent(catalog, 'tc_gauges', 'TerminalGaugesContent');
    for (const id of extra) spec = id.startsWith('-') ? disableFeature(catalog, spec, id.slice(1)).spec : enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return {
      spec,
      r,
      h: file(r.files, 'Generated/TerminalGaugesContentBase.h'),
      cpp: file(r.files, 'Generated/TerminalGaugesContentBase.cpp'),
      shared: file(r.files, 'Generated/BCS_SharedTypes.h'),
    };
  };

  it('ist ein eigener Inhaltstyp, der die anderen ausschließt', () => {
    const { spec, h } = gen();
    expect(Object.keys(spec.features).sort()).toEqual(['tc_core', 'tc_debug', 'tc_gauges']);
    expect(h).toContain('FText Label = FText::FromString(TEXT("Gauges"));');
    for (const other of ['tc_map', 'tc_nav', 'tc_status', 'tc_helm', 'tc_camera', 'tc_values', 'tc_queue']) expect(enableFeature(catalog, spec, other).blocked, other).toBeTruthy();
  });

  it('wählt pro Anzeige Wert, Quelle und Typ, Drehung mit Nullwinkel und eigenen Symbolen', () => {
    const { shared, h } = gen();
    for (const t of ['Rotation', 'Bar', 'Text', 'Lamp']) expect(shared).toContain(`\t${t} UMETA(`);
    expect(shared).toContain('struct SPACEGAME_API FBcsGauge\n');
    expect(shared).toContain('meta=(GetOptions="GetValueOptions"))\n\tFName Value;');
    for (const field of ['ZeroAngle', 'DegreesPerUnit', 'MinValue', 'MaxValue', 'Threshold', 'Smoothing', 'Turn', 'AngleOffset']) expect(shared).toMatch(new RegExp(`\\s${field} = `));
    expect(shared).toContain('TArray<FBcsGaugeSymbol> Symbols;');
    expect(shared).toContain('EditCondition="Type == EBcsGaugeType::Rotation", EditConditionHides');
    expect(h).toContain('TArray<FBcsGauge> Gauges;');
    expect(h).toContain('float GetGaugeAngle(int32 Index) const;');
  });

  it('dreht Symbole um Nullwinkel plus ihren Anteil am Wert und bewegt Widgets des Layouts', () => {
    const { cpp } = gen();
    expect(cpp).toContain('State.Angle = static_cast<float>(Gauge.ZeroAngle + Shown * Gauge.DegreesPerUnit);');
    expect(cpp).toContain('Symbol.AngleOffset + Gauge.ZeroAngle + Symbol.Turn * Turned');
    expect(cpp).toContain('Widget->SetRenderTransformAngle(GaugeStates[Index].Angle);');
    expect(cpp).toContain('BarWidget->SetPercent(GaugeStates[Index].Ratio);');
    expect(cpp).toContain('FMath::FindDeltaAngleDegrees(');
    expect(cpp).toContain('\tRefreshGauges();\n');
    expect(cpp).toContain('SmoothGauges(DeltaTime);');
  });

  it('ist per Konsole testbar: Set mit Testwert, Debug-Rahmen, Log', () => {
    const { cpp, h } = gen();
    expect(cpp).toContain('TEXT("bcs.TerminalGauges.Set")');
    expect(cpp).toContain('TEXT("bcs.TerminalGauges.Debug")');
    expect(cpp).toContain('\tLogGauges();\n');
    expect(cpp).toContain('NOT FOUND in any source');
    expect(h).toContain('void LogTerminalGauges() const;');
    expect(cpp).toMatch(/if \(IsDebugOn\(\)\)\n\t\{\n\t\tfor \(int32 Index = 0; Index < Count; \+\+Index\)/);
    const { cpp: noDebug } = gen(['-tc_debug']);
    expect(noDebug).not.toContain('IsDebugOn()');
    expect(noDebug).not.toContain('TEXT("bcs.TerminalGauges.Set")');
  });

  it('bleibt ASCII neben Schiffsbewegung und Werteliste im selben Projekt', () => {
    const gauges = createTerminalContent(catalog, 'tc_gauges', 'TerminalGaugesContent');
    const values = createTerminalContent(catalog, 'tc_values', 'TerminalValuesContent');
    const ship = createClass(catalog, 'ship_movement', 'ShipMovementComponent');
    const r = generateProject(catalog, { ...project(gauges), classes: [gauges, values, createClass(catalog, 'terminal', 'TerminalWidget'), ship] });
    expect(errors(r)).toEqual([]);
    for (const f of r.files) if (/\.(h|cpp)$/.test(f.path)) expect(/[^\x00-\x7F]/.test(f.content), f.path).toBe(false);
    expect(file(r.files, 'Generated/BCS_SharedTypes.h').split('struct SPACEGAME_API FBcsGauge\n').length - 1).toBe(1);
  });
});

describe('Turmsystem (neu, nur ausrichtbare Teile)', () => {
  const build = (ids: string[], name = 'TurretComponent') => {
    let spec = createClass(catalog, 'turret', name);
    for (const id of ids) spec = id.startsWith('-') ? disableFeature(catalog, spec, id.slice(1)).spec : enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return {
      r,
      cpp: file(r.files, `Generated/${name}Base.cpp`),
      h: file(r.files, `Generated/${name}Base.h`),
      shared: file(r.files, 'Generated/BCS_SharedTypes.h'),
    };
  };

  it('bietet pro Socket einen Typ und die passenden Einstellungen an', () => {
    const { shared, h } = build([]);
    for (const t of ['YawAxis', 'PitchAxis', 'Hinge', 'Recoil', 'EffectPoint', 'EjectionPoint', 'SpinAxis', 'ContinuousEffect']) expect(shared).toContain(`\t${t} UMETA(`);
    expect(shared).toContain('meta=(GetOptions="GetSocketOptions")');
    expect(shared).toContain('EditCondition="Type == ETurretSocketType::Recoil", EditConditionHides');
    for (const field of ['RecoilDistance', 'RecoilTime', 'RecoilHoldTime', 'RecoilReturnTime', 'MinAngle', 'MaxAngle', 'Speed', 'Acceleration', 'OpenAngle', 'EffectActorLifeSpan', 'EffectLingerTime', 'Sound']) {
      expect(shared).toMatch(new RegExp(`\\s${field} = `));
    }
    expect(h).toContain('TArray<FTurretSocket> Sockets;');
    expect(h).toContain('void CreateSocketsFromMeshes();');
  });

  it('dreht nur das bewegliche Mesh um einen Pivot am Socket', () => {
    const { cpp } = build([]);
    expect(cpp).toContain('NewObject<USceneComponent>(Owner, PivotName)');
    expect(cpp).toContain('Runtime.Part->AttachToComponent(Pivot, FAttachmentTransformRules::KeepWorldTransform);');
    expect(cpp).toContain('Runtime.Pivot->SetRelativeTransform(Local * Runtime.Rest);');
  });

  it('nimmt nur Ziele aus der Liste des Erfassungssystems an', () => {
    const { cpp } = build([]);
    const setAim = cpp.slice(cpp.indexOf('bool UTurretComponentBase::SetAimTarget'), cpp.indexOf('void UTurretComponentBase::ClearAimTarget'));
    expect(setAim).toContain('if (!IsTargetAllowed(Actor))');
    expect(setAim).toContain('return false;');
    // Ein Ziel, das die Liste verlässt, wird verworfen, auch die Auswahl des Erfassungssystems wird geprüft
    expect(cpp).toContain('if (ExternalAimTarget.IsValid() && !IsTargetAllowed(ExternalAimTarget.Get()))');
    expect(cpp).toContain('if (!bHoldRest && IsTargetAllowed(Selected)');
  });

  it('bevorzugt ein Erfassungssystem unter dem Turm vor dem des Actors', () => {
    const { cpp } = build([]);
    const find = cpp.slice(cpp.indexOf('::FindDetections()\n{'), cpp.indexOf('::ReadAllowedTargets()\n{'));
    // Ein Treffer unter dem Turm verwirft alle anderen und beendet die Suche
    expect(find).toMatch(/Scene->IsAttachedTo\(this\)[^\n]*\n\t\t\{\n\t\t\tFound\.Reset\(\);\n\t\t\tFound\.Add\(Component\);\n\t\t\tbreak;/);
  });

  it('fährt nach ClearAimTarget sofort in die Ruhelage', () => {
    const { cpp } = build([]);
    const clear = cpp.slice(cpp.indexOf('void UTurretComponentBase::ClearAimTarget'), cpp.indexOf('void UTurretComponentBase::UpdateTarget'));
    expect(clear).toContain('bHoldRest = true;');
    expect(clear).toContain('NoTargetTime = ReturnToRestDelay;');
    expect(cpp).toContain('const bool bRest = !Target && NoTargetTime >= ReturnToRestDelay;');
  });

  it('hat einstellbaren Rückstoß, der beim Auslösen am passenden Rohr spielt', () => {
    const { cpp } = build([]);
    expect(cpp).toContain('Runtime.RecoilOffset = Config.RecoilDistance * FMath::InterpEaseOut(0.f, 1.f, T / Out, FMath::Max(Config.RecoilEaseOut, 1.f));');
    expect(cpp).toContain('PlayRecoilFor(Index);');
  });

  it('beachtet Sperrzonen beim Ausrichten und beim Auslösen', () => {
    const { cpp, shared } = build(['tu_zones']);
    expect(shared).toContain('NoAim UMETA(');
    expect(cpp).toContain('ApplyBlockZones();');
    expect(cpp).toContain('return Fail(TEXT("in a block zone"));');
    const without = build(['-tu_zones']);
    expect(without.cpp).not.toContain('ApplyBlockZones');
  });

  it('spawnt Effekte und Sounds an den Sockets', () => {
    const { cpp } = build(['tu_heat']);
    expect(cpp).toContain('BcsEffects::Spawn(GetWorld(), Effect, GetAlignedSocketTransform(Index), GetOwner(), Runtime.SocketMesh, Runtime.SocketName)');
    expect(cpp).toContain('BcsEffects::Spawn(GetWorld(), OverheatedEffect,');
    expect(cpp).toContain('UGameplayStatics::SpawnSoundAttached(Config.Sound, SocketStates[Index].SocketMesh, SocketStates[Index].SocketName);');
  });

  it('spielt jeden Effekt als Blueprint-Actor, ohne Abhängigkeit von Niagara', () => {
    const { r, cpp, h, shared } = build(['tu_heat']);
    expect(shared).toContain('struct SPACEGAME_API FBcsEffect');
    expect(shared).toContain('TSubclassOf<AActor> EffectActor;');
    expect(shared).toContain('#include "Templates/SubclassOf.h"');
    expect(h).toContain('FBcsEffect ProjectileTrailEffect;');
    expect(h).toContain('FBcsEffect OverheatedEffect;');
    for (const f of r.files) expect(f.content, f.path).not.toMatch(/UNiagara|#include "Niagara|HeterogeneousVolume|EffectType/);
    expect(h).toContain('int32 PlaySocketEffect(FName Socket);');
    expect(cpp).toContain('TEXT("bcs.Turret.Effect")');
  });

  it('lässt Effekte nachlaufen, auch wenn der Träger weg ist', () => {
    const { cpp, h, shared } = build([]);
    // Laufzeit hängt am Effekt selbst und an der Welt, nicht am Tick des Trägers
    expect(shared).toContain('Spawned->SetLifeSpan(Effect.EffectActorLifeSpan + FMath::Max(Effect.EffectLingerTime, 0.f));');
    expect(shared).toContain('FTimerDelegate::CreateWeakLambda(Spawned,');
    expect(shared).toContain('Effect->FindFunction(TEXT("OnEffectStop"))');
    const end = cpp.slice(cpp.indexOf('::EndPlay('), cpp.indexOf('Super::EndPlay('));
    expect(end).toContain('if (EndPlayReason == EEndPlayReason::Destroyed)');
    expect(end).toContain('BcsEffects::StopAll(Runtime.Effects, true);');
    expect(cpp).toContain('BcsEffects::Stop(Shot.Trail.Get(), ProjectileTrailEffect.EffectLingerTime);');
    // Aus heißt ohne Tick: dauerhafte Effekte klingen beim Abschalten aus
    const off = cpp.slice(cpp.indexOf('::Deactivate()\n{'), cpp.indexOf('Super::Deactivate();'));
    expect(off).toContain('BcsEffects::StopAll(Runtime.Effects, true);');
    expect(h).toContain('int32 StopEffects();');
    expect(cpp).toContain('TEXT("bcs.Turret.StopEffects")');
  });

  it('nennt Effekte aus älteren Versionen im Log, statt sie still zu verlieren', () => {
    const { cpp, shared } = build([]);
    expect(shared).toMatch(/#if WITH_EDITORONLY_DATA[\s\S]*TObjectPtr<UObject> VolumeMaterial = nullptr;[\s\S]*#endif/);
    expect(cpp).toContain('WarnOldEffects();');
    expect(cpp).toContain('It no longer plays: put it into a Blueprint actor');
  });

  it('löst Einträge auf demselben Socket zusammen aus, abwechselnd pro Socket', () => {
    const { cpp, h } = build([]);
    expect(h).toContain('TArray<TArray<int32>> CollectPoints(ETurretSocketType Type) const;');
    const fire = cpp.slice(cpp.indexOf('bool UTurretComponentBase::Fire()'), cpp.indexOf('void UTurretComponentBase::PlayRecoilFor'));
    expect(fire).toContain('CollectPoints(GetFirePointType())');
    expect(fire).toContain('for (const int32 Entry : Points[Slot])');
    expect(fire).toContain('Slot != ShotCounter % Points.Num()');
    const same = cpp.slice(cpp.indexOf('bool UTurretComponentBase::IsSameSocket'));
    expect(same).toContain('SocketStates[A].SocketName == SocketStates[B].SocketName');
  });

  it('wirft Hülsen auf Wunsch verzögert aus', () => {
    const { cpp, h } = build([]);
    expect(h).toContain('float CasingEjectDelay = 0.f;');
    expect(h).toContain('int32 GetPendingEjectionCount() const;');
    const fire = cpp.slice(cpp.indexOf('bool UTurretComponentBase::Fire()'), cpp.indexOf('void UTurretComponentBase::PlayRecoilFor'));
    expect(fire).toContain('PendingEjectTimes.Add(CasingEjectDelay);');
    expect(fire).toContain('EjectAt(Index);');
    const update = cpp.slice(cpp.indexOf('void UTurretComponentBase::UpdateCasings'));
    expect(update).toContain('EjectAt(Point);');
    // Der Konsolenbefehl wirft sofort aus
    const eject = cpp.slice(cpp.indexOf('int32 UTurretComponentBase::EjectCasing'), cpp.indexOf('int32 UTurretComponentBase::GetCasingCount'));
    expect(eject).not.toContain('PendingEject');
  });

  it('startet Effekte bei jedem Auslösen neu, auch wenn der letzte noch läuft', () => {
    const { cpp, h, shared } = build([]);
    const spawn = cpp.slice(cpp.indexOf('void UTurretComponentBase::SpawnEffectActor'), cpp.indexOf('int32 UTurretComponentBase::PlaySocketEffect'));
    expect(spawn).toContain('BcsEffects::Track(Runtime.Effects, Spawned, Effect);');
    expect(shared).toContain('int32 MaxEffectActors = 0;');
    expect(spawn).toContain('Runtime.Effects.Num() > Config.MaxEffectActors');
    // Zähler und Konsolenbefehl zum Prüfen
    expect(h).toContain('void LogEffects() const;');
    expect(cpp).toContain('TEXT("bcs.Turret.Effects")');
    expect(cpp).toContain('++Runtime.EffectsStarted;');
  });

  it('bietet nur Meshes und Sockets unter dem Turm-Component zur Auswahl an', () => {
    const { cpp } = build([]);
    const collect = cpp.slice(cpp.indexOf('void UTurretComponentBase::CollectMeshes'), cpp.indexOf('TArray<FString> UTurretComponentBase::GetSocketOptions'));
    expect(collect).toContain('GetChildrenComponents(true, Children);');
    expect(collect).not.toContain('TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);');
    // Im Blueprint-Editor: nur Knoten unter dem eigenen Knoten des Construction Scripts
    expect(collect).toContain('Node->ParentComponentOrVariableName');
    expect(collect).toContain('GetChildNodes()');
    expect(collect).toContain('Mesh->IsAttachedTo(this)');
    const find = cpp.slice(cpp.indexOf('UStaticMeshComponent* UTurretComponentBase::FindMeshByName'), cpp.indexOf('bool UTurretComponentBase::IsMeshOutsideTurret'));
    expect(find).toContain('CollectMeshes(Names, Meshes);');
    expect(cpp).toContain('is not attached below the turret component');
  });

  it('ist ohne Auslösen nur ein ausrichtbares Turmsystem', () => {
    const { cpp, h } = build(['-tu_fire']);
    expect(h).not.toContain('bool Fire();');
    expect(h).toContain('bool SetAimTarget(AActor* Actor);');
    expect(cpp).not.toContain('bcs.Turret.Fire');
  });

  it('ist zur Laufzeit per Konsole testbar, außer in Shipping-Builds', () => {
    const { cpp, h } = build(['tu_heat']);
    for (const cmd of ['List', 'Sockets', 'Targets', 'Aim', 'AimClear', 'Rest', 'Hinge', 'Recoil', 'Effect', 'Fire', 'Reload', 'Debug']) expect(cpp).toContain(`TEXT("bcs.Turret.${cmd}")`);
    expect(unguardedConsoleLines(cpp)).toEqual([]);
    expect(h).toContain('void LogTurret() const;');
    // Aim sucht nur in der erlaubten Liste
    expect(cpp).toContain('for (AActor* Actor : Item.GetAllowedTargets())');
  });

  it('kommt ohne Possession aus', () => {
    const { cpp } = build(['tu_heat']);
    expect(cpp).not.toMatch(/GetPlayerController|GetPlayerPawn|GetOwningPlayer|IsLocallyControlled/);
  });
});

describe('Verdeckte Namen (MSVC C4458 ist in Unreal ein Fehler)', () => {
  it('Health mit Zustand: keine lokale Variable heißt wie der Member State', () => {
    let spec = createClass(catalog, 'health', 'ShipHealthComponent');
    for (const id of ['sys_state', 'h_stages', 'h_repair', 'h_armor', 'h_debug']) spec = enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    const cpp = file(r.files, 'Generated/ShipHealthComponentBase.cpp');
    expect(file(r.files, 'Generated/ShipHealthComponentBase.h')).toContain('EShipSystemState State');
    expect(cpp).not.toMatch(/ZoneState&? State\b/);
  });
});

describe('Schiffs-Testprojekt (Schiffsbewegung, Terminal-Platz, Drohne, Spielfigur, Health)', () => {
  const shiptest = JSON.parse(readFileSync(join(__dirname, '..', '..', '..', 'examples', 'shiptest', 'shiptest.bcsproj'), 'utf8')) as Project;
  const r = generateProject(catalog, shiptest);

  it('erzeugt ohne Fehler und Hinweise', async () => {
    expect(r.issues).toEqual([]);
    for (const f of r.files) await expect(f.content).toMatchFileSnapshot(join(SNAPSHOTS, 'example-shiptest', f.path));
  });

  it('lässt die Spielfigur nur mit markierten Meshes, der Landschaft und dem Gelände kollidieren', () => {
    const cpp = file(r.files, 'Generated/CrewCharacterBase.cpp');
    expect(cpp).toContain('CollisionTags.Add(TEXT("CrewCollision"));');
    expect(cpp).toContain('/Script/Landscape.LandscapeProxy');
    // Nur die Kapsel ignoriert etwas, an den Meshes ändert sich nichts
    expect(cpp).toContain('Capsule->IgnoreComponentWhenMoving(');
    expect(cpp).not.toMatch(/Part->SetCollision/);
    // Alles, was von selbst fest ist, trägt denselben Tag
    const world = generateProject(catalog, project(createClass(catalog, 'world', 'WorldSystemActor')));
    expect(file(world.files, 'Generated/WorldSystemActorBase.cpp').match(/ComponentTags\.AddUnique\(TEXT\("CrewCollision"\)\)/g)).toHaveLength(2);
    const plugin = join(__dirname, '..', '..', '..', 'plugin', 'BcsLivingWorld', 'Source', 'BcsLivingWorld', 'Private');
    for (const part of ['BcsQuayGround.cpp', 'LivingSolids.cpp']) expect(readFileSync(join(plugin, part), 'utf8')).toContain('TEXT("CrewCollision")');
  });

  it('hat keine fest eingebauten Tasten in der Spiellogik, nur als Standard der Input-Assets', () => {
    for (const f of r.files.filter((x) => x.path.endsWith('.cpp'))) {
      // Klicks auf Reiter im Terminal sind Bedienung der Oberfläche, keine Spieltaste
      expect(f.content.replace(/GetEffectingButton\(\) == EKeys::LeftMouseButton/g, ''), f.path).not.toMatch(/EKeys::/);
      expect(f.content, f.path).not.toMatch(/IsInputKeyDown|WasInputKeyJustPressed/);
      // Tastennamen stehen nur in MapDefaultKeys
      const outside = f.content.replace(/void \w+::MapDefaultKeys[\s\S]*?\n\}/, '');
      expect(outside, f.path).not.toMatch(/AddDefaultKey\(Context, \*Found/);
    }
  });

  it('legt Input Actions mit Asset-Pfad, Knopf zum Anlegen und Ersatz zur Laufzeit an', () => {
    const h = file(r.files, 'Generated/ShipMovementComponentBase.h');
    const cpp = file(r.files, 'Generated/ShipMovementComponentBase.cpp');
    expect(h).toContain('TSoftObjectPtr<UInputAction> ThrottleAction;');
    expect(h).toContain('TSoftObjectPtr<UInputMappingContext> ShipInputContext;');
    expect(h).toMatch(/UFUNCTION\(CallInEditor, BlueprintCallable, Category="Input"\)\s+void CreateInputAssets\(\);/);
    expect(cpp).toContain('/Game/BaseClassStudio/Input/ShipMovement/IA_ShipMovement_Throttle.IA_ShipMovement_Throttle');
    expect(cpp).toContain('AddDefaultKey(Context, *Found, TEXT("W"), false, false, false);');
    expect(cpp).toContain('AddDefaultKey(Context, *Found, TEXT("S"), true, false, false);');
    expect(cpp).toContain('Input->BindAction(LoadedThrottleAction.Get(), ETriggerEvent::Triggered, this, &ThisClass::OnThrottleInput);');
    expect(cpp).toContain('TEXT("bcs.ShipMovement.CreateInput")');
    expect(cpp).toMatch(/void UShipMovementComponentBase::EndPlay[\s\S]*PopInput\(\);/);
  });

  it('gibt jedem Component einen An/Aus-Schalter mit Konsolenbefehl', () => {
    for (const name of ['ShipMovementComponent', 'TerminalStationComponent', 'DroneCameraComponent', 'ShipHealthComponent']) {
      const h = file(r.files, `Generated/${name}Base.h`);
      const cpp = file(r.files, `Generated/${name}Base.cpp`);
      expect(h, name).toContain('bool bStartEnabled = true;');
      expect(h, name).toContain('void SetComponentEnabled(bool bEnabled);');
      expect(cpp, name).toContain('bAutoActivate = true;');
      expect(cpp, name).toMatch(/TEXT\("bcs\.\w+\.Enable"\)/);
    }
    // Die Spielfigur ist kein Component
    expect(file(r.files, 'Generated/CrewCharacterBase.h')).not.toContain('bStartEnabled');
  });

  it('baut die Spielfigur auf ACharacter auf und bindet Eingaben beim Possessen', () => {
    const h = file(r.files, 'Generated/CrewCharacterBase.h');
    const cpp = file(r.files, 'Generated/CrewCharacterBase.cpp');
    expect(h).toContain('#include "GameFramework/Character.h"');
    expect(h).toContain('class SHIPTEST_API ACrewCharacterBase : public ACharacter');
    expect(cpp).toContain('PrimaryActorTick.TickGroup = TG_PostPhysics;');
    expect(cpp).toMatch(/void ACrewCharacterBase::NotifyControllerChanged\(\)[\s\S]*PushInput\(Player\);/);
    expect(file(r.files, 'CrewCharacter.h')).toContain('UCLASS(Blueprintable)');
  });

  it('schaltet am Platz per Taste auf Mauszeiger um, Klick und Mausrad gehen an den Bildschirm', () => {
    const h = file(r.files, 'Generated/TerminalStationComponentBase.h');
    const cpp = file(r.files, 'Generated/TerminalStationComponentBase.cpp');
    expect(h).toContain('bool SetCursorMode(bool bOn);');
    expect(h).toContain('FKey CursorClickKey = EKeys::LeftMouseButton;');
    // Taste nur als Standard der Input-Assets, eigene Gruppe über dem Platz
    expect(cpp).toContain('/Game/BaseClassStudio/Input/TerminalStation/IA_TerminalStation_CursorMode.IA_TerminalStation_CursorMode');
    expect(cpp).toContain('AddDefaultKey(Context, *Found, TEXT("LeftAlt"), false, false, false);');
    expect(cpp).toContain('SetInputGroupActive(TEXT("Cursor"), bOn);');
    // Eigene Mapping Contexts: ein schon angelegtes IMC des Platzes muss nicht neu angelegt werden
    expect(cpp).toContain('/Game/BaseClassStudio/Input/TerminalStation/IMC_TerminalStation_CursorSwitch.IMC_TerminalStation_CursorSwitch');
    expect(cpp).toContain('CursorInteraction->InteractionSource = EWidgetInteractionSource::Mouse;');
    expect(cpp).toContain('CursorInteraction->PressPointerKey(CursorClickKey);');
    // Umsehen ruht im Zeiger-Modus, Verlassen schaltet ihn ab
    expect(cpp).toContain('if (!StationCamera || bCursorMode || bStationControl)');
    expect(cpp).toMatch(/void UTerminalStationComponentBase::LeaveStation\(\)[\s\S]*?SetCursorMode\(false\);/);
    expect(cpp).toContain('TEXT("bcs.TerminalStation.Cursor")');
  });

  it('verbindet Terminal-Platz und Schiffsbewegung nur über Schnittstellen', () => {
    const station = file(r.files, 'Generated/TerminalStationComponentBase.h');
    const ship = file(r.files, 'Generated/ShipMovementComponentBase.h');
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    expect(station).toContain('public USceneComponent, public IBcsInteractable');
    expect(ship).toContain('public UActorComponent, public IBcsShipControl, public IBcsControllable');
    expect(shared.match(/class SHIPTEST_API IBcsControllable/g)).toHaveLength(1);
    expect(station).not.toMatch(/#include "ShipMovement|UShipMovementComponent/);
  });
});

describe('Input Actions im Katalog', () => {
  it('meldet eine Eingabe ohne bekannte Gruppe', () => {
    const f = { ...catalog.featureById.get('sm_input')!, id: 'x_input', eingabeGruppen: [], benoetigt: [] };
    const issues = checkCatalog(buildCatalog(catalog.presets, [...catalog.features, f]));
    expect(issues.some((i) => i.featureId === 'x_input' && /Gruppe Ship/.test(i.message))).toBe(true);
  });

  it('meldet doppelte Input Actions in einer Klasse', () => {
    const twin = { ...catalog.featureById.get('fp_interact')!, id: 'fp_twin', eingabeGruppen: [] };
    const cat = buildCatalog(catalog.presets.map((p) => (p.id === 'crew_character' ? { ...p, funktionen: [...p.funktionen, 'fp_twin'] } : p)), [...catalog.features, twin]);
    let spec = createClass(cat, 'crew_character', 'TwinCharacter');
    spec = enableFeature(cat, spec, 'fp_twin').spec;
    const r = generateProject(cat, project(spec));
    expect(r.issues.some((i) => i.code === 'input' && /Interact/.test(i.message))).toBe(true);
  });
});

describe('Hülsen am Auswurf (tu_fire)', () => {
  it('wirft pro Socket ein Static Mesh aus, erst ohne Kollision, mit Obergrenze und Konsolenbefehl', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'turret', 'TurretComponent')));
    expect(errors(r)).toEqual([]);
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    const h = file(r.files, 'Generated/TurretComponentBase.h');
    const cpp = file(r.files, 'Generated/TurretComponentBase.cpp');
    expect(shared).toContain('TObjectPtr<UStaticMesh> CasingMesh = nullptr;');
    expect(h).toContain('float CasingCollisionDelay = 0.15f;');
    expect(h).toContain('int32 MaxCasings = 40;');
    expect(cpp).toContain('Body->SetCollisionResponseToAllChannels(ECR_Ignore);');
    expect(cpp).toContain('Body->SetCollisionResponseToChannels(PendingCasingResponses[Index]);');
    expect(cpp).toContain('UpdateCasings(DeltaTime);');
    expect(cpp).toContain('TEXT("bcs.Turret.Eject")');
  });

  it('ohne Auslösen gibt es kein Hülsen-Feld am Socket', () => {
    const spec = disableFeature(catalog, createClass(catalog, 'turret', 'TurretComponent'), 'tu_fire').spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    expect(file(r.files, 'Generated/BCS_SharedTypes.h')).not.toContain('CasingMesh');
  });
});

describe('Scharnier öffnet beim Auslösen (tu_fire)', () => {
  it('öffnet nach Verzögerung, hält offen und schließt in einstellbarer Zeit', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'turret', 'TurretComponent')));
    expect(errors(r)).toEqual([]);
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    const cpp = file(r.files, 'Generated/TurretComponentBase.cpp');
    for (const f of ['bool bOpenOnFire = false;', 'float FireOpenDelay = 0.f;', 'float FireOpenTime = 0.1f;', 'float FireHoldTime = 0.3f;', 'float FireCloseTime = 0.3f;']) expect(shared).toContain(f);
    expect(cpp).toContain('PlayFireHinges(NAME_None);\n\t++ShotCounter;');
    expect(cpp).toContain('UpdateFireHinges(DeltaTime);');
    expect(cpp).toContain('HingeSpeed = Span / Config.FireOpenTime;');
    expect(cpp).toContain('if (!(bReloading && Config.bOpenWhileReloading))');
    expect(cpp).toContain('TEXT("bcs.Turret.HingeFire")');
  });

  it('ohne Auslösen gibt es die Felder nicht', () => {
    const spec = disableFeature(catalog, createClass(catalog, 'turret', 'TurretComponent'), 'tu_fire').spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    expect(file(r.files, 'Generated/BCS_SharedTypes.h')).not.toContain('bOpenOnFire');
    expect(file(r.files, 'Generated/TurretComponentBase.cpp')).not.toContain('Span / Config.FireOpenTime');
  });
});

describe('Weiche Bewegungen und zurückfallende Effekte (tu_core)', () => {
  const gen = () => {
    const r = generateProject(catalog, project(createClass(catalog, 'turret', 'TurretComponent')));
    expect(errors(r)).toEqual([]);
    return { shared: file(r.files, 'Generated/BCS_SharedTypes.h'), cpp: file(r.files, 'Generated/TurretComponentBase.cpp') };
  };

  it('glättet Scharnier und Rückstoß einstellbar', () => {
    const { shared, cpp } = gen();
    for (const f of ['float HingeEase = 2.f;', 'float RecoilEaseOut = 2.f;', 'float RecoilReturnEase = 2.f;']) expect(shared).toContain(f);
    expect(cpp).toContain('FMath::InterpEaseInOut(Runtime.HingeFrom, Runtime.HingeGoal, Runtime.HingeElapsed / Runtime.HingeDuration, FMath::Max(Config.HingeEase, 1.f))');
    expect(cpp).toContain('FMath::InterpEaseInOut(0.f, 1.f, Alpha, FMath::Max(Config.RecoilReturnEase, 1.f))');
  });

  it('lässt Effekte eine Weile am Socket und dann mit abnehmendem Tempo zurückfallen', () => {
    const { shared, cpp } = gen();
    for (const f of ['bool bEffectFallsBack = false;', 'float EffectHoldTime = 0.1f;', 'float EffectInheritSpeed = 1.f;', 'float EffectSpeedLoss = 3.f;', 'struct FTurretTrailingEffect']) expect(shared).toContain(f);
    expect(cpp).toContain('AddTrailingEffect(Index, Spawned->GetRootComponent());');
    expect(cpp).toContain('Effect->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);');
    expect(cpp).toContain('Entry.Velocity = Entry.Velocity * FMath::Exp(-Entry.SpeedLoss * MoveTime);');
    expect(cpp).toContain('UpdateTrailingEffects(DeltaTime);');
  });

  it('hält sie am Schiff selbst und bewegt sie danach mit der Zeit des Schiffs, damit sie nicht zittern', () => {
    const { cpp } = gen();
    const update = cpp.slice(cpp.indexOf('::UpdateTrailingEffects(float'), cpp.indexOf('::GetActorMoveTime(float'));
    expect(cpp).toContain('Effect->AttachToComponent(Owner->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);');
    expect(update.indexOf('Effect->DetachFromComponent(')).toBeLessThan(update.indexOf('Entry.bReleased = true;'));
    expect(update).toContain('Effect->GetComponentLocation() + Entry.Velocity * MoveTime');
    expect(update).not.toContain('Velocity * DeltaTime');
  });

  it('löst zurückfallende Effekte sofort vom Turm, damit sie nicht mit Gier und Nick drehen', () => {
    const { cpp } = gen();
    expect(cpp).toContain('Effect.bAttachEffectActor = Config.bAttachEffectActor && !Config.bEffectFallsBack;');
    const add = cpp.slice(cpp.indexOf('void UTurretComponentBase::AddTrailingEffect'), cpp.indexOf('void UTurretComponentBase::RemoveTrailingEffect'));
    expect(add).toContain('Effect->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);');
    expect(add).toContain('Entry.Velocity = Owner ? Owner->GetVelocity() : FVector::ZeroVector;');
    expect(cpp).toContain('int32 UTurretComponentBase::SetEffectFallsBack(FName Socket, bool bFallsBack)');
    expect(cpp).toContain('TEXT("bcs.Turret.FallBack")');
  });
});

describe('Drehender Lauf und Dauereffekt (tu_core, tu_fire)', () => {
  const gen = (change = (s: ReturnType<typeof createClass>) => s) => {
    const r = generateProject(catalog, project(change(createClass(catalog, 'turret', 'TurretComponent'))));
    expect(errors(r)).toEqual([]);
    return { shared: file(r.files, 'Generated/BCS_SharedTypes.h'), cpp: file(r.files, 'Generated/TurretComponentBase.cpp') };
  };
  const body = (cpp: string, name: string) => {
    const start = cpp.indexOf(`UTurretComponentBase::${name}(`);
    expect(start).toBeGreaterThan(-1);
    return cpp.slice(start, cpp.indexOf('\n}\n', start));
  };

  it('dreht den Lauf bei jedem Auslösen, mit Achse, Tempo und Beschleunigung pro Socket', () => {
    const { shared, cpp } = gen();
    for (const f of ['float SpinSpeed = 1800.f;', 'float SpinAcceleration = 3600.f;', 'float SpinDeceleration = 900.f;', 'float SpinHoldTime = 1.f;']) expect(shared).toContain(f);
    expect(body(cpp, 'Fire')).toContain('SpinBarrels(NAME_None);');
    expect(body(cpp, 'ResolveSocketAxes')).toContain('Runtime.AxisVector = ResolveAxis(Config.Axis, Forward);');
    expect(body(cpp, 'ResolveSocketAxes')).toContain('Runtime.Sign = 1.f;');
    expect(body(cpp, 'ResolveSockets')).toContain('FindSharedPivot(Index)');
    expect(cpp).toContain('TEXT("bcs.Turret.Spin")');
  });

  it('hält einen Effekt über viele Auslösungen und setzt nur seine Laufzeit zurück', () => {
    const { shared, cpp } = gen();
    expect(shared).toContain('\tContinuousEffect UMETA(');
    const play = body(cpp, 'SpawnSocketEffect');
    expect(play.indexOf('ExtendContinuousEffect(Index);')).toBeLessThan(play.indexOf('SpawnEffectActor(Index);'));
    expect(body(cpp, 'ExtendContinuousEffect')).toContain('BcsEffects::Stop(Effect, LingerTime);');
    expect(body(cpp, 'SpawnEffectActor')).toContain('Endless.EffectActorLifeSpan = 0.f;');
    expect(body(cpp, 'StopEffects')).toContain('ClearTimer(Runtime.ContinuousTimer);');
    expect(body(cpp, 'Fire')).toContain('PlayContinuousEffects(INDEX_NONE);');
  });

  it('bleibt ohne Auslösen per Konsole und Blueprint nutzbar', () => {
    const { cpp } = gen((s) => disableFeature(catalog, s, 'tu_fire').spec);
    expect(cpp).toContain('int32 UTurretComponentBase::SpinBarrels(');
    expect(cpp).not.toContain('PlayContinuousEffects');
  });
});

describe('Nickachse zielt unabhängig von der Gierachse (tu_core)', () => {
  it('rechnet die Höhe über der Turmebene, nicht nur in der Nickebene', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'turret', 'TurretComponent')));
    expect(errors(r)).toEqual([]);
    const cpp = file(r.files, 'Generated/TurretComponentBase.cpp');
    expect(cpp).toContain('if (Sockets[Index].Type == ETurretSocketType::PitchAxis)');
    expect(cpp).toContain('const double Horizontal = FMath::Sqrt(Along * Along + Across * Across);');
    expect(cpp).toContain('return static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Height, Horizontal))) * Runtime.Sign;');
  });
});

describe('Maximale Reichweite (tu_range)', () => {
  const build = (ids: string[]) => {
    let spec = createClass(catalog, 'turret', 'TurretComponent');
    for (const id of ids) spec = id.startsWith('-') ? disableFeature(catalog, spec, id.slice(1)).spec : enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return {
      cpp: file(r.files, 'Generated/TurretComponentBase.cpp'),
      h: file(r.files, 'Generated/TurretComponentBase.h'),
      shared: file(r.files, 'Generated/BCS_SharedTypes.h'),
    };
  };

  it('ist im Turmsystem standardmäßig an, mit Reichweite, Nickachse im Bogen und Ignorieren', () => {
    const { h, shared } = build([]);
    expect(h).toContain('float MaxRange = 10000.f;');
    expect(h).toContain('ETurretRangeElevation RangeElevation = ETurretRangeElevation::Ballistic;');
    expect(h).toContain('ETurretOutOfRange OutOfRangeMode = ETurretOutOfRange::Ignore;');
    expect(h).toContain('Category="Turret|Range"');
    expect(shared).toContain('enum class ETurretRangeElevation : uint8');
  });

  it('lässt Ziele außer Reichweite weg und hebt die Nickachse für den Bogen an', () => {
    const { cpp } = build([]);
    expect(cpp).toContain('if (!bHoldRest && IsTargetAllowed(Selected) && AcceptsRange(Selected))');
    expect(cpp).toContain('Wanted += GetElevationLift(Target->GetActorLocation());');
    expect(cpp).toContain('const double Root = Range * Range - Horizontal * Horizontal - 2.0 * Height * Range;');
    expect(cpp).toContain('return Fail(TEXT("out of range"));');
  });

  it('ist per Konsole und im Viewport testbar', () => {
    const { cpp, h } = build([]);
    expect(cpp).toContain('TEXT("bcs.Turret.Range")');
    expect(cpp).toContain('DrawDebugCircle(World, Center, GetReach(), 96');
    expect(h).toContain('void LogRange() const;');
  });

  it('fehlt ohne den Baustein ganz', () => {
    const { cpp, h } = build(['-tu_range']);
    expect(h).not.toContain('MaxRange');
    expect(cpp).not.toContain('AcceptsRange');
    expect(cpp).not.toContain('GetElevationLift');
  });
});

describe('Effekte an den Lebenspunkten (h_stages, h_death)', () => {
  it('startet Effekt-Actors pro Stufe, Zerstörung und Ausfall und lässt sie nachlaufen', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'health', 'HealthComponent')));
    expect(errors(r)).toEqual([]);
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    const h = file(r.files, 'Generated/HealthComponentBase.h');
    const cpp = file(r.files, 'Generated/HealthComponentBase.cpp');
    // UHT liest von oben nach unten: der Effekt steht vor den Structs, die ihn enthalten
    expect(shared.indexOf('FBcsEffect\n{')).toBeLessThan(shared.indexOf('TArray<FBcsEffect> Effects;'));
    expect(shared).toContain('TArray<FBcsEffect> EffectsOnDestroyed;');
    expect(shared).toContain('TArray<FName> ActivateComponents;');
    expect(h).toContain('TArray<FBcsEffect> EffectsOnDeath;');
    expect(cpp).toContain('StopEffectsOf(Index, StageIndex);');
    expect(cpp).toContain('BcsEffects::StopAll(RunningEffects, true);');
    for (const c of ['bcs.Health.Effects', 'bcs.Health.StopEffects']) expect(cpp).toContain(`TEXT("${c}")`);
  });
});

describe('Schaden bei Berührung (contact_damage)', () => {
  const build = (preset: string, name: string, off: string[] = [], on: string[] = []) => {
    let spec = createClass(catalog, preset, name);
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    for (const id of on) spec = enableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { cpp: file(r.files, `Generated/${name}Base.cpp`), h: file(r.files, `Generated/${name}Base.h`), shared: file(r.files, 'Generated/BCS_SharedTypes.h') };
  };

  it('hat getrennten Basisschaden und Tags für Spieler und Gegner', () => {
    const { h, cpp } = build('contact_damage', 'ContactDamageComponent');
    expect(h).toContain('float BaseHealthDamage = 50.f;');
    expect(h).toContain('float BaseArmorDamage = 50.f;');
    expect(cpp).toContain('TargetTags.Add(TEXT("Ship"));');
    expect(cpp).toContain('TargetTags.Add(TEXT("Enemy"));');
    for (const c of ['List', 'Hit', 'Damage', 'Debug']) expect(cpp).toContain(`TEXT("bcs.ContactDamage.${c}")`);
  });

  it('erkennt Berührungen nur und schiebt niemanden, Traces treffen weiter', () => {
    const { h, cpp } = build('contact_damage', 'ContactDamageComponent');
    expect(h).toContain('bool bDetectOnly = true;');
    // Durchlässig vor der ersten Berührung, und nochmal für Kollision, die andere Komponenten in BeginPlay erzeugen
    expect(cpp.match(/\tMakePassable\(\);\n\t+FindParts\(\);/g)).toHaveLength(2);
    // Auch auf Clients: jede Maschine rechnet ihre Physik selbst
    const check = cpp.slice(cpp.indexOf('::CheckTouches()'));
    expect(check.indexOf('MakePassable();')).toBeLessThan(check.indexOf('HasAuthority()'));
    expect(cpp).toContain('UEngineTypes::ConvertToObjectType(Channel) != ObjectTypeQuery_MAX');
    expect(cpp).toContain('Responses.SetResponse(Channel, ECR_Overlap);');
  });

  it('verschont das Schiff, von dem der Actor startet', () => {
    const { h, cpp } = build('contact_damage', 'ContactDamageComponent');
    expect(h).toContain('bool bIgnoreLauncher = true;');
    expect(h).toContain('void IgnoreActor(AActor* Target, bool bIgnore = true);');
    // Vor dem ersten Hören auf Berührungen
    const begin = cpp.slice(cpp.indexOf('::BeginPlay()'), cpp.indexOf('::FindParts()'));
    expect(begin.indexOf('FindLaunchers();')).toBeGreaterThan(0);
    expect(begin.indexOf('FindLaunchers();')).toBeLessThan(begin.indexOf('FindParts();'));
    expect(cpp).toContain('if (bIgnoreLauncher && Launchers.ContainsByPredicate(');
  });

  it('nennt nur das getroffene Teil, die Zone bestimmen die Lebenspunkte', () => {
    const contact = build('contact_damage', 'ContactDamageComponent');
    const health = build('health', 'HealthComponent');
    expect(contact.cpp).toContain('Receiver->ReceiveBcsContactDamage(TouchedComponent, Place, BaseHealthDamage, BaseArmorDamage)');
    expect(health.h).toContain('public IBcsContactDamageReceiver');
    expect(health.cpp).toContain('FBcsContactResult UHealthComponentBase::ReceiveBcsContactDamage(');
    const type = (text: string) => text.slice(text.indexOf('struct FBcsContactResult'), text.indexOf('float ArmorDamage) = 0;'));
    expect(type(contact.shared)).toBe(type(health.shared));
  });

  it('geht an Lebenspunkten ohne Panzerung und ohne Unreal-Schaden, mit Replikation nur auf dem Server', () => {
    const plain = build('health', 'HealthComponent', ['h_armor', 'h_ue_damage']).cpp;
    expect(plain).not.toContain('ArmorAbsorption');
    expect(plain).not.toContain('FallbackZone');
    const replicated = build('health', 'HealthComponent', [], ['rep']).cpp;
    expect(replicated).toMatch(/CanDamageZone\(int32 Index\) const\n\{\n\tif \(!GetOwner\(\)->HasAuthority\(\)\)/);
  });
});

describe('Projektil und Trefferchance (tu_shot)', () => {
  it('lässt pro Schuss ein Mesh zum Kontakt fliegen, Treffer nur per Wahrscheinlichkeit', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'turret', 'TurretComponent')));
    expect(errors(r)).toEqual([]);
    const shared = file(r.files, 'Generated/BCS_SharedTypes.h');
    const h = file(r.files, 'Generated/TurretComponentBase.h');
    const cpp = file(r.files, 'Generated/TurretComponentBase.cpp');
    for (const f of ['TObjectPtr<UStaticMesh> ProjectileMesh = nullptr;', 'float HitChanceStationary = 0.9f;', 'float HitChanceMoving = 0.6f;', 'float SpeedFalloff = 1.f;', 'float HitChanceGainPerShot = 0.1f;', 'FTurretImpactEffect HitEffect;', 'FTurretImpactEffect MissEffect;', 'FBcsShotReportEvent OnShotReport;']) expect(h).toContain(f);
    expect(shared).toContain('struct SPACEGAME_API FTurretImpactEffect');
    expect(shared).toContain('DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBcsShotReportEvent, const FBcsShotReport&, Report);');
    // Exponentieller Abfall mit dem Tempo, Verbesserung pro Schuss auf denselben Kontakt
    expect(cpp).toContain('Base = HitChanceMoving * FMath::Exp(-SpeedFalloff * Over);');
    expect(cpp).toContain('FMath::Pow(1.f - FMath::Clamp(HitChanceGainPerShot, 0.f, 1.f)');
    expect(cpp).toContain('Shot.bHit = FMath::FRand() < Shot.HitChance;');
    expect(cpp).toContain('ShotsAtContact = 0;');
    // Keine Flugbahn: nur Interpolation zum mitfahrenden Zielpunkt
    expect(cpp).toContain('Shot.Location = FMath::Lerp(Shot.Start, Shot.Aim, Alpha);');
    expect(cpp).toContain('LaunchShot(Sockets[Index].Socket, Point);');
    expect(cpp).toContain('CountShotAtContact();');
    expect(cpp).toContain('OnShotReport.Broadcast(Report);');
    for (const c of ['bcs.Turret.Shots', 'bcs.Turret.Chance', 'bcs.Turret.Impact']) expect(cpp).toContain(`TEXT("${c}")`);
  });

  it('zeigt Mesh und Effekt auf Wunsch nur bei jedem n-ten Schuss, der Effekt braucht kein Mesh', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'turret', 'TurretComponent')));
    const h = file(r.files, 'Generated/TurretComponentBase.h');
    const cpp = file(r.files, 'Generated/TurretComponentBase.cpp');
    for (const f of ['int32 ProjectileMeshEvery = 1;', 'int32 ProjectileTrailEvery = 1;']) expect(h).toContain(f);
    const start = cpp.indexOf('void UTurretComponentBase::LaunchShot(');
    const launch = cpp.slice(start, cpp.indexOf('\n}\n', start));
    expect(launch).toContain('ShotsPerPoint.FindOrAdd(EffectPoint)++');
    // Der Effekt steht außerhalb des Mesh-Blocks, der Schuss selbst zählt immer
    expect(launch).toContain('\n\tif (PointShot % FMath::Max(ProjectileTrailEvery, 1) == 0)');
    expect(launch).toContain('\n\tShots.Add(Shot);');
    expect(cpp).toContain('TEXT("bcs.Turret.ShotEvery")');
  });

  it('ist abwählbar, dann fliegt nichts', () => {
    const spec = disableFeature(catalog, createClass(catalog, 'turret', 'TurretComponent'), 'tu_shot').spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    expect(file(r.files, 'Generated/TurretComponentBase.cpp')).not.toContain('LaunchShot');
    expect(file(r.files, 'Generated/BCS_SharedTypes.h')).not.toContain('FBcsShotReport');
  });

  it('meldet Treffer und Fehlschuss an das Terminal, das sich per Name anhängt', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'terminal', 'TerminalWidget')));
    expect(errors(r)).toEqual([]);
    const h = file(r.files, 'Generated/TerminalWidgetBase.h');
    const cpp = file(r.files, 'Generated/TerminalWidgetBase.cpp');
    expect(h).toContain('FName ShotReportEvent = TEXT("OnShotReport");');
    expect(h).toContain('void OnTurretShotReported(const FBcsShotReport& Report);');
    expect(cpp).toContain('FindFProperty<FMulticastDelegateProperty>(Turret->GetClass(), ShotReportEvent)');
    expect(cpp).toContain('Event->SignatureFunction->IsSignatureCompatibleWith(Handler)');
    expect(cpp).toContain('TEXT("bcs.Terminal.Shots")');
  });
});

describe('Turmsystem für die Gegner-KI (bUsedByAI)', () => {
  const build = (preset: string, name: string, off: string[] = []) => {
    let spec = createClass(catalog, preset, name);
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { cpp: file(r.files, `Generated/${name}Base.cpp`), h: file(r.files, `Generated/${name}Base.h`) };
  };

  it('ist ein Häkchen, das ohne die KI nichts ändert', () => {
    const { h, cpp } = build('turret', 'TurretComponent');
    expect(h).toContain('bool bUsedByAI = false;');
    expect(h).toContain('return bUsedByAI && MaxRange > 0.f ? FMath::Max(MaxRange, AIMinRange) : MaxRange;');
    expect(cpp).toContain('return HitDamage <= 0.f && !ProjectileClass && (bUsedByAI || IsContactOfAI(Contact)) ? AIHitDamage : HitDamage;');
    expect(cpp).toContain('if ((bAutoFire || bUsedByAI) && CurrentTarget.IsValid() && CanFire())');
    expect(cpp).toContain('TEXT("bcs.Turret.AI")');
  });

  it('liest genau die Werte, die die Schiffs-KI ausgibt, und umgekehrt', () => {
    const turret = build('turret', 'TurretComponent');
    const ai = build('ship_ai', 'ShipAIComponent');
    const fields = [...turret.h.matchAll(/FName AI\w+Field = TEXT\("(\w+)"\)/g)].map((m) => m[1]);
    expect(fields).toEqual(['TargetActor', 'bTargetInSight']);
    for (const field of fields) expect(ai.cpp).toContain(`Data.${field} = `);
    expect(ai.cpp).toContain('BcsTerminal::ReadNumber(Source, TEXT("bUsedByAI"), Used)');
    expect(turret.cpp).toContain('Data.MaxRange = GetReach();');
  });

  it('steht still und löst nicht mehr aus, sobald das Schiff zerstört ist', () => {
    const { h, cpp } = build('turret', 'TurretComponent');
    const body = (name: string) => cpp.split(`::${name}(`)[1]?.split('\n}\n')[0] ?? '';
    // Nur Türme der KI, das eigene Schiff behält seine
    expect(h).toContain('bool IsShipDestroyed() const { return bUsedByAI && bShipDestroyed; }');
    expect(body('CheckFire')).toMatch(/if \(IsShipDestroyed\(\)\)\s*\{\s*return Fail\(TEXT\("ship destroyed"\)\);/);
    expect(body('UpdateTarget')).toMatch(/if \(IsShipDestroyed\(\)\)\s*\{[^}]*NewTarget = nullptr;\s*\}\s*CurrentTarget = NewTarget;/);
    // Eine Reparatur schaltet ihn wieder ein: jede Abfrage fängt neu an
    expect(body('UpdateShipDestroyed')).toContain('bShipDestroyed = false;');
    // Der Name kommt aus den Lebenspunkten
    const field = h.match(/FName DeadField = TEXT\("(\w+)"\)/)?.[1];
    expect(build('health', 'HealthComponent').cpp).toContain(`Data.${field} = `);
  });

  it('hat kein Ziel, solange die Schiffs-KI aus ist, ein Spieler steuert oder das Schiff zerstört ist', () => {
    const ai = build('ship_ai', 'ShipAIComponent').cpp;
    expect(ai).toMatch(/if \(!IsBcsEnabled\(\) \|\| bPlayer \|\| bShipDead\)\s*\{(?:(?!return;)[\s\S])*?\n\t\tLoseTarget\(\);/);
    // Abgeschaltet gibt die KI keine neuen Werte mehr aus, darum fragt der Turm selbst nach
    const read = build('turret', 'TurretComponent').cpp.split('::ReadAITarget()')[1]?.split('\n}\n')[0] ?? '';
    expect(read).toMatch(/!AISystem->IsActive\(\)\)\s*\{[^}]*return nullptr;/);
  });

  it('geht auch ohne Reichweite und Projektil', () => {
    const { h, cpp } = build('turret', 'TurretComponent', ['tu_range', 'tu_shot']);
    expect(h).toContain('bool bUsedByAI = false;');
    expect(h).not.toContain('AIMinRange');
    expect(cpp).not.toContain('AIHitDamage');
  });

  it('eigene Treffer kosten einen Gegner immer Lebenspunkte, wenn sie der KI gehören', () => {
    const health = build('health', 'HealthComponent');
    const turret = build('turret', 'TurretComponent');
    expect(health.h).toContain('bool bBelongsToAI = false;');
    // Eigener Name: an bUsedByAI erkennt die Schiffs-KI ihre Türme
    expect(health.h).not.toContain('bUsedByAI');
    expect(health.cpp).toContain('TEXT("bcs.Health.AI")');
    expect(turret.cpp).toContain('FindDetectionField(Component, TEXT("bBelongsToAI"), Value)');
    expect(turret.cpp).toContain('const float Damage = GetHitDamageAt(Contact);');
  });

  it('Treffer ohne eigene Zone zählen für die nächste', () => {
    const { h, cpp } = build('health', 'HealthComponent');
    expect(h).toContain('bool bClosestZone = true;');
    expect(cpp).toContain('Index = FallbackZone.IsNone() && bClosestZone ? FindClosestZone(Place) : FindZone(FallbackZone);');
  });
});

describe('Zufällige Flüge von Nebenbasen (ap_flights)', () => {
  it('starten nur an Nebenbasen, nur mit dem Schiff in Reichweite, und sind per Konsole testbar', () => {
    const r = generateProject(catalog, project(createClass(catalog, 'airport', 'AirportComponent')));
    expect(errors(r)).toEqual([]);
    const cpp = file(r.files, 'Generated/AirportComponentBase.cpp');
    expect(cpp).toContain('bRandomFlights && !bMainBase && FlightClass && IsBcsEnabled()');
    expect(cpp).toContain('if (Distance < FlightShipDistanceMin)');
    expect(cpp).toContain('if (Distance > FlightShipDistanceMax)');
    // Gemessen ab der Bahn, der erste Flug kommt bald, und eine Runde außerhalb setzt die Pause nicht zurück
    expect(cpp).toContain('return Runways[0].Location;');
    expect(cpp).toContain('NextFlightTime = Now + FirstFlightDelay;');
    expect(cpp).not.toContain('NextFlightTime = -1.0;');
    expect(cpp).toContain('!AirportInterface->IsMainBaseAirport()');
    expect(cpp).toContain('TEXT("bcs.Airport.Flights")');
    expect(cpp).toContain('TEXT("bcs.Airport.Fly")');
  });
});

describe('Auslöser bei Landung (ap_landing)', () => {
  const build = (preset: string, name: string, off: string[] = []) => {
    let spec = createClass(catalog, preset, name);
    for (const id of off) spec = disableFeature(catalog, spec, id).spec;
    const r = generateProject(catalog, project(spec));
    expect(errors(r)).toEqual([]);
    return { cpp: file(r.files, `Generated/${name}Base.cpp`), h: file(r.files, `Generated/${name}Base.h`), shared: file(r.files, 'Generated/BCS_SharedTypes.h') };
  };

  it('das Flugzeug meldet die Landung über die Schnittstelle, der Flughafen nimmt sie an', () => {
    const aircraft = build('aircraft', 'AircraftActor');
    const airport = build('airport', 'AirportComponent');
    expect(aircraft.shared).toContain('virtual void NotifyBcsLanding(AActor* Aircraft, const FBcsRunway& Runway) {}');
    expect(aircraft.cpp).toContain('AirportInterface->NotifyBcsLanding(this, Runway);');
    expect(airport.h).toContain('virtual void NotifyBcsLanding(AActor* Aircraft, const FBcsRunway& Runway) override;');
    expect(airport.cpp).toContain('Own.IsSameRunway(Runway)');
  });

  it('gilt für Haupt- und Nebenbasis und ist per Konsole testbar', () => {
    const { h, cpp } = build('airport', 'AirportComponent');
    expect(h).toContain('TArray<FAirportLandingAction> LandingActions;');
    expect(h).toContain('FOnAirportAircraftLanded OnAircraftLanded;');
    const landing = cpp.slice(cpp.indexOf('::NotifyBcsLanding('), cpp.indexOf('::SplitLandingFunction('));
    expect(landing).not.toContain('bMainBase');
    expect(cpp).toContain('TEXT("bcs.Airport.Landings")');
    expect(cpp).toContain('TEXT("bcs.Airport.Land")');
  });

  it('geht auch ohne die zufälligen Flüge', () => {
    const { cpp } = build('airport', 'AirportComponent', ['ap_flights']);
    expect(cpp).toContain('::TriggerLanding(');
    expect(cpp).not.toContain('GetFlightShip');
  });
});
