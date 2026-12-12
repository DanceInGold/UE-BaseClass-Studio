# Kurzreferenz aller Presets

Eine Seite pro Blick: Was hat jede Komponente an Schnittstellen, und wo stellt man was ein. Ausführlich (Diagramme, Aufbau in Blender, Ideen) steht es auf den einzelnen Preset-Seiten, die [Übersicht](README.md) verlinkt sie alle.

**So liest du die Tabellen**

- **Einstellen:** Properties im Details-Panel (EditAnywhere). In Klammern der Standardwert.
- **Lesen:** Ausgaben in der Daten-Struct `Data`, die andere Klassen über *Werte lesen von …* bekommen.
- **Aufrufen:** BlueprintCallable- und BlueprintPure-Funktionen.
- **Events:** Delegates zum Binden im Blueprint (`On…`). Mit *(BP)* markiert: Blueprint-Event zum Überschreiben.
- **Konsole:** `bcs.<Kurzname>.<Befehl>`. Der Kurzname ist der Klassenname ohne Endung `Component`, `Widget`, `Actor`, `Content`, `Character` oder `Pawn` (aus `ShipDetectionComponent` wird `ShipDetection`). Unten steht er für den Beispielnamen des Presets.
- Was nur mit einem optionalen Baustein da ist, steht mit dessen Kürzel dabei, z. B. *(e_jam)*.

## Gilt für alle

| Was | Schnittstelle |
|---|---|
| An/Aus (nur Components) | `bStartEnabled` (an), `SetComponentEnabled`, `IsComponentEnabled`, Konsole `bcs.<Kurzname>.Enable <0\|1\|toggle>` |
| Debug | CVar `bcs.<Kurzname>.Debug 0\|1` für alle, Property `bDrawDebug` pro Instanz, `bcs.<Kurzname>.List`, eine `Log…()`-Funktion pro Klasse. Alles nur außerhalb von Shipping |
| Filter | Fast alle Befehle nehmen am Ende einen optionalen `[ActorFilter]`: nur Besitzer, deren Name den Text enthält |
| Tasten (Klassen mit Eingaben) | Generierte Input Actions und Mapping Contexts. Fehlen die Assets: Knopf *Create Input Assets* im Details-Panel oder `bcs.<Kurzname>.CreateInput`. `bcs.<Kurzname>.Input` zeigt, welche Gruppen aktiv sind |

### Systembasis (alle außer Widgets)

| Baustein | Einstellen | Lesen | Aufrufen | Events |
|---|---|---|---|---|
| Zustand `sys_state` | – (`State` startet Offline, BeginPlay setzt Online) | `bOnline` | `SetState`, `IsOnline` | `OnStateChanged` |
| Energiebedarf `sys_power` | `PowerDraw` (25 kW), `PowerPriority` (1) | – | – | – |
| Schaden `sys_health` | `MaxHealth` (100) | `HealthRatio` | `ApplySystemDamage` | `OnSystemDamaged` (BP) |

### Allgemeine Bausteine

| Baustein | Einstellen | Aufrufen / Events |
|---|---|---|
| Ziele finden `finder` | `TargetTag` („Enemy“), `TargetClass`, `ScanRadius` (8000 cm), `ScanInterval` (0,5 s) | `GetBestTarget`, `GetNearestTarget` |
| Auf Ziel ausrichten `rotate` | `TurnSpeed` (90 °/s), `MaxYawFromRest` (120°) | `IsAimedAt` |
| Kamera für Terminal `cam` | `bCameraEnabled` (an), `CameraMesh`, `CameraSocket` (leer = erster Socket `Camera…`), `CameraOffset`, `CameraFieldOfView` (60°), `CameraResolution` (512), `CameraAspectRatio` (1,78), `CaptureRate` (30/s), `CameraQuality` (Günstig), `CameraExposure` | `SetCameraEnabled`, `GetCameraTexture`, `GetCameraTransform`, `SetCameraZoom`, `LogCamera`, `SetCameraOnScreen`, `bcs.<Kurzname>.Camera on\|off\|show\|hide\|log`, `bcs.Camera.MaxActive` |
| Werte lesen von … `consume` | `SourceActor`, `SourceActorClass`, `PollInterval` (0,2 s) | Event `On<Quelle>DataReceived`, Wert `Last<Quelle>Data` |
| Entscheidung nach Werten `decide` | `ActivateThreshold` | `Mode`, Event `OnModeChanged` (BP) |
| Replikation `rep` | – | schaltet `bReplicates` und die Replikation aller markierten Properties ein |
| Debug `debug` | `bDrawDebug` | `LogState`, `bcs.<Kurzname>.List`, `.State`, `.Damage` |

