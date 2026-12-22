# 🧭 Navigation

> Kurs, Wegpunkte, Autopilot-Schalter und Kollisionswarnung. Bewegt selbst nichts, sondern liefert die Information für Antrieb, KI oder Anzeige.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `nav` | Actor Component | `NavigationComponent` | `Navigation` | 🟢 | – |

🟢 Auf dem Server berechnet und repliziert. `SetAutopilot` vom Client braucht noch einen Server-RPC.

## Was es macht

- **Wegpunkte:** Liste, aktueller Punkt, schaltet bei Ankunft weiter.
- **Kurs:** 0 bis 360°.
- **Autopilot:** ein Schalter mit Event, den ein Antrieb oder eine KI liest.
- **Kollisionswarnung:** Strahl nach vorn, Warnung unter `WarnDistance`.

## So funktioniert es

```mermaid
flowchart LR
    T((Tick)) --> D[Abstand zum<br/>Wegpunkt]
    D --> A{"< AcceptRadius?"}
    A -- ja --> N[AdvanceWaypoint]
    T --> C[CheckCollisionAhead]
    D & N & C --> O[(Data:<br/>Heading, Distance,<br/>Warnung)]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef out fill:#2563eb,stroke:#1e40af,color:#ffffff
    class D,A,N,C s
    class O out
```

## Kompatible Presets

```mermaid
flowchart LR
    me((🧭 Navigation))
    me -. "Heading, Distance,<br/>Autopilot" .-> drv[🚀 Antrieb]
    me -- Werte --> ui[🪟 Werteliste, 📟 Anzeige]
    pow[⚡ Energie] -. PowerDraw .-> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class ui partner
    class drv,pow optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🚀 Antrieb](../drive/README.md) | Autopilot liest Kurs, Abstand und Warnung | *Werte lesen von …* im Antrieb, siehe [Autopilot mit Antrieb](details/autopilot-mit-antrieb.md) |
| [🪟 Terminal-Inhalt](../terminal_content/README.md), [📟 Anzeige](../display/README.md) | zeigen Kurs, Wegpunkt, Warnung | `Rows` bzw. Quelle in der App |
| [⚡ Energie](../power/README.md) | Last über die Systembasis | `PowerDraw` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Wegpunkte** `n_way` | ✓ | `Waypoints`, `AcceptRadius`, `AdvanceWaypoint`, `GetDistanceToWaypoint`, Ausgaben `CurrentWaypoint`, `DistanceToWaypoint`. Mit einem [Weltsystem](../world/README.md) wandern gemerkte Orte am Weltrand mit (`IBcsWorldShift`) |
| **Kurs** `n_head` | ✓ | `GetHeading`, Ausgabe `Heading` |
| **Autopilot** `n_auto` | | `bAutopilot`, `SetAutopilot`, Event `OnAutopilotChanged` |
| **Kollisionswarnung** `n_warn` | | `WarnDistance`, `CheckCollisionAhead`, Ausgabe `bCollisionWarning` |
| **Debug und Konsolenbefehle** `n_debug` | ✓ | Wegpunkte, Strahl, Kurs im Viewport. `LogNavigation` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Route festlegen | `Waypoints` | *Navigation* |
| früher als angekommen gelten | `AcceptRadius` (500 cm) | *Navigation* |
| früher warnen | `WarnDistance` (3000 cm) | *Navigation* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Navigation.List [Filter]` | Wegpunkte, aktueller, Abstand, Kurs, Autopilot, Warnung |
| `bcs.Navigation.Next [Filter]` | nächster Wegpunkt |
| `bcs.Navigation.Add <X> <Y> <Z> [Filter]` | Wegpunkt in Weltkoordinaten (cm) anhängen |
| `bcs.Navigation.Clear [Filter]` | alle Wegpunkte löschen |
| `bcs.Navigation.Autopilot <0\|1> [Filter]` | Autopilot schalten |
| `bcs.Navigation.State <Offline\|Online\|Damaged> [Filter]` | Zustand setzen |
| `bcs.Navigation.Debug 1` | Wegpunkte (aktueller grün), Linien, Kollisionsstrahl (rot bei Warnung), Kurs |

Pro Instanz `bDrawDebug`, aus Blueprints `LogNavigation()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Autopilot mit Antrieb](details/autopilot-mit-antrieb.md) | Ablauf pro Tick und wie ein Antrieb die Werte nutzt |

<details>
<summary>💡 Ideen für später</summary>

- Wegpunkte als Actors im Level, Routen mit Schleifen oder Hin und zurück.
- Ankunftszeit aus der Geschwindigkeit, mehrere Strahlen mit Ausweichrichtung.
- Sprungpunkte, Sektoren, Kompass- und Horizontdaten.

</details>
