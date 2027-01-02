# 🧍 Spielfigur

> Ego-Figur, die ruhig auf einem fahrenden Deck läuft und Plätze an Konsolen benutzt.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `crew_character` | Character | `CrewCharacter` | `Crew` | 🟡 | `InputCore`, `EnhancedInput`, `AssetRegistry` |

🟡 Die Bewegung repliziert der Character, Interaktion und Kamera sind lokal.

## Was es macht

- **Ego-Perspektive:** Kamera auf Augenhöhe, Gehen, Sprinten, Springen.
- **Fahrendes Deck:** fährt und dreht mit dem Schiff, Kamera neigt sich auf Wunsch mit, schubst den Rumpf nicht weg und bremst ihn nicht.
- **Kollision nach Tag:** stößt nur an Meshes mit dem Tag `CrewCollision`, an die Landschaft und an Gebäude der Welt. Alle anderen Meshes haben nur für die Figur keine Kollision.
- **Interagieren:** Blickstrahl und E benutzen alles mit `IBcsInteractable`, z. B. einen [Terminal-Platz](../terminal_station/README.md).
- **Eingaben ruhen**, solange ein Platz oder die Drohne aktiv ist.

## So funktioniert es

```mermaid
flowchart LR
    I[WASD, Maus] --> M[Bewegung nach<br/>der Physik]
    G[Untergrund<br/>bewegtes Deck] --> M
    G --> C[Kamera neigt sich<br/>DeckTiltFactor]
    L[Blickstrahl] --> F{IBcsInteractable<br/>im Blick?}
    F -- ja --> H["Hinweis [Interact] Name"]
    H -- E --> U[BcsInteract]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class I,M,G,C,L,F,H,U s
```

## Kompatible Presets

```mermaid
flowchart LR
    me((🧍 Spielfigur))
    me -- E --> st[🪑 Terminal-Platz]
    me -- V --> dc[🛸 Drohnenkamera]
    sm[🚢 Schiffsbewegung] -. bewegt das Deck .-> me
    me -. "eigenes Objekt<br/>mit IBcsInteractable" .-> any[beliebig]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class st,dc partner
    class sm,any optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🪑 Terminal-Platz](../terminal_station/README.md) | E steigt ein, Figur wird versteckt und fährt mit | `InteractDistance` |
| [🛸 Drohnenkamera](../drone_camera/README.md) | V startet, Figur-Eingaben ruhen solange | – |
| [🚢 Schiffsbewegung](../ship_movement/README.md) | Figur steht ruhig auf dem fahrenden Deck | `bCameraFollowsDeckTilt`, `DeckTiltFactor` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Ego-Perspektive** `fp_core` | ✓ | Kamera, Laufen, Umsehen, Springen, Sprinten. Gruppe *Character* (Priorität 0) |
| **Laufen auf fahrendem Schiff** `fp_platform` | ✓ | mitfahren und mitdrehen, Kamera neigt sich mit, schubst keine Physik-Objekte und hält sie nicht auf |
| **Kollision nur mit markierten Meshes** `fp_collision` | ✓ | Tag `CrewCollision`, Liste von Klassen, `IsSolidForCharacter`. [Anleitung](details/kollision.md) |
| **Interagieren** `fp_interact` | ✓ | Blickstrahl, E, Hinweis auf dem Bildschirm, Event `OnInteractFocusChanged` |
| **Debug und Konsolenbefehle** `fp_debug` | ✓ | Blickstrahl, Untergrund, Eingaben. `LogCrew` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| schneller laufen | `WalkSpeed` (450), `SprintSpeed` (750) | *Character › Movement* |
| Maus empfindlicher | `LookSensitivity` (1) | *Character › Camera* |
| Sprunghöhe, Augenhöhe, FOV | Parameter in der App | App |
| Kamera kippt nicht mit dem Deck | `bCameraFollowsDeckTilt` aus oder `DeckTiltFactor` kleiner | *Character › Ship* |
| Figur und Physik-Objekte schubsen sich (kann das Schiff nach einem Ruckler stoppen) | `bPushPhysicsObjects` an, im Spiel `SetPushPhysicsObjects` | *Character › Ship* |
| festlegen, woran die Figur stößt | `CollisionTags` (`CrewCollision`), `CollisionClasses` (Landschaft) | *Character › Collision* |
| an alles stoßen, was Pawns blockt | `bCollideOnlyWithTagged` aus, im Spiel `SetCollideOnlyWithTagged` | *Character › Collision* |
| weiter weg interagieren | `InteractDistance` (300 cm) | *Character › Interact* |
| kein Hinweis auf dem Bildschirm | `bShowInteractHint` aus | *Character › Interact* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Crew.List` | Untergrund, Blick, Eingaben ins Output Log |
| `bcs.Crew.Interact` | E per Konsole |
| `bcs.Crew.PushPhysics <0\|1>` | Schubsen im Spiel umschalten, zum Vergleich |
| `bcs.Crew.Collision` | Meshes rund um die Figur: *solid* oder *passable* |
| `bcs.Crew.OnlyTagged <0\|1>` | Filter im Spiel umschalten, zum Vergleich |
| `bcs.Crew.Input` / `.CreateInput` | aktive Gruppen / Assets anlegen |
| `bcs.Crew.Debug 1` | Feste Meshes in der Nähe (grün), Blickstrahl, Untergrund und dessen Geschwindigkeit, Zustand der Eingaben |

Pro Instanz `bDrawDebug`, aus Blueprints `LogCrew()` und `LogCollision()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Kollision](details/kollision.md) | Tag setzen, Kollisionsmesh fürs Schiff, was von selbst fest ist |
| [Setup im ShipTest](details/setup-shiptest.md) | Blueprint, GameMode, Player Start, erster Rundgang |

<details>
<summary>💡 Ideen für später</summary>

- Server-RPC für die Interaktion.

</details>
