# Preset: Energie

Ein Energiekern, der Leistung bereitstellt und an Verbraucher verteilt. Zusammen mit dem Systembaustein „Energiebedarf“ entsteht ein einfaches Energienetz.

- **Standard-Grundtyp:** Actor Component
- **Multiplayer:** 🟢 ja. Läuft komplett auf dem Server, Leistung und Last werden repliziert.
- **Typische Leser:** alle Systeme mit Energiebedarf, Cockpit-Anzeige

## Funktionen

| Baustein | Std. | Benötigt | Properties | Funktionen | Ausgaben |
|---|---|---|---|---|---|
| **Leistung** `p_out` | ✓ | | `MaxOutput` (kW) | `GetAvailablePower` | `AvailablePower` |
| **Verbraucher-Last** `p_load` | ✓ | | `CurrentLoad` | `RegisterConsumer`, `UnregisterConsumer` | `CurrentLoad` |
| **Überlast-Abschaltung** `p_over` | | Leistung, Last | `OverloadFactor` | Prüfung im Tick, setzt Zustand | |

## Energienetz

```mermaid
flowchart LR
    Core[Energiekern<br/>MaxOutput 500 kW] -->|AvailablePower| R[Erfassungssystem<br/>PowerDraw 25]
    Core --> W[Turmsystem<br/>PowerDraw 80]
    Core --> D[Antrieb<br/>PowerDraw 200]
    R -.->|RegisterConsumer| Core
    W -.->|RegisterConsumer| Core
    D -.->|RegisterConsumer| Core
```

```mermaid
stateDiagram-v2
    [*] --> Normal
    Normal --> Überlast: CurrentLoad > MaxOutput × OverloadFactor
    Überlast --> Abgeschaltet: Zustand Offline
    Abgeschaltet --> Normal: Last gesenkt, SetState(Online)
```

## Ideen für später

- Verteilung nach `PowerPriority`: bei Engpass bekommen niedrige Prioritäten zuerst nichts.
- Batterie oder Puffer mit Ladung und Entladung.
- Mehrere Energiekerne, Umschalten bei Ausfall.
- Energie-Umverteilung durch den Spieler (Schilde, Türme, Antrieb).
- Wärme als Nebenprodukt, Kühlung als eigenes System.
