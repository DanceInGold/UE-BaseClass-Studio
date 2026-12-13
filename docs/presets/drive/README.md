# 🚀 Antrieb

> Einfacher Schub mit Treibstoff und Boost. Rechnet die Geschwindigkeit, bewegen tut eine Movement Component oder der Besitzer.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `drive` | Actor Component | `DriveComponent` | `Drive` | 🟡 | – |

🟡 Werte lassen sich replizieren, aber der Gashebel kommt vom Client und flüssige Bewegung braucht Vorhersage. Für Multiplayer mit einer Movement Component kombinieren.

## Was es macht

- **Schub:** Gashebel −1 bis 1, Geschwindigkeit folgt mit `Acceleration`.
- **Treibstoff:** Verbrauch nach Gashebel, leer = kein Schub.
- **Boost:** für kurze Zeit schneller.
- **Wofür:** Fahrzeuge ohne Wasserphysik, schnelle Prototypen. Für Schiffe besser die [Schiffsbewegung](../ship_movement/README.md).

## So funktioniert es

```mermaid
flowchart LR
    T[Throttle] --> M((×))
    MS[MaxSpeed] --> M
    B["Boost?<br/>× BoostMultiplier"] --> M
    F["Treibstoff?<br/>× 1 oder 0"] --> M
    O["online?<br/>× 1 oder 0"] --> M
    M --> TS[TargetSpeed] --> CS[CurrentSpeed<br/>mit Acceleration]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef out fill:#2563eb,stroke:#1e40af,color:#ffffff
    class T,MS,B,F,O,TS s
    class CS out
```

Faktoren gibt es nur, wenn der Baustein dazu aktiv ist.

## Kompatible Presets

```mermaid
flowchart LR
    me((🚀 Antrieb))
    nav[🧭 Navigation] -. "Kurs, Abstand,<br/>Autopilot" .-> me
    me -- "CurrentSpeed, FuelRatio" --> ui[🪟 Werteliste, 📟 Anzeige]
    me -. RegisterLoad .-> pow[⚡ Energie]
    me -. "nicht zusammen" .-x sm[🚢 Schiffsbewegung]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class ui partner
    class nav,pow,sm optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🧭 Navigation](../nav/README.md) | Autopilot über *Werte lesen von …* | [Autopilot mit Antrieb](../nav/details/autopilot-mit-antrieb.md) |
| [🪟 Terminal-Inhalt](../terminal_content/README.md), [📟 Anzeige](../display/README.md) | zeigen Fahrt und Treibstoff | `Rows` bzw. Quelle in der App |
| [⚡ Energie](../power/README.md) | Last über die Systembasis | `PowerDraw` |
| [🚢 Schiffsbewegung](../ship_movement/README.md) | Alternative für Wasserfahrzeuge, nicht beide zugleich | – |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Schub und Geschwindigkeit** `d_thrust` | ✓ | `MaxSpeed`, `Acceleration`, `Throttle`, `SetThrottle`, Ausgaben `CurrentSpeed`, `Throttle` |
| **Treibstoff** `d_fuel` | ✓ | `FuelCapacity`, `Fuel`, `BurnRate`, Ausgabe `FuelRatio` |
| **Boost** `d_boost` | | `BoostMultiplier`, `BoostDuration`, `StartBoost`, Ausgabe `bBoosting` |
| **Debug und Konsolenbefehle** `d_debug` | ✓ | Gashebel, Fahrt, Treibstoff über dem Besitzer. `LogDrive` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| schneller | `MaxSpeed` (2000 cm/s) | *Drive* |
| direkter ansprechen | `Acceleration` (600 cm/s²) | *Drive* |
| größere Reichweite | `FuelCapacity` (100), `BurnRate` (0,5/s) | *Drive* |
| stärkerer, längerer Boost | `BoostMultiplier` (1,8), `BoostDuration` (3 s) | *Drive* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Drive.List [Filter]` | Zustand, Energiebedarf, Gashebel, Fahrt, Treibstoff, Boost |
| `bcs.Drive.Throttle <-1..1> [Filter]` | Gashebel setzen |
| `bcs.Drive.Fuel <Menge> [Filter]` | Treibstoff setzen, `0` testet den leeren Tank |
| `bcs.Drive.Boost [Filter]` | Boost starten |
| `bcs.Drive.State <Offline\|Online\|Damaged> [Filter]` | Zustand setzen |
| `bcs.Drive.Debug 1` | Werte über dem Besitzer, Linie für die Fahrt (grün vor, orange zurück) |

Pro Instanz `bDrawDebug`, aus Blueprints `LogDrive()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Bewegen im Blueprint](details/bewegen.md) | wie aus `CurrentSpeed` Bewegung wird, ohne und mit Movement Component |

<details>
<summary>💡 Ideen für später</summary>

- Mehrere Achsen für Raumfahrzeuge, eigener Rückwärtsschub.
- Wärme und Energie statt Treibstoff, Masse aus dem Frachtraum.
- Triebwerks-Effekte als Events, Ausfall einzelner Triebwerke.

</details>
