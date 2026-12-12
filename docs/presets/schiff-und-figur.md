# Presets: Schiffsbewegung, Terminal-Platz, Drohnenkamera, Spielfigur

Vier Presets, die zusammen ein fahrbares Schiff mit begehbarem Deck ergeben. Sie kennen sich nicht gegenseitig, sondern sprechen über zwei gemeinsame Schnittstellen in `BCS_SharedTypes.h`:

- `IBcsInteractable`: etwas, das eine Spielfigur benutzen kann (`CanBcsInteract`, `BcsInteract`, `GetBcsInteractText`). Der Terminal-Platz erfüllt sie.
- `IBcsControllable`: eine Komponente, die Eingaben eines Spielers übernehmen kann (`BeginBcsControl`, `EndBcsControl`, `IsBcsControlled`). Die Schiffsbewegung erfüllt sie.

Alle Tasten sind generierte **Input Actions** und **Mapping Contexts** (siehe [Preset-System › Eingaben](../04-preset-system.md#eingaben-input-actions)). Jede Komponente hat einen **An/Aus-Schalter** (`bStartEnabled`, `SetComponentEnabled`, `bcs.<Kurzname>.Enable`).

Wie man alles zusammen in einem neuen Projekt testet: [Anleitung: Schiff-Testprojekt](../anleitungen/schiff-testprojekt.md).

## Schiffsbewegung

- **Standard-Grundtyp:** Actor Component, Klassenname `ShipMovementComponent`, Kurzname `ShipMovement`
- **Multiplayer:** 🟡 eingeschränkt. Rechnet auf jedem Rechner selbst, Befehle bräuchten Server-RPCs.

| Baustein | Std. | Inhalt |
|---|---|---|
| **Bewegung** `sm_core` | ✓ | Maschine mit Hoch- und Herunterfahrzeit, Fahrt aus Schub und quadratischem Wasserwiderstand (Zeit bis 90 % Höchstfahrt), Auslaufen, Ruder mit Grad pro Sekunde, Drehkreis und Drehträgheit, Fahrtverlust in der Kurve, Krängung in oder aus der Kurve. Mit Physik als Beschleunigungen auf die simulierende Wurzel (verträgt sich mit Water-Plugin und BuoyancyComponent), sonst kinematisch. Ausgaben `SpeedKnots`, `Throttle`, `Rudder`, `Heel`, `Heading`, `TurnRate` u. a. Funktionen `SetThrottleOrder`, `SetRudderOrder`, `CenterRudder`, `AllStop`, `SetSpeedKnots` |
| **Wasserlage beruhigen** `sm_stabilize` | ✓ | Nur mit Physik: dämpft senkrechte Geschwindigkeit, Rollen und Stampfen, ohne die Fahrt zu bremsen (`HeaveDamping`, `MaxHeaveSpeed`, `RollDamping`, `PitchDamping`, `bStabilizeInWater`). `bcs.ShipMovement.Stabilize`, `.Damping` zum Einstellen im Spiel |
| **Steuerung** `sm_input` | ✓ | Gruppe *Ship* (Priorität 1): Fahrhebel W/S, Ruder D/A, Ruder mittschiffs R, Alle Maschinen stopp X. Erfüllt `IBcsControllable` |
| **Debug** `sm_debug` | ✓ | Anzeige über dem Schiff, Fahrtpfeil, Ruderlinie, Drehkreis. `bcs.ShipMovement.List`, `.Throttle`, `.Rudder`, `.Speed`, `.Stop`, `.Control`, `LogShipMovement` |

Standardwerte für 150 m, 9500 t, 35 kn: 100 s bis 90 % Fahrt, Maschine 20 s hoch und 10 s herunter, Ruder 35° mit 5 °/s, Drehkreis 675 m, Drehträgheit 6 s, Krängung bis 6° in die Kurve.

Das Modell: Schubbeschleunigung `A = 1,472 · Vmax / AccelerationTime`, Widerstand `k = A / Vmax²`. Bei voller Maschine erreicht das Schiff so nach `AccelerationTime` 90 % der Höchstfahrt. Die Ziel-Drehrate ist `Ruderanteil · Fahrt / (Drehkreis / 2)`, der Rumpf folgt ihr mit `YawResponseTime`. Die Krängung folgt der Fliehbeschleunigung.

## Terminal-Platz (possessbar)

- **Standard-Grundtyp:** Scene Component, Klassenname `TerminalStationComponent`, Kurzname `TerminalStation`
- **Multiplayer:** 🔴 nein. Possessen, Kamera und Eingaben laufen lokal.

| Baustein | Std. | Inhalt |
|---|---|---|
| **Platz** `ts_core` | ✓ | Die Lage der Komponente ist die feste Kameraposition. Die Figur benutzt den Platz mit der Interaktionstaste, die Kamera fährt weich hinein (`TransitionTime`) und dreht mit dem Schiff. Steuerbare Komponenten des Actors (gefiltert mit `ControlFilter`) bekommen die Eingaben. Gruppe *Station* (Priorität 3): Verlassen E, Umsehen Maus. Sicheres Verlassen: alte Stelle, `ExitOffset`, zwei Ringe, jeweils mit Bodentest, Kapseltest und Wandtest. Abschaltbar mit `bPossessable` |
| **Mauszeiger am Platz** `ts_cursor` | ✓ | Linke Alt-Taste (Gruppe *CursorSwitch*, Priorität 3) schaltet zwischen Umsehen und Mauszeiger um. Im Zeiger-Modus steht die Kamera, Klick und Mausrad (Gruppe *Cursor*, Priorität 6) gehen an den Bildschirm unter dem Zeiger, die Schiffstasten bleiben aktiv. Der Platz hat dafür eine eigene Widget Interaction Component (Quelle Maus), an der Figur ist nichts nötig. `CursorReach`, `bCursorOnEnter`, `SetCursorMode`, `ToggleCursorMode`, `IsCursorMode`, `GetCursorScreen`, Event `OnCursorModeChanged`. Beim Verlassen geht der Zeiger von selbst aus |
| **Debug** `ts_debug` | ✓ | Kamera, Blickfeld, Reichweite, Ausstiegsstelle. `bcs.TerminalStation.List`, `.Enter`, `.Leave`, `.ExitTest`, `.Cursor`, `LogTerminalStation` |

Die Figur bleibt possessed. Sie wird versteckt, ihre Kollision ausgeschaltet und sie fährt am Platz mit. Die Kamera ist ein eigener `ACameraActor` am Platz, der per `SetViewTargetWithBlend` übernommen wird. So gibt es keinen Wechsel des Pawns und nichts, was beim Zurückwechseln verloren gehen kann.

## Drohnenkamera

- **Standard-Grundtyp:** Scene Component, Klassenname `DroneCameraComponent`, Kurzname `DroneCamera`
- **Multiplayer:** ⚪ lokal.

| Baustein | Std. | Inhalt |
|---|---|---|
| **Drohne und Orbit** `dc_core` | ✓ | Die Lage ist der Startpunkt. Startflug als Bogen nach oben und hinten (`LaunchTime`), dann Orbit um `OrbitPivotOffset` mit Zoom zwischen `MinDistance` und `MaxDistance`, auf Wunsch mit dem Schiff drehend. Gruppen *DroneToggle* (Priorität 0, V) und *Drone* (Priorität 4: Maus, Mausrad, Tab) |
| **Freier Flug** `dc_free` | ✓ | Zweiter Modus: frei in drei Richtungen innerhalb eines Quaders relativ zum Schiff (`FreeAreaCenter`, `FreeAreaExtent`). Gruppe *DroneFree* (Priorität 5): WASD, Leertaste, Strg, Shift |
| **Debug** `dc_debug` | ✓ | Startpunkt, Orbit, Bereich. `bcs.DroneCamera.List`, `.Toggle`, `.Mode`, `.Zoom`, `LogDroneCamera` |

## Spielfigur (Ego-Perspektive)

- **Standard-Grundtyp:** Character, Klassenname `CrewCharacter`, Kurzname `Crew`
- **Multiplayer:** 🟡 eingeschränkt. Die Bewegung repliziert der Character, Interaktion und Kamera sind lokal.

| Baustein | Std. | Inhalt |
|---|---|---|
| **Figur** `fp_core` | ✓ | Kamera auf Augenhöhe, Gehen, Sprinten, Springen. Gruppe *Character* (Priorität 0): WASD, Maus, Leertaste, Shift. Eingaben werden beim Possessen gebunden und ruhen, solange ein Platz oder die Drohne aktiv ist |
| **Bewegter Untergrund** `fp_platform` | ✓ | Bewegung und Kamera nach der Physik, Figur dreht mit dem Schiff, Kamera neigt sich mit dem Deck (`bCameraFollowsDeckTilt`, `DeckTiltFactor`), schubst keine Physik-Objekte wie den simulierten Rumpf (`bPushPhysicsObjects`, Standard aus) |
| **Interaktion** `fp_interact` | ✓ | Blickstrahl, Taste E, benutzt alles mit `IBcsInteractable` am Actor im Blick oder am Untergrund. Event `OnInteractFocusChanged`, Hinweis auf dem Bildschirm |
| **Debug** `fp_debug` | ✓ | Blickstrahl, Untergrund, Eingaben. `bcs.Crew.List`, `.Interact`, `LogCrew` |

## Ideen für später

- Server-RPCs für Steuerung und Interaktion, replizierte Schiffsbewegung.
- Mehrere Plätze mit eigenen Aufgaben (Maschine, Erfassungssystem, Turmsystem) über `ControlFilter`.
- Fenster des Terminal-Konzepts am Platz (zurückgestellt, bis das Testprojekt steht).
- Kollisionsprüfung für die Drohne.
