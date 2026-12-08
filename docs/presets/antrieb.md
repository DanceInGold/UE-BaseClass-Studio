# Preset: Antrieb

Schub, Geschwindigkeit, Treibstoff. Rechnet die Zielgeschwindigkeit aus. Die eigentliche Bewegung macht eine Movement Component oder `AddActorWorldOffset` im Besitzer.

- **Standard-Grundtyp:** Actor Component
- **Multiplayer:** 🟡 eingeschränkt. Geschwindigkeit und Treibstoff lassen sich replizieren, aber der Gashebel kommt vom Client (Server-RPC nötig), und flüssige Bewegung im Netz braucht Vorhersage. Für Multiplayer den Antrieb mit einer Movement Component kombinieren, die das übernimmt.
- **Typische Leser:** Cockpit (Geschwindigkeit, Treibstoff), Energie-System, Navigation (ETA)

## Funktionen

| Baustein | Std. | Properties | Funktionen | Ausgaben |
|---|---|---|---|---|
| **Schub und Geschwindigkeit** `d_thrust` | ✓ | `MaxSpeed`, `Acceleration`, `Throttle` (-1 bis 1), `CurrentSpeed` | `SetThrottle`, Geschwindigkeit folgt im Tick | `CurrentSpeed`, `Throttle` |
| **Treibstoff** `d_fuel` | ✓ | `FuelCapacity`, `Fuel`, `BurnRate` | Verbrauch abhängig vom Gashebel | `FuelRatio` |
| **Boost** `d_boost` | | `BoostMultiplier`, `BoostDuration`, `bBoosting` | `StartBoost` | `bBoosting` |
| **Debug und Konsolenbefehle** `d_debug` | ✓ | `bDrawDebug` | `LogDrive`, Konsolenbefehle `bcs.<Kurzname>.*` | ersetzt die allgemeine Debug-Anzeige. Nicht in Shipping-Builds |

## Zielgeschwindigkeit

```mermaid
flowchart LR
    T[Throttle] --> M((×))
    MS[MaxSpeed] --> M
    B["Boost aktiv?<br/>× BoostMultiplier"] --> M
    F["Treibstoff > 0?<br/>× 1 oder 0"] --> M
    O["IsOnline?<br/>× 1 oder 0"] --> M
    M --> TS[TargetSpeed]
    TS --> I["FInterpConstantTo<br/>mit Acceleration"] --> CS[CurrentSpeed]
```

Faktoren erscheinen nur, wenn der zugehörige Baustein aktiv ist.

## Debuggen und Testen zur Laufzeit

Mit `d_debug` (Standard an) lässt sich der Antrieb im laufenden Spiel über die Konsole prüfen. `<Kurzname>` ist der Klassenname ohne `Component`, bei `DriveComponent` also `Drive`. Der optionale Filter schränkt auf Besitzer ein, deren Name den Text enthält.

| Befehl | Wirkung |
|---|---|
| `bcs.Drive.List [Filter]` | schreibt den Zustand ins Output Log: Systemzustand, Energiebedarf, Gashebel, Geschwindigkeit, Treibstoff, Boost (je nachdem, welche Bausteine aktiv sind) |
| `bcs.Drive.Throttle <Wert> [Filter]` | setzt den Gashebel von -1 bis 1 (mit *Schub und Geschwindigkeit*) |
| `bcs.Drive.Fuel <Menge> [Filter]` | setzt den Treibstoff, begrenzt auf die Tankgröße. `0` testet den leeren Tank (mit *Treibstoff*) |
| `bcs.Drive.Boost [Filter]` | startet den Boost (mit *Boost*) |
| `bcs.Drive.State <Offline\|Online\|Damaged> [Filter]` | setzt den Systemzustand (mit *Zustand und Event*) |
| `bcs.Drive.Debug 1` | zeigt für alle Gashebel, Geschwindigkeit und Treibstoff über dem Besitzer und eine Linie für die Geschwindigkeit (grün vorwärts, orange rückwärts). `0` schaltet ab |

Pro Instanz gibt es die Anzeige über das Häkchen `bDrawDebug` im Details-Panel und das Loggen aus Blueprints über `LogDrive`. Befehle, CVar und Anzeige werden in Shipping-Builds nicht mitgebaut.

## Ideen für später

- Mehrere Achsen (vorwärts, seitlich, vertikal) für Raumschiffe.
- Rückwärtsschub mit eigener Maximalgeschwindigkeit.
- Wärmeentwicklung und Abhängigkeit von Energie statt Treibstoff.
- Trägheit und Masse aus Frachtraum lesen (Werte lesen von `UCargoHoldComponent`).
- Triebwerks-VFX und Sound als Blueprint-Events mit Schubstärke.
- Ausfall einzelner Triebwerke (Schaden reduziert MaxSpeed).
