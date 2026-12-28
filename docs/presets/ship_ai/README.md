# 🧠 KI für Schiffe

> Fährt ein Schiff von selbst, zum Beispiel einen Gegner: patrouilliert, kommt näher, hält Abstand und flieht je nach Lebenspunkten. Läuft nicht auf Grund.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `ship_ai` | Actor Component | `ShipAIComponent` | `ShipAI` | 🟡 | – |

🟡 Entscheidet auf dem Server. Die Bewegung der Schiffe muss ihr Actor selbst replizieren.

## Was es macht

- **Fährt wie ein Spieler:** gibt der [Schiffsbewegung](../ship_movement/README.md) am selben Actor Maschine und Ruder vor. Geht darum auch mit Buoyancy.
- **Land:** hält Abstand zur Küste, fährt um Inseln herum, bremst und fährt zur Not rückwärts.
- **Andere Schiffe:** weicht ihnen aus, auch wenn mehrere dasselbe Ziel umkreisen.
- **Verhalten:** vier fertige Profile von Angreifer bis Ängstlich, jeder Wert pro Klasse einstellbar.
- **Wofür:** gegnerische Schiffe aus dem [Spawner](../spawner/README.md), Patrouillen, Handelsschiffe ohne Ziel.

## So funktioniert es

```mermaid
flowchart LR
    P["🛟 Patrouille<br/>rund um den Startort"] -- "Ziel näher als<br/>NoticeDistance" --> A["Annähern"]
    A -- "CombatDistance<br/>erreicht" --> E["Umkreisen oder<br/>Bug zum Ziel"]
    E -- "Ziel fährt weg" --> A
    E & A -- "Leben unter<br/>FleeBelowHealth" --> F["Fliehen"]
    F -- "FleeDistance<br/>erreicht" --> P
    A -- "Ziel verloren" --> P

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class P,A,E,F s
```

Viermal pro Sekunde prüft die KI Ziel und Weg. Alle Profile und Werte: [Verhalten](details/verhalten.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((🧠 Schiffs-KI))
    me -- "Maschine, Ruder" --> sm[🚢 Schiffsbewegung]
    wo[🌍 Weltsystem] -- "Küsten, Zonen,<br/>Schiff des Spielers" --> me
    hp[❤️ Lebenspunkte] -- "HealthRatio, bDead" --> me
    det[📡 Erfassungssystem] -. "SelectedTarget" .-> me
    spa[🎯 Spawner] -. "erzeugt die Schiffe" .-> me
    me -- "TargetActor" --> tur[🗼 Turmsystem]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class sm,wo,hp,tur partner
    class det,spa optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🚢 Schiffsbewegung](../ship_movement/README.md) | **Pflicht** am selben Actor, fährt die Befehle der KI | nichts. Klasse neu schreiben, die KI braucht ihren neuen Stand |
