import { describe, expect, it } from 'vitest';
import { catalog, project } from './helpers.js';
import { createClass, enableFeature } from '../src/rules.js';
import { generateProject } from '../src/generator.js';
import { classNames } from '../src/names.js';
import { createTerminalContent, terminalContentType } from '../src/terminal.js';
import type { ClassSpec } from '../src/types.js';

function generate(spec: ClassSpec) {
  const result = generateProject(catalog, project(spec));
  expect(result.issues.filter((i) => i.severity === 'error')).toEqual([]);
  const { baseFile } = classNames(spec.name, spec.baseType);
  const read = (path: string) => result.files.find((f) => f.path === path)!.content;
  return { h: read(`Generated/${baseFile}.h`), cpp: read(`Generated/${baseFile}.cpp`), shared: read('Generated/BCS_SharedTypes.h') };
}

function withFeature(preset: string, name: string, feature: string): ClassSpec {
  const result = enableFeature(catalog, createClass(catalog, preset, name), feature);
  expect(result.blocked).toBeUndefined();
  return result.spec;
}

/** Rumpf einer Funktion aus der erzeugten .cpp. */
const body = (cpp: string, name: string) => {
  const start = cpp.indexOf(`::${name}(`);
  expect(start, name).toBeGreaterThan(-1);
  return cpp.slice(start, cpp.indexOf('\n}\n', start));
};

describe('Zoomstärken der Kamera (cam)', () => {
  const { h, cpp, shared } = generate(createClass(catalog, 'camera', 'SpotCameraComponent'));

  it('hat einstellbare Stufen, stufenlos und eine Dauer', () => {
    expect(h).toContain('TArray<float> CameraZoomLevels = { 1.f, 2.f, 4.f, 8.f };');
    expect(h).toContain('bool bCameraZoomStepless = false;');
    expect(h).toContain('float CameraZoomTime = 0.2f;');
  });

  it('nimmt mit dem gezoomten Blickwinkel auf und meldet ihn der Kamerasicht', () => {
    expect(cpp).not.toContain('FOVAngle = CameraFieldOfView;');
    expect(body(cpp, 'UpdateCameraCapture')).toContain('CameraCapture->FOVAngle = GetCameraViewFieldOfView();');
    expect(shared).toContain('virtual bool StepCameraZoom(float /*Steps*/) { return false; }');
    expect(cpp).toContain('bcs.SpotCamera.Camera zoom <in|out|factor>');
  });
});

describe('Maussteuerung aus der Kamerasicht (mouse_control)', () => {
  it('dreht an der Kamera eigene Achsen mit Grenzen, Tempo und Beschleunigung', () => {
    const { h, cpp, shared } = generate(withFeature('camera', 'SpotCameraComponent', 'mouse_control'));
    expect(h).toContain('public IBcsMouseControllable');
    expect(h).toContain('TArray<FSpotCameraMouseAxis> MouseAxes;');
    for (const field of ['EBcsMouseDirection Mouse', 'FName Socket;', 'FName MovingPart;', 'EBcsMouseTurnAxis TurnAxis', 'bool bLimit', 'float MinAngle', 'float MaxAngle', 'float Speed', 'float Acceleration']) {
      expect(shared, field).toContain(field);
    }
    expect(body(cpp, 'StepMouseRow')).toContain('FMath::Clamp(Runtime.Goal, Config.MinAngle, Config.MaxAngle)');
    expect(h).toContain('LeftMouseAction = ESpotCameraMouseAction::ZoomIn;');
    expect(h).toContain('RightMouseAction = ESpotCameraMouseAction::ZoomOut;');
    expect(shared).not.toContain('Fire UMETA');
  });

  it('steuert am Turmsystem dessen Achsen, Grenzen und Sperrzonen gelten weiter', () => {
    const { h, cpp, shared } = generate(withFeature('turret', 'TurretComponent', 'mouse_control'));
    expect(shared).toContain('Fire UMETA');
    expect(h).toContain('LeftMouseAction = ETurretMouseAction::Fire;');
    expect(h).toContain('RightMouseAction = ETurretMouseAction::ZoomHold;');
    expect(cpp).not.toContain('::StepMouseRow(');
    const aim = body(cpp, 'UpdateAim');
    expect(aim.indexOf('GetMouseGoal(Index, Wanted);')).toBeGreaterThan(-1);
    expect(aim.indexOf('FMath::Clamp(Wanted, Config.MinAngle, Config.MaxAngle)')).toBeGreaterThan(aim.indexOf('GetMouseGoal'));
    expect(aim).toContain('ApplyBlockZones();');
    expect(body(cpp, 'UpdateTarget')).toContain('if (IsMouseControlled())');
    expect(body(cpp, 'CheckFire')).toContain('(bRequireAim || bUsedByAI) && !IsAimedAtTarget() && !bMouseFiring');
  });

  it('lässt das Turmsystem ohne Maussteuerung unverändert', () => {
    expect(generate(createClass(catalog, 'turret', 'TurretComponent')).cpp).not.toContain('Mouse');
  });

  it('ist per Konsole und Log testbar', () => {
    const { h, cpp } = generate(withFeature('camera', 'SpotCameraComponent', 'mouse_control'));
    expect(cpp).toContain('TEXT("bcs.SpotCamera.Mouse")');
    expect(h).toMatch(/UFUNCTION\(BlueprintCallable, Category="Debug"\)\n\tvirtual void LogMouseControl\(\) const override;/);
  });
});