---

## Erfassungssystem

`DetectionComponent` · Scene Component · Kurzname `Detection` · [Details](erfassung.md)

| | |
|---|---|
| **Einstellen** | `ScanRadius` (8000 cm), `ScanInterval` (0,5 s), `TargetTag` („Enemy“) oder `TargetClass` (aus *Ziele finden*), `MaxEntries` (16), `bAutoSelect` (an). `FriendlyTag` („Friendly“, e_iff), `SweepSpeed` (180 °/s, e_sweep), `JammingResistance` (0,5, e_jam) |
| **Lesen** | `DetectedActors`, `SelectedTarget`, `SelectedDistance`, `DetectionStatus`, `ScanRadius`, `ContactCount`, `NearestDistance`. `HostileCount` (e_iff), `SweepAngle` (e_sweep), `bJammed` (e_jam) |
| **Aufrufen** | `GetDetectedActors`, `GetSelectedTarget`, `GetSelectedDistance`, `GetStatus`, `SelectTarget`, `SelectNext`, `ClearSelection`, `GetNearestDistance`, `CountHostiles` (e_iff), `ApplyJamming` (e_jam), `LogDetection` |
| **Events** | `OnSelectedTargetChanged` (BP), `OnStateChanged` |
| **Konsole** | `List`, `Select <Name>`, `Next`, `Clear`, `Jam <Stärke>`, `Debug` |

**Um … einzustellen, ändere …**

- Reichweite: `ScanRadius`.
- Was erfasst wird: `TargetTag` am Ziel-Actor setzen, oder `TargetClass` (Haken *Nach Klasse filtern* in der App).
- Wie oft gesucht wird: `ScanInterval`.
- Länge der Liste: `MaxEntries`.
- Kein automatisches Wählen des nächsten Kontakts: `bAutoSelect` aus.
- Was als freundlich gilt: `FriendlyTag` an den eigenen Actors.

## Turmsystem

`TurretComponent` · Scene Component · Kurzname `Turret` · [Details](turm.md)

| | |
|---|---|
| **Einstellen** | `Sockets` (Liste, Knopf *Create Sockets From Meshes*), `bFollowDetectionSelection` (an), `DetectionSource`, `DetectedListField` („DetectedActors“), `SelectedField` („SelectedTarget“), `ReturnToRestDelay` (2 s), `AimTolerance` (2°). `FireRate` (2/s), `FirePattern` (Alternating, Simultaneous), `bAutoFire` (aus), `bRequireAim` (an), `ProjectileClass`, `Spread` (0,5°), `CasingClass`, `CasingSpeed`, `CasingSpread`, `CasingLifeSpan`. `MaxAmmo` (30), `ReloadTime` (3 s), `bAutoReload` (an), Sounds. `HeatPerShot` (0,08), `CoolingRate` (0,25), `CooledBelow` (0,3) (tu_heat). `BlockZones`, `ZoneMargin` (2°) |
| **Lesen** | `AimTarget`, `bAimed`, `bAtRest`, `Yaw`, `Pitch`, `Ammo`, `AmmoRatio`, `bReloading`. `Heat`, `bOverheated` (tu_heat) |
| **Aufrufen** | `SetAimTarget`, `ClearAimTarget`, `ReturnToRest`, `GetAimTarget`, `GetCurrentTarget`, `IsTargetAllowed`, `GetAllowedTargets`, `GetDetectionSystem`, `IsAimedAtTarget`, `IsAtRest`, `GetYaw`, `GetPitch`, `SetHingeOpen`, `PlayRecoil`, `PlaySocketEffect`, `CanFire`, `GetFireBlockReason`, `Fire`, `Reload`, `ConsumeAmmo`, `AddHeat` (tu_heat), `IsFireBlocked`, `LogTurret`, `LogSockets` |
| **Events** | `OnAimTargetChanged` (BP), `OnFired` (BP), `OnStateChanged` |
| **Konsole** | `List`, `Sockets`, `Targets`, `Aim <Name>`, `AimClear`, `Rest`, `Hinge <Socket> <0\|1>`, `Recoil`, `Effect <Socket\|all>`, `Fire`, `Reload`, `Debug` |