| [🌍 Weltsystem](../world/README.md) | Küsten, Packeis, Zonen und das Schiff des Spielers als Ziel | nichts, eines im Level reicht. **Ohne** Weltsystem kennt die KI kein Land |
| [❤️ Lebenspunkte](../health/README.md) | entscheidet über die Flucht, ein zerstörtes Schiff bleibt stehen, auch seine [Türme](../turret/details/ki.md) | nichts, sonst `HealthField`, `DeadField`. Ohne Lebenspunkte flieht es nie |
| [🗼 Turmsystem](../turret/README.md) | nimmt sein Ziel von der KI und löst selbst aus | Häkchen `bUsedByAI` am [Turm des Gegners](../turret/details/ki.md) |
| [📡 Erfassungssystem](../detection/README.md) | seine Auswahl ist das Ziel | `TargetSource`, meist gar nicht nötig |
| [🎯 Spawner](../spawner/README.md) | lässt die Schiffe erscheinen | `SpawnClasses` am Spawner |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Fahren, Zustände und Befehle** `ai_core` | ✓ | `MoveTo`, `CancelMove`, `SetHome`, `ForceState`, `ReleaseState`, `GetAIState`, Events `OnAIStateChanged`, `OnArrived`, Ausgaben `AIState`, `WantedCourse` |
| **Nicht auf Grund laufen** `ai_land` | ✓ | Seekarte rund um das Schiff, Weg um Land herum |
| **Anderen Schiffen ausweichen** `ai_traffic` | ✓ | Abstand zu jeder Schiffsbewegung im Level, auch zum Spieler |
| **Patrouille** `ai_patrol` | ✓ | wechselnde Orte rund um den Startort, bleibt in seinem Gebiet oder seiner Spawnzone. Wetter- und Bauzonen zählen nicht |
| **Ziel und Verhalten** `ai_fight` | ✓ | Profile, `SetProfile`, `SetTarget`, `ClearTarget`, `GetTarget`, `GetTargetDistance`, `GetFightDistance`, Event `OnAITargetChanged`, Ausgaben `bHasTarget`, `TargetActor`, `TargetDistance`, `bTargetInSight`, `bFleeing` |
| **Debug und Konsolenbefehle** `ai_debug` | ✓ | `LogShipAI()`, Befehle unten, CVar `bcs.ShipAI.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| ein fertiges Verhalten | `Profile` (*Attacker*) | *AI › Behavior* |
| festlegen, wie nah es kommt | `CombatDistance` (80.000 cm = 800 m) | *AI › Behavior › Behavior* |
| dass es nicht näher kommt, nur weil sein Turm nicht so weit reicht | `bCloseInToTurretRange` (an) aus | *AI › Behavior* |
| früher oder später fliehen | `FleeBelowHealth` (0,15), 0 = nie | *AI › Behavior › Behavior* |
| früher oder später bemerken | `NoticeDistance` (800.000 cm = 8 km) | *AI › Behavior › Behavior* |
| Bug zum Ziel statt umkreisen | `Tactic` (*Circle*) auf *Bow on* | *AI › Behavior › Behavior* |
| ein anderes Ziel | `TargetSource` (*Automatic*) oder `SetTarget` | *AI › Target* |
| ein friedliches Schiff | `TargetSource` auf *None* | *AI › Target* |
| größere oder kleinere Runden | `PatrolRadius` (400.000 cm = 4 km) | *AI › Patrol* |
| dass es seine Zone verlassen darf | `bStayInZone` (an) aus | *AI › Patrol* |
| mehr Abstand zur Küste | `ShoreDistance` (40.000 cm = 400 m) | *AI › Sea* |
| mehr Abstand zu Schiffen | `ShipDistance` (15.000 cm = 150 m, dazu die Größe beider Schiffe) | *AI › Sea* |
| größere Inseln umfahren | `ChartRange` (480.000 cm = 4,8 km), dafür sieht es enge Durchfahrten schlechter | *AI › Sea › Erweitert* |
| Rechenzeit sparen | `StepInterval` (0,25 s) höher | *AI › Erweitert* |

Schneller, wendiger oder träger wird das Schiff an seiner [Schiffsbewegung](../ship_movement/README.md#einstellungen).

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.ShipAI.List [Filter]` | Zustand, Ziel, Verhalten, Kurs und Abstand ins Output Log |
| `bcs.ShipAI.Profile <Attacker\|Cautious\|Timid\|Patrol> [Filter]` | Verhalten im Spiel wechseln |
| `bcs.ShipAI.Health <0..1\|Auto> [Filter]` | die KI glaubt an diese Lebenspunkte, zum Testen der Flucht |
| `bcs.ShipAI.State <Auto\|Idle\|Patrol\|Approach\|Engage\|Flee> [Filter]` | Zustand festhalten, `Auto` gibt ihn wieder frei |
| `bcs.ShipAI.GoTo <Breite> <Länge> [Filter]` | dorthin fahren, um Land herum |
| `bcs.ShipAI.Debug 1` | Zustand, Ziel, geplanter Weg und Kurs über jedem Schiff, `2` dazu die Seekarte der KI (rot: Land, orange: Küste) |

Pro Instanz `bDrawDebug`, aus Blueprints `LogShipAI()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Einrichten und testen](details/einrichten.md) | vom Preset zum ersten Gegner, Auslösen auf den Spieler, Prüfliste, Fehlersuche |
| [Verhalten](details/verhalten.md) | die vier Profile, eigene Gegnerklassen, Befehle aus Blueprints, Grenzen |
| [Spawner](../spawner/README.md) | Gegner in Zonen erscheinen lassen |

<details>
<summary>💡 Ideen für später</summary>

- Hilfe rufen, in Gruppen fahren
- Zurück in den Hafen zum Reparieren
- Wassertiefe beachten, sobald die Karte sie kennt

</details>