describe('Terminal-Inhalt Steuerung (tc_control)', () => {
  const spec = createTerminalContent(catalog, 'tc_control', 'TerminalControlContent');
  const { h, cpp } = generate(spec);

  it('bringt die Kamerasicht mit und zählt als eigener Inhaltstyp', () => {
    expect('tc_camera' in spec.features).toBe(true);
    expect('tc_map' in spec.features).toBe(false);
    expect(terminalContentType(spec)?.feature).toBe('tc_control');
    expect(h).toContain('FText Label = FText::FromString(TEXT("Control"));');
    expect(terminalContentType(createTerminalContent(catalog, 'tc_camera', 'TerminalCameraContent'))?.feature).toBe('tc_camera');
  });

  it('endet, wenn der Inhalt verschwindet oder die Kamera wechselt', () => {
    expect(body(cpp, 'UpdateCameraWatch')).toContain('FollowShownCamera();');
    expect(body(cpp, 'NativeDestruct')).toContain('StopMouseControl();');
  });

  it('gibt und nimmt den Kanal Controlled', () => {
    expect(body(cpp, 'GetExchangeChannels')).toContain('AddControlChannels(OutOutputs, OutInputs);');
    expect(body(cpp, 'ReceiveExchangeActor')).toContain('ReceiveControlExchange(Channel, Actor)');
  });
});

describe('Terminal-Platz: Zoom und Maus an den Bildschirm', () => {
  const { h, cpp } = generate(createClass(catalog, 'terminal_station', 'TerminalStationComponent'));

  it('zoomt mit dem Mausrad, im Zeiger-Modus gehört es dem Bildschirm unter dem Zeiger', () => {
    expect(h).toContain('float MaxStationZoom = 4.f;');
    const scroll = body(cpp, 'OnCursorScrollInput');
    expect(scroll).toContain('if (bZoomOverScreens || !GetCursorScreen())');
    expect(scroll).toContain('CursorInteraction->ScrollWheel(');
    expect(body(cpp, 'EnterStation')).toContain('StationZoom = 1.f;');
  });

  it('gibt die Steuerung beim Verlassen und beim Wechsel zum Zeiger zurück', () => {
    expect(body(cpp, 'LeaveStation')).toContain('EndStationControl(false);');
    expect(body(cpp, 'SetCursorMode')).toContain('EndStationControl(false);');
    expect(body(cpp, 'OnCursorClickInput')).toContain('CheckControlRequest();');
  });

  it('hat Konsolenbefehle für beides', () => {
    expect(cpp).toContain('TEXT("bcs.TerminalStation.Zoom")');
    expect(cpp).toContain('TEXT("bcs.TerminalStation.Control")');
  });
});
