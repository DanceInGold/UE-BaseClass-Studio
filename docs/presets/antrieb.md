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

## Ideen für später

- Mehrere Achsen (vorwärts, seitlich, vertikal) für Raumschiffe.
- Rückwärtsschub mit eigener Maximalgeschwindigkeit.
- Wärmeentwicklung und Abhängigkeit von Energie statt Treibstoff.
- Trägheit und Masse aus Frachtraum lesen (Werte lesen von `UCargoHoldComponent`).
- Triebwerks-VFX und Sound als Blueprint-Events mit Schubstärke.
- Ausfall einzelner Triebwerke (Schaden reduziert MaxSpeed).
