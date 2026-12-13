# 📦 Leer

> Startpunkt für Klassen, die in kein Thema passen: keine Themen-Funktionen, aber Systembasis und alle allgemeinen Bausteine.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `none` | Actor (frei wählbar) | `CustomActor` | `CustomActor` | 🟢 | – |

🟢 solange nur Systembasis und allgemeine Bausteine aktiv sind.

## Was es macht

- **Eigene Objekte:** z. B. eine Station, die Ziele findet und entscheidet.
- **Prototypen:** erst mit allgemeinen Bausteinen ausprobieren, dann ein eigenes Preset daraus machen.
- **Adapter:** Werte aus anderen Klassen lesen und weitergeben.

## So funktioniert es

```mermaid
flowchart LR
    A[📦 Leer<br/>Grundtyp wählen] --> B[+ Systembasis]
    B --> C[+ allgemeine Bausteine<br/>Ziele finden, Ausrichten,<br/>Werte lesen, Entscheidung,<br/>Kamera, Replikation]
    C --> D[+ Debug]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,B,C,D s
```

Alle Bausteine: [Systembasis und allgemeine Bausteine](../_gemeinsam/bausteine.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((📦 Leer))
    any[jede Klasse<br/>mit Ausgaben] -. "Werte lesen von …" .-> me
    me -. Data .-> disp[📟 Anzeige, 🪟 Werteliste]
    me -. "Kamera (cam)" .-> cam[🪟 Kamerasicht]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class any,disp,cam optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| jede Klasse | Werte lesen per *Werte lesen von …* | Quelle in der App |
| [📟 Anzeige](../display/README.md), [🪟 Terminal-Inhalt](../terminal_content/README.md) | zeigen die eigenen Ausgaben | Quelle bzw. `Rows` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Zustand und Event** `sys_state` | ✓ | `State`, `SetState`, `OnStateChanged` |
| **Debug-Anzeige und Konsolenbefehle** `debug` | ✓ | Name, Zustand, Leben im Viewport. `LogState` |
| alle weiteren | | [Systembasis und allgemeine Bausteine](../_gemeinsam/bausteine.md) |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| anderer Grundtyp | Grundtyp beim Anlegen | App |
| Funktionen dazu | allgemeine Bausteine an | App |
| Werte | je nach Baustein, z. B. `ScanRadius`, `TurnSpeed` | Details-Panel |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.CustomActor.List [Filter]` | Zustand, Energiebedarf, Leben, Modus, Ziele |
| `bcs.CustomActor.State <Offline\|Online\|Damaged> [Filter]` | Zustand setzen |
| `bcs.CustomActor.Damage <Menge> [Filter]` | Leben abziehen, negativ heilt (mit *Schaden*) |
| `bcs.CustomActor.Debug 1` | Name, Zustand, Leben, mit *Ziele finden* Radius und Ziellinie |

Aus Blueprints `LogState()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Beispiel Verteidigungsturm](details/beispiel-verteidigungsturm.md) | Station aus allgemeinen Bausteinen zusammenstecken |

<details>
<summary>💡 Ideen für später</summary>

- Weitere Startpunkte als eigene Presets: Interaktives Objekt, Pickup, Spawner, Trigger-Zone.

</details>