**Um … einzustellen, ändere …**

- Drehbereich und Tempo links/rechts: Socket-Eintrag *Gierachse* → `MinAngle`, `MaxAngle` (−180/180 = rundum), `Speed`, `Acceleration`.
- Höhenbereich: Socket-Eintrag *Nickachse*, gleiche Felder, positive Winkel nach oben.
- Rückstoß: Socket *Rückstoß* → `RecoilDistance`, `RecoilTime`, `RecoilReturnTime`.
- Klappe: Socket *Scharnier* → `ClosedAngle`, `OpenAngle`, `HingeSpeed`, `bOpenWhileReloading`.
- Effekt am Austrittspunkt: Socket *Austrittspunkt* → `EffectType` (Niagara, Volumen, Actor, nur Sound) und `Sound`.
- Auslöserate und Muster: `FireRate`, `FirePattern`.
- Selbstständig auslösen: `bAutoFire` an.
- Welches Erfassungssystem: `DetectionSource`, sonst eines unter dem Turm, sonst das erste am Actor.
- Nicht automatisch der Auswahl folgen: `bFollowDetectionSelection` aus.
- Schneller zurück in die Ruhelage: `ReturnToRestDelay`. Die Ruhelage ist die Stellung im Blueprint.
- Bereiche ohne Auslösen (z. B. Brücke): `BlockZones` mit `YawFrom`/`YawTo`/`PitchFrom`/`PitchTo`.

## Navigation

`NavigationComponent` · Actor Component · Kurzname `Navigation` · [Details](navigation.md)

| | |
|---|---|
| **Einstellen** | `Waypoints`, `AcceptRadius` (500 cm), `WarnDistance` (3000 cm, n_warn) |
| **Lesen** | `CurrentWaypoint`, `DistanceToWaypoint`, `Heading`, `bAutopilot` (n_auto), `bCollisionWarning` (n_warn) |
| **Aufrufen** | `AdvanceWaypoint`, `GetDistanceToWaypoint`, `GetHeading`, `SetAutopilot` (n_auto), `LogNavigation` |
| **Events** | `OnAutopilotChanged` (BP, n_auto), `OnStateChanged` |
| **Konsole** | `List`, `Next`, `Add <X> <Y> <Z>`, `Clear`, `Autopilot <0\|1>`, `State`, `Debug` |

**Um … einzustellen, ändere …**

- Ab wann ein Wegpunkt erreicht ist: `AcceptRadius`.
- Abstand der Kollisionswarnung: `WarnDistance`.

## Antrieb

`DriveComponent` · Actor Component · Kurzname `Drive` · [Details](antrieb.md)

| | |
|---|---|
| **Einstellen** | `MaxSpeed` (2000 cm/s), `Acceleration` (600 cm/s²), `FuelCapacity` (100), `Fuel`, `BurnRate` (0,5/s), `BoostMultiplier` (1,8, d_boost), `BoostDuration` (3 s, d_boost) |
| **Lesen** | `CurrentSpeed`, `Throttle`, `FuelRatio`, `bBoosting` (d_boost) |
| **Aufrufen** | `SetThrottle`, `StartBoost` (d_boost), `LogDrive` |
| **Events** | `OnStateChanged` |
| **Konsole** | `List`, `Throttle <-1..1>`, `Fuel <Menge>`, `Boost`, `State`, `Debug` |

**Um … einzustellen, ändere …** Höchstgeschwindigkeit `MaxSpeed`, Ansprechen `Acceleration`, Reichweite `FuelCapacity` und `BurnRate`.

## Energie

