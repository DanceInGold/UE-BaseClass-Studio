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
| **Debug und Konsolenbefehle** `p_debug` | ✓ | | `bDrawDebug` | `LogPower`, Konsolenbefehle `bcs.<Kurzname>.*` | |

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

## Debuggen und Testen zur Laufzeit

Mit `p_debug` (Standard an) lässt sich der Energiekern im laufenden Spiel über die Konsole prüfen. Bei `PowerCoreComponent` ist der Kurzname `PowerCore`. Der optionale Filter schränkt auf Besitzer ein, deren Name den Text enthält.

| Befehl | Wirkung |
|---|---|
| `bcs.PowerCore.List [Filter]` | schreibt den Zustand ins Output Log: Systemzustand, Leistung, verfügbare Leistung, Last, Überlastgrenze |
| `bcs.PowerCore.Load <Delta> [Filter]` | erhöht die Last in kW, negative Werte senken sie. Löst bei Überschreiten der Grenze die Überlast aus (mit *Verbraucher-Last*) |
| `bcs.PowerCore.ResetLoad [Filter]` | setzt die Last auf 0 (mit *Verbraucher-Last*) |
| `bcs.PowerCore.State <Offline\|Online\|Damaged> [Filter]` | setzt den Systemzustand, z. B. nach einer Überlast wieder `Online` (mit *Zustand und Event*) |
| `bcs.PowerCore.Debug 1` | zeigt für alle Leistung, Rest und Last über dem Besitzer, rot wenn nichts mehr verfügbar ist. `0` schaltet ab |

Pro Instanz gibt es die Anzeige über `bDrawDebug` und das Loggen aus Blueprints über `LogPower`. Nicht in Shipping-Builds.

## Ideen für später

- Verteilung nach `PowerPriority`: bei Engpass bekommen niedrige Prioritäten zuerst nichts.
- Batterie oder Puffer mit Ladung und Entladung.
- Mehrere Energiekerne, Umschalten bei Ausfall.
- Energie-Umverteilung durch den Spieler (Schilde, Türme, Antrieb).
- Wärme als Nebenprodukt, Kühlung als eigenes System.
