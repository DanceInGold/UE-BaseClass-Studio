# Preset: Radar

Erfasst Objekte in der Umgebung und gibt Kontaktdaten aus, die Anzeigen, Waffen oder eine KI lesen.

- **Standard-Grundtyp:** Scene Component (hat eine Position, z. B. am Radar-Mast)
- **Empfohlene Bausteine:** Ziele mit Tag finden
- **Multiplayer:** 🟢 ja. Suche läuft auf dem Server, `FRadarData` wird repliziert. Der Sweep-Winkel ist rein optisch und läuft auf jedem Rechner selbst.
- **Typische Leser:** Radar-Display (Anzeige), Geschütz (Entscheidung „zielen?“), Navigation (Kollisionsvermeidung)

## Funktionen

| Baustein | Std. | Benötigt | Properties | Funktionen | Ausgaben |
|---|---|---|---|---|---|
| **Kontakte erfassen** `r_contacts` | ✓ | Ziele finden | | `GetNearestDistance` | `ContactCount`, `NearestDistance` |
| **Freund-Feind-Kennung** `r_iff` | | Ziele finden | `FriendlyTag` | `CountHostiles` | `HostileCount` |
| **Sweep-Winkel** `r_sweep` | | | `SweepSpeed` (°/s), `SweepAngle` | im Tick | `SweepAngle` |
| **Störbarkeit** `r_jam` | | | `JammingResistance` (0 bis 1), `bJammed` | `ApplyJamming` | `bJammed`. Gestört meldet `ContactCount` 0 |

## Datenfluss

```mermaid
flowchart LR
    W((Welt: Actors mit Tag)) --> F[Ziele finden]
    F --> C[Kontakte erfassen]
    F --> I[Freund-Feind-Kennung]
    J[Störbarkeit] -. "bJammed → 0 Kontakte" .-> C
    C --> D[(FRadarData)]
    I --> D
    S[Sweep-Winkel] --> D
    J --> D
    D --> E{{OnRadarDataChanged}}
    E --> Display[Radar-Display]
    E --> Turret[Geschütz]
```

## Ideen für später

- Kontaktliste als Array von Structs (Position, Geschwindigkeit, Klasse, Freund/Feind) statt nur Zähler.
- Erfassungskegel statt Kugel (Öffnungswinkel, Ausrichtung am Mast).
- Signatur der Ziele: große Schiffe früher sichtbar, Tarnung.
- Aktiv/Passiv-Modus: aktiv sieht weiter, wird aber selbst entdeckt.
- Verlauf: letzte bekannte Position eines verlorenen Kontakts.
- Sensor-Fusion mehrerer Radare auf einem Schiff.
- Reichweite abhängig von verfügbarer Energie.