`PowerCoreComponent` · Actor Component · Kurzname `PowerCore` · [Details](energie.md)

| | |
|---|---|
| **Einstellen** | `MaxOutput` (500 kW), `OverloadFactor` (1,1, p_over) |
| **Lesen** | `AvailablePower`, `CurrentLoad` |
| **Aufrufen** | `GetAvailablePower`, `RegisterLoad`, `LogPower` |
| **Events** | `OnOverload` (BP, p_over), `OnStateChanged` |
| **Konsole** | `List`, `Load <Delta>`, `ResetLoad`, `State`, `Debug` |

**Um … einzustellen, ändere …** Leistung `MaxOutput`, Überlastgrenze `OverloadFactor` (Abschaltung ab `MaxOutput × OverloadFactor`). Verbrauch pro System über `PowerDraw` am System.

## Lebenspunkte und Schaden

`HealthComponent` · Actor Component · Kurzname `Health` · [Details](health.md)

| | |
|---|---|
| **Einstellen** | `Zones` (Knopf *Create Zones From Meshes*), pro Zone: `MeshComponent`, `MaxHealth` (100), `Weight` (1), `bCritical`, `MaxArmor`, `ArmorAbsorption` (h_armor), `CollisionMesh` (h_collision), `Stages` mit `HealthRatioAtOrBelow`, `ArmorRatioAtOrBelow`, `Mesh`, `ActivateComponents` (h_stages), `ActivateOnDestroyed`, `bHideOnDestroyed`, `bDetachOnDestroyed` (h_death). An der Komponente: `ActivateOnDeath`, `DestroyOwnerAfter` (−1 = nie), `FallbackZone` (h_ue_damage) |
| **Lesen** | `HealthRatio`, `bDead`, `ZoneStates` |
| **Aufrufen** | `ApplyZoneDamage`, `ApplyDamageToComponent`, `FindZone`, `FindZoneByComponent`, `GetZoneHealthRatio`, `GetHealthRatio`, `IsDead`, `GetZoneArmorRatio` (h_armor), `RepairZone`, `RepairAll` (h_repair), `LogZones` |
| **Events** | `OnZoneDamaged`, `OnZoneDestroyed`, `OnZoneStageChanged` (h_stages), `OnDeath` |
| **Konsole** | `List`, `Damage <Zone> <Menge>`, `Kill [Zone\|*]`, `Repair`, `Debug` |

**Um … einzustellen, ändere …**

- Was getroffen werden kann: pro Mesh eine Zone in `Zones`. Meshes ohne Zone nehmen keinen Schaden.
- Wann alles zerstört ist: `bCritical` an einer Zone (z. B. Rumpf), sonst wenn alle Zonen mit `Weight` > 0 zerstört sind.
- Anteil am Gesamtwert: `Weight` der Zone.
- Schadensbilder: `Stages` der Zone, Schwelle `HealthRatioAtOrBelow`, Ersatz-`Mesh`, Rauch usw. über `ActivateComponents`.
- Was beim Zerstören passiert: `ActivateOnDestroyed`, `bHideOnDestroyed`, `bDetachOnDestroyed` an der Zone, `ActivateOnDeath` und `DestroyOwnerAfter` an der Komponente.
- Unreal-Schaden ohne Treffer-Mesh: `FallbackZone`.

## Schiffsbewegung

