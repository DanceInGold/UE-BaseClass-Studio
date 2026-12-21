# 🪑 Terminal-Platz

> Ein Sitzplatz an einer Konsole: Die Figur drückt E, die Kamera fährt an den Platz, die Tasten gehen ans Schiff, Alt holt den Mauszeiger für die Bildschirme.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `terminal_station` | Scene Component | `TerminalStationComponent` | `TerminalStation` | 🔴 | `InputCore`, `EnhancedInput`, `AssetRegistry` |

🔴 Possessen, Kamera und Eingaben laufen lokal.

## Was es macht

- **Platz übernehmen:** Die Lage der Komponente ist die Kameraposition. Die Kamera fährt weich hinein und dreht mit dem Schiff.
- **Steuern:** Komponenten mit `IBcsControllable` (z. B. [Schiffsbewegung](../ship_movement/README.md)) bekommen die Tasten.
- **Sicher aussteigen:** auch bei voller Fahrt, nie in Wand oder Boden.
- **Mauszeiger:** Alt schaltet zwischen Umsehen und Zeiger, Klick und Mausrad gehen an den Bildschirm unter dem Zeiger.
- **Wofür:** Brücke, Steuerstand, jede Konsole, an der man etwas bedient.

## So funktioniert es

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Frei
    Frei --> Einsteigen: E (IBcsInteractable)
    Einsteigen --> Umsehen: Kamera fährt in TransitionTime
    Umsehen --> Zeiger: Alt
    Zeiger --> Umsehen: Alt
    Umsehen --> Aussteigen: E
    Zeiger --> Aussteigen: E
    Aussteigen --> Frei: sichere Stelle gefunden
```

Die Figur bleibt possessed. Sie wird versteckt, ohne Kollision mitgenommen, und eine eigene Kamera am Platz übernimmt per `SetViewTargetWithBlend`. Beim Aussteigen prüft der Platz der Reihe nach: alte Stelle, `ExitOffset`, zwei Ringe. Jede Stelle braucht Boden, Platz für die Kapsel und keine Wand dazwischen.

## Kompatible Presets

```mermaid
flowchart LR
    me((🪑 Terminal-Platz))
    crew[🧍 Spielfigur] -- "E" --> me
    me -- "Tasten W/S, A/D, R, X" --> sm[🚢 Schiffsbewegung]
    me -- "Klick, Mausrad (Alt)" --> term[🖥️ Terminal<br/>auf Widget Component]
    me -. "eigene Komponente<br/>mit IBcsControllable" .-> any[beliebig]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class crew,sm,term partner
    class any optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🧍 Spielfigur](../crew_character/README.md) | findet den Platz über `IBcsInteractable`, E steigt ein | `InteractionRadius` am Platz, `InteractDistance` an der Figur |
| [🚢 Schiffsbewegung](../ship_movement/README.md) | bekommt die Tasten über `IBcsControllable` | `ControlFilter`, ganz aus mit `bControlOwnerComponents` |
| [🖥️ Terminal](../terminal/README.md) | Bildschirm an der Konsole mit dem Mauszeiger bedienen | `CursorReach` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Platz** `ts_core` | ✓ | Kamera, Einsteigen, Steuerung weitergeben, sicheres Verlassen. Gruppe *Station* (Priorität 3): E verlassen, Maus umsehen |
| **Mauszeiger am Platz** `ts_cursor` | ✓ | Linke Alt-Taste (*CursorSwitch*), Klick und Mausrad (*Cursor*, Priorität 6) an Bildschirme. Eigene Widget Interaction Component, an der Figur ist nichts nötig |
| **Terminal-Tasten am Platz** `ts_terminal` | ✓ | Gruppe *StationTerminal*: *C* nächste Kamera, *Tab* nächster Inhalt, an die Terminals desselben Actors. `TerminalFilter`, `PressStationTerminals`, `GetStationTerminals` |
| **Debug und Konsolenbefehle** `ts_debug` | ✓ | Kamera, Blickfeld, Reichweite, Ausstiegsstelle im Viewport. `LogTerminalStation` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Kameraposition festlegen | Lage der Komponente selbst, X = Blickrichtung | Viewport |
| Name im Hinweis | `StationName` („Terminal“) | *Station* |
| Platz sperren | `bPossessable` aus | *Station* |
| näher oder weiter einsteigen | `InteractionRadius` (200 cm) | *Station* |
| Kamerafahrt schneller | `TransitionTime` (0,8 s) | *Station › Camera* |
| Umsehen begrenzen | `LookYawLimit` (70°), `LookPitchLimit` (45°) | *Station › Camera* |
| nur bestimmte Komponenten steuern | `ControlFilter` (Name enthält Text) | *Station › Control* |
| beim Aussteigen woanders landen | `ExitOffset`, `ExitSearchRadius` (120 cm) | *Station › Exit* |
| Zeiger reicht nicht bis zum Bildschirm | `CursorReach` (500 cm) | *Station › Cursor* |
| Zeiger gleich beim Einsteigen an | `bCursorOnEnter` | *Station › Cursor* |
| Kamera im Terminal per Taste wechseln | `ts_terminal` an, Input-Assets anlegen (`bcs.TerminalStation.CreateInput`) | [mehr](details/terminal-tasten.md) |
| Tasten nur an einen Bildschirm | `TerminalFilter` (Name der Widget Component) | *Station › Terminal* |
| andere Taste für den Zeiger | Asset `IMC_TerminalStation_CursorSwitch` | Content Browser |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalStation.List` | alle Plätze, frei oder belegt, an oder aus, Zeiger und Bildschirm unter dem Zeiger |
| `bcs.TerminalStation.Enter <Name>` | Platz übernehmen, egal wo du stehst |
| `bcs.TerminalStation.Leave` | Platz verlassen |
| `bcs.TerminalStation.Cursor [on\|off\|toggle]` | Mauszeiger wie Alt |
| `bcs.TerminalStation.ExitTest <Name>` | wo du beim Aussteigen landen würdest |
| `bcs.TerminalStation.Enable <0\|1\|toggle> [Name]` | Platz aus oder an. Wer drinsitzt, wird sicher herausgesetzt |
| `bcs.TerminalStation.Input` / `.CreateInput` | aktive Gruppen / Assets anlegen |
| `bcs.TerminalStation.Terminal [Aktion]` | Bildschirme, die Tasten vom Platz bekommen. Mit Aktion, z. B. `NextCamera`: wie die Taste drücken |
| `bcs.TerminalStation.Debug 1` | Kamera mit Blickfeld, Reichweite, Kapsel an der Ausstiegsstelle (grün gefunden, rot Notlösung) |

Der Filter passt auch auf den Namen des Platzes, z. B. `HELM`. Pro Instanz `bDrawDebug`, aus Blueprints `LogTerminalStation()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Setup im ShipTest](details/setup-shiptest.md) | Platz HELM an der Brücke einrichten und testen |
| [Mauszeiger am Platz](details/mauszeiger.md) | Bildschirme anklicken, Tasten, Reichweite, Fehlersuche |
| [Terminal-Tasten am Platz](details/terminal-tasten.md) | nächste Kamera und nächster Inhalt per Taste, Fehlersuche |

<details>
<summary>💡 Ideen für später</summary>

- Server-RPCs für Steuerung und Interaktion.
- Mehrere Plätze mit eigenen Aufgaben (Maschine, Erfassungssystem, Turmsystem) über `ControlFilter`.

</details>
