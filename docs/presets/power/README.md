# ⚡ Energie

> Energiekern, der Leistung bereitstellt, die Last der Verbraucher zählt und bei Überlast abschaltet.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `power` | Actor Component | `PowerCoreComponent` | `PowerCore` | 🟢 | – |

🟢 Läuft komplett auf dem Server, Leistung und Last werden repliziert.

## Was es macht

- **Leistung:** `MaxOutput` in kW, `AvailablePower` für Anzeigen.
- **Last:** Verbraucher melden sich mit `RegisterLoad` an und ab.
- **Überlast:** über `MaxOutput × OverloadFactor` geht der Kern offline.
- **Wofür:** ein einfaches Energienetz an Bord, zusammen mit `PowerDraw` der Systembasis.

## So funktioniert es

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Normal
    Normal --> Überlast: CurrentLoad > MaxOutput × OverloadFactor
    Überlast --> Offline: OnOverload
    Offline --> Normal: Last runter, SetState(Online)
```

Mehr zum Netz mit mehreren Verbrauchern: [Energienetz](details/energienetz.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((⚡ Energie))
    det[📡 Erfassungssystem] -- RegisterLoad --> me
    tur[🗼 Turmsystem] -- RegisterLoad --> me
    drv[🚀 Antrieb] -- RegisterLoad --> me
    nav[🧭 Navigation] -- RegisterLoad --> me
    me -. "AvailablePower,<br/>CurrentLoad" .-> ui[🪟 Werteliste, 📟 Anzeige]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class det,tur,drv,nav partner
    class ui optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| alle mit Systembasis *Energiebedarf* ([Bausteine](../_gemeinsam/bausteine.md#systembasis)) | melden ihre Last per `RegisterLoad(Delta)` | `PowerDraw`, `PowerPriority` am System |
| [🪟 Terminal-Inhalt](../terminal_content/README.md), [📟 Anzeige](../display/README.md) | zeigen Leistung und Last | `Rows` bzw. Quelle in der App |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Leistung** `p_out` | ✓ | `MaxOutput`, `GetAvailablePower`, Ausgabe `AvailablePower` |
| **Verbraucher-Last** `p_load` | ✓ | `CurrentLoad`, `RegisterLoad` (positiv an, negativ ab) |
| **Überlast-Abschaltung** `p_over` | | `OverloadFactor`, Prüfung im Tick, Event `OnOverload` |
| **Debug und Konsolenbefehle** `p_debug` | ✓ | Leistung, Rest, Last über dem Besitzer. `LogPower` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| mehr Leistung | `MaxOutput` (500 kW) | *Power* |
| später abschalten | `OverloadFactor` (1,1) | *Power* |
| Verbrauch eines Systems | `PowerDraw` am System (25 kW) | *System* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.PowerCore.List [Filter]` | Zustand, Leistung, verfügbar, Last, Grenze |
| `bcs.PowerCore.Load <Delta> [Filter]` | Last in kW erhöhen, negativ senken |
| `bcs.PowerCore.ResetLoad [Filter]` | Last auf 0 |
| `bcs.PowerCore.State <Offline\|Online\|Damaged> [Filter]` | Zustand setzen, z. B. nach Überlast wieder `Online` |
| `bcs.PowerCore.Debug 1` | Leistung, Rest und Last über dem Besitzer, rot wenn nichts mehr frei ist |

Pro Instanz `bDrawDebug`, aus Blueprints `LogPower()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Energienetz](details/energienetz.md) | Beispielnetz mit drei Verbrauchern, Überlast im Spiel testen |

<details>
<summary>💡 Ideen für später</summary>

- Verteilung nach `PowerPriority` bei Engpass.
- Batterie oder Puffer, mehrere Kerne mit Umschalten bei Ausfall.
- Umverteilung durch den Spieler, Wärme als Nebenprodukt.

</details>