`ShipMovementComponent` · Actor Component · Kurzname `ShipMovement` · [Details](schiff-und-figur.md#schiffsbewegung)

| | |
|---|---|
| **Einstellen** | Fahrt: `MaxSpeedKnots` (35), `AccelerationTime` (100 s bis 90 %), `ReverseThrustRatio` (0,2), `EngineSpoolUpTime` (20 s), `EngineSpoolDownTime` (10 s), `ThrottleChangeRate` (0,25/s), `CoastDrag`, `LateralDrag`, `TurnSpeedLoss` (0,8). Ruder: `MaxRudderAngle` (35°), `RudderRate` (5 °/s), `RudderOrderRate` (15 °/s), `RudderInputMode` (Incremental, Hold), `TurningCircleDiameter` (675 m), `YawResponseTime` (6 s), `LowSpeedSteering` (0,15). Krängung: `MaxHeelAngle` (6°), `HeelDirection` (IntoTurn, OutOfTurn), `HeelResponseTime` (4 s), `HeelStrength` (1). Allgemein: `MoveMode` (Auto, Physics, Kinematic), `MassTons` (9500), `bApplyMassToBody`, `ShipLength` (150 m). Wasserlage (sm_stabilize): `bStabilizeInWater`, `HeaveDamping` (1), `MaxHeaveSpeed` (100 cm/s), `RollDamping` (0,8), `PitchDamping` (1,5) |
| **Lesen** | `SpeedKnots`, `CurrentSpeed`, `Throttle`, `OrderedThrottle`, `Rudder`, `OrderedRudder`, `Heel`, `Heading`, `TurnRate`. Als Properties zusätzlich `EngineThrottle`, `RudderAngle`, `ForwardSpeed`, `LateralSpeed`, `YawRate`, `HeelAngle`, `bUsingPhysics` |
| **Aufrufen** | `SetThrottleOrder`, `SetThrottleInput`, `SetRudderOrder`, `SetRudderInput`, `CenterRudder`, `AllStop`, `GetSpeedKnots`, `GetHeading`, `SetSpeedKnots`, `SetWaterDamping`, `TakeControlForFirstPlayer`, `LogShipMovement` |
| **Schnittstelle** | `IBcsControllable` (`BeginBcsControl`, `EndBcsControl`, `IsBcsControlled`), damit der Terminal-Platz die Steuerung übergeben kann |
| **Tasten** | Gruppe *Ship*: Fahrhebel W/S, Ruder A/D, Ruder mittschiffs R, Alle Maschinen stopp X |
| **Konsole** | `List`, `Throttle <-1..1>`, `Rudder <Grad>`, `Speed <kn>`, `Stop`, `Stabilize <0\|1>`, `Damping [Auf/Ab Rollen Stampfen [MaxAufAb]]`, `Control`, `Input`, `CreateInput`, `Debug` |

**Um … einzustellen, ändere …**

- Höchstfahrt: `MaxSpeedKnots`.
- Wie träge das Schiff Fahrt aufnimmt: `AccelerationTime`, Maschine `EngineSpoolUpTime`/`EngineSpoolDownTime`.
- Rückwärtsfahrt: `ReverseThrustRatio`.
- Wie eng es dreht: `TurningCircleDiameter`. Wie schnell es in die Drehung kommt: `YawResponseTime`.
- Ruderweg und -tempo: `MaxRudderAngle`, `RudderRate`.
- Ruder bleibt stehen oder federt zurück: `RudderInputMode` (Incremental bzw. Hold).
- Schräglage in der Kurve: `MaxHeelAngle`, `HeelDirection`, `HeelStrength`.
- Ohne Wasser testen: `MoveMode` = Kinematic.
- Schiff schaukelt zu stark: `RollDamping`, `PitchDamping`, `HeaveDamping` (im Spiel mit `bcs.ShipMovement.Damping` ausprobieren).
- Andere Tasten: die generierten Mapping Contexts bearbeiten.

## Terminal-Platz (possessbar)

`TerminalStationComponent` · Scene Component · Kurzname `TerminalStation` · [Details](schiff-und-figur.md#terminal-platz-possessbar)

| | |
|---|---|
| **Einstellen** | `StationName` („Terminal“), `bPossessable` (an), `InteractionRadius` (200 cm), `TransitionTime` (0,8 s), `CameraFOV` (75), `LookYawLimit` (70°), `LookPitchLimit` (45°), `LookSensitivity` (2,5), `bControlOwnerComponents` (an), `ControlFilter`, `bHideUserWhileUsing` (an), `ExitOffset`, `ExitSearchRadius` (120 cm), `MaxFloorDistance` (250 cm), `CursorReach` (500 cm), `bCursorOnEnter` (aus) |
| **Lesen** | `bInUse` |
| **Aufrufen** | `EnterStation`, `LeaveStation`, `IsInUse`, `GetUser`, `GetStationCamera`, `FindExitLocation`, `SetCursorMode`, `ToggleCursorMode`, `IsCursorMode`, `GetCursorScreen`, `LogTerminalStation` |
| **Events** | `OnStationEntered`, `OnStationLeft`, `OnCursorModeChanged` |
| **Schnittstelle** | `IBcsInteractable` (`CanBcsInteract`, `BcsInteract`, `GetBcsInteractText`) |
| **Tasten** | Gruppe *Station*: Verlassen E, Umsehen Maus. *CursorSwitch*: Mauszeiger an/aus linke Alt-Taste. *Cursor* (nur im Zeiger-Modus): Klick linke Maustaste, Mausrad |
| **Konsole** | `List`, `Enter <Name>`, `Leave`, `ExitTest <Name>`, `Cursor [on\|off\|toggle]`, `Input`, `CreateInput`, `Debug` |

**Um … einzustellen, ändere …**

- Kameraposition: die Lage der Komponente selbst im Blueprint.
- Bildschirme an der Konsole anklicken: linke Alt-Taste am Platz (Taste im Asset `IMC_TerminalStation_CursorSwitch`), Reichweite `CursorReach`.
- Welche Komponenten gesteuert werden: `ControlFilter` (Name enthält Text), ganz aus mit `bControlOwnerComponents`.
- Wo man beim Verlassen landet: `ExitOffset`, `ExitSearchRadius`.
- Umsehen begrenzen: `LookYawLimit`, `LookPitchLimit`.

## Drohnenkamera

`DroneCameraComponent` · Scene Component · Kurzname `DroneCamera` · [Details](schiff-und-figur.md#drohnenkamera)

| | |
|---|---|
| **Einstellen** | `LaunchTime` (3 s), `OrbitPivotOffset` (0, 0, 1000), `OrbitDistance` (12000 cm), `MinDistance` (3000), `MaxDistance` (40000), `ZoomStep` (1500), `ZoomSmoothing` (6), `StartPitch` (−18°), `StartYaw` (0°), `MinPitch` (−80°), `MaxPitch` (10°), `bFollowShipYaw` (an), `MinHeightAboveShip` (300 cm), `LookSensitivity` (2,5), `CameraFOV` (80), `BlendTime` (0,4 s), `ActivationRange` (50000 cm), `bBindToggleOnStart` (an). Frei (dc_free): `FreeAreaCenter` (0, 0, 4000), `FreeAreaExtent` (20000, 10000, 6000), `FreeSpeed` (3000 cm/s), `FreeBoostFactor` (3), `FreeAcceleration` (4) |
| **Lesen** | `DroneState` (Off, Launching, Orbit, Free) |
| **Aufrufen** | `LaunchDrone`, `RecallDrone`, `ToggleDrone`, `SwitchDroneMode`, `IsDroneActive`, `GetDroneCamera`, `SetZoomDistance`, `LogDroneCamera` |
| **Events** | `OnDroneStateChanged` |
| **Tasten** | *DroneToggle*: V. *Drone*: Maus, Mausrad, Tab (Modus). *DroneFree*: WASD, Leertaste, Strg, Shift |
| **Konsole** | `List`, `Toggle`, `Mode`, `Zoom <cm>`, `Input`, `CreateInput`, `Debug` |

**Um … einzustellen, ändere …**

- Startpunkt: Lage der Komponente.
- Worum sie kreist: `OrbitPivotOffset`. Zoombereich: `MinDistance`, `MaxDistance`, `ZoomStep`.
- Kamera dreht nicht mit dem Schiff: `bFollowShipYaw` aus.
- Bereich im freien Flug: `FreeAreaCenter`, `FreeAreaExtent` (relativ zum Schiff).
- Wie nah die Sicht am Schiff sein muss, damit V wirkt: `ActivationRange` (0 = immer).

## Spielfigur (Ego-Perspektive)

`CrewCharacter` · Character · Kurzname `Crew` · [Details](schiff-und-figur.md#spielfigur-ego-perspektive)

| | |
|---|---|
| **Einstellen** | `WalkSpeed` (450), `SprintSpeed` (750), `LookSensitivity` (1), Sprunghöhe, Augenhöhe und FOV über die Parameter in der App. `bCameraFollowsDeckTilt` (an), `DeckTiltFactor` (1), `DeckTiltSmoothing` (8). `InteractDistance` (300 cm), `bShowInteractHint` (an) |
| **Lesen** | `FirstPersonCamera` |
| **Aufrufen** | `IsCharacterInputBlocked`, `GetStandingOn`, `Interact`, `FindInteractable` |
| **Events** | `OnInteractFocusChanged` |
| **Tasten** | *Character*: WASD, Maus, Leertaste, Shift. Interaktion E |
| **Konsole** | `List`, `Interact`, `Input`, `CreateInput`, `Debug` |

**Um … einzustellen, ändere …** Lauftempo `WalkSpeed`/`SprintSpeed`, Reichweite für E `InteractDistance`, Kamera neigt sich nicht mit dem Deck `bCameraFollowsDeckTilt` aus oder schwächer mit `DeckTiltFactor`.

## Anzeige

`StatusDisplayWidget` · User Widget · Kurzname `StatusDisplay` · [Details](anzeige.md)

| | |
|---|---|
| **Einstellen** | Quelle über *Werte lesen von …*. `bDebugDisplay` |
| **Aufrufen** | `SetStatus` (ui_status), `SetWarning` (ui_warn), `LogDisplay` |
| **Konsole** | `List`, `Status <Text>`, `Warn <0\|1>`, `Debug` |

**Um … einzustellen, ändere …** Welche Werte erscheinen: Felder im Baustein *Werte lesen von …* in der App. Aussehen: Layout im Widget-Blueprint.

## Terminal

`TerminalWidget` · User Widget · Kurzname `Terminal` · [Details](terminal.md)

| | |
|---|---|
| **Einstellen** | `TargetActor`, `TargetActorTag`, `RefreshInterval` (0,1 s), `Windows` (pro Fenster `Slot`, `Contents` mit `Content` und `Source`, `SwitchKey`, *Show Tabs*), `WindowGap` (8), `FrameColor`, `ActiveTabColor`, `bSyncDetection` (an), `ContactListField` („DetectedActors“). Übergabe (tm_aim): `bAutoHandOver` (an), `AimFunction` („SetAimTarget“), `ClearAimFunction` („ClearAimTarget“), `TurretFilter` |
| **Aufrufen** | `GetTerminalActor`, `SetTerminalActor`, `RefreshTerminal`, `GetTerminalSources`, `GetContactActors`, `GetSelectedContact`, `SelectContact`, `SelectNextContact`, `ClearContactSelection`, `SetWindowContent`, `SetWindowContentByLabel`, `NextWindowContent`, `ResetWindows`, `GetWindowContent`, `GetWindowContentIndex`, `HandleTerminalKey`, `GetTurretSystems`, `HandOverToTurret`, `HandOverSelectedContact`, `ClearTurretAim`, `GetHandedOverContact`, `LogTerminal` |
| **Events** | `OnTerminalRefreshed`, `OnContactSelected`, `OnWindowContentChanged`, `OnContactHandedOver` (alle BP) |
| **Konsole** | `List`, `Windows`, `Show <Slot> <Name\|Index\|next\|default>`, `Contents`, `Cameras`, `Refresh`, `Select <Kontakt>`, `Next`, `Clear`, `HandOver`, `AimClear`, `Debug` |

**Um … einzustellen, ändere …**

- Welches Schiff angezeigt wird: `TargetActor` oder `TargetActorTag`, sonst der Owning Pawn.
- Fenster und ihre Inhalte: `Windows`. Der erste Inhalt ist der Standard.
- Inhalt per Taste wechseln: `SwitchKey` am Fenster.
- Nur eine Komponente zeigen (z. B. vorderes Turmsystem): `Source` am Inhalt.
- Auswahl nicht automatisch ans Turmsystem geben: `bAutoHandOver` aus. Nur bestimmte Turmsysteme: `TurretFilter`.

## Terminal-Inhalt

`TerminalMapContent` (je Inhaltstyp eine Klasse) · User Widget · Kurzname z. B. `TerminalMap` · [Details](terminal.md#inhalte)

| | |
|---|---|
| **Einstellen** | Alle: `Label`, `TargetActor`, `RefreshInterval` (0,1 s). Karte (tc_map): `MapRange` (50000 cm), `MinMapRange`, `MaxMapRange`, `ZoomStep` (1,5), `bHeadingUp` (an), `ContactListField`, `bDrawMap`, `PickRadius` (16), Farben `ShipColor`, `ContactColor`, `SelectedColor`, `GridColor`, `LabelFont`, `LabelSize`, `bScaleWithMap`, `ReferenceMapRadius`. Lageanzeige (tc_nav): `RudderField` („RudderAngle“), `ThrottleField` („Throttle“). HELM (tc_helm): Teile unter *Helm › Parts*, `TapeSpan` (90°), `bRoseHeadingUp` (an), `HeelScale`, Farben, `LabelFont`, Feldnamen unter *Helm › Erweitert*. Live-Status (tc_status): `DamagedBelow` (0,5) und die Feldnamen `OnlineField`, `StateField`, `HeatField`, `OverheatedField`, `HealthField`, `DeadField`. Kamerasicht (tc_camera): `bShowCrosshair`, `bShowTargetMarker`, `bShowInfo` (alle an), `NextCameraKey` (C), `CrosshairColor`, `TargetMarkerColor`, `NoSignalColor`, `InfoFont`, `InfoSize`. Werteliste (tc_values): `Rows` (je Zeile `Value` aus dem Dropdown, `Source`, `Label`, `Unit`, `Scale`), `Decimals` (1), `MissingText` („-“), `ValueFont`, `ValueSize`, `LabelColor`, `ValueColor` |
| **Lesen** | `NavState` (tc_nav), `GetValueLines` (tc_values) |
| **Aufrufen** | Alle: `GetContentActor`, `GetContentSources`, `GetTerminal`, `GetSourceFilter`, `IsContentShown`, `GetTerminalSelection`, `SetTerminalSelection`, `GetTerminalHandedOver`, `RequestWindowContent`. Karte: `GetContacts`, `GetSelectedContact`, `GetSelectedContactData`, `SelectContact`, `SelectNextContact`, `ClearContactSelection`, `SelectContactAt`, `SetMapRange`, `ZoomIn`, `ZoomOut`, `MapPositionToLocal`. Lage: `GetNavState`. Status: `GetSystemStatus`. HELM: `GetHelmState`, `GetHelmLines`, `ToggleDrone`, `SwitchDroneMode`. Kamerasicht: `NextCamera`, `SetCameraIndex`, `GetCameraIndex`, `GetCameraCount`, `GetShownCamera`, `GetShownCameraLabel`, `GetShownCameraTexture`, `GetTargetPicturePosition`, `HandleCameraKey` |
| **Events** | `OnContentRefreshed`, `OnContentShownChanged`, `OnContactsUpdated`, `OnContactSelected`, `OnNavStateUpdated`, `OnSystemStatusUpdated`, `OnHelmStateUpdated`, `OnCameraChanged`, `OnValuesUpdated` (alle BP) |
| **Konsole** | `List`, `Refresh`, `Zoom <in\|out\|Meter>` (Karte), `Drone [toggle\|mode]` (HELM), `NextCamera` (Kamerasicht), `Debug` |

**Um … einzustellen, ändere …**

- Kartenmaßstab: `MapRange`, Grenzen `MinMapRange`/`MaxMapRange`, Zoomschritt `ZoomStep`.
- Karte nordausgerichtet statt Bug oben: `bHeadingUp` aus.
- Lageanzeige liest andere Werte: `RudderField`, `ThrottleField` auf den Property-Namen der Quelle.
- Ab wann eine Komponente als beschädigt gilt: `DamagedBelow`.
- Eine feste Kamera statt durchschalten: `Source` im Fenster-Eintrag (z. B. `Front`).

## Leer

`CustomActor` · Actor · Kurzname `CustomActor` · [Details](leer.md)

Nur Systembasis und allgemeine Bausteine (siehe oben und [Bausteine](bausteine.md)). Konsole mit *Debug*: `List`, `State`, `Damage <Menge>`, `Debug`.
