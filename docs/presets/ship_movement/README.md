# 🚢 Schiffsbewegung

> Fährt und lenkt ein Schiff mit Maschine, Ruder und Krängung, mit Wasserphysik oder ohne.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `ship_movement` | Actor Component | `ShipMovementComponent` | `ShipMovement` | 🟡 | `InputCore`, `EnhancedInput`, `AssetRegistry` |

🟡 Rechnet auf jedem Rechner selbst, Befehle vom Client bräuchten Server-RPCs.

## Was es macht

- **Maschine:** fährt mit Hoch- und Herunterfahrzeit hoch, Fahrt aus Schub und Wasserwiderstand, Auslaufen.
- **Ruder:** dreht mit Grad pro Sekunde, Drehkreis und Drehträgheit wie bei einem echten Verdränger.
- **Krängung:** legt sich in die Kurve oder aus ihr heraus.
- **Zwei Modi:** mit Physik als Beschleunigung auf den simulierten Rumpf (verträgt sich mit Water-Plugin und Buoyancy), sonst kinematisch.
- **Steuerbar:** erfüllt `IBcsControllable`, ein [Terminal-Platz](../terminal_station/README.md) gibt ihm die Tasten.
- **Auch ohne Spieler:** erfüllt `IBcsShipControl`, die [Schiffs-KI](../ship_ai/README.md) gibt Maschine und Ruder vor.

## So funktioniert es

```mermaid
flowchart LR
    I["Tasten W/S, A/D<br/>oder SetThrottleOrder"] --> E["Maschine<br/>SpoolUp / SpoolDown"]
    E --> V["Fahrt<br/>Schub − Widerstand"]
    I --> R["Ruder<br/>RudderRate"]
    V & R --> Y["Drehrate<br/>Fahrt ÷ halber Drehkreis"]
    Y --> H["Krängung<br/>folgt Fliehkraft"]
    H --> M{MoveMode}
    M -- Physics --> P["Beschleunigung auf<br/>simulierten Rumpf"]
    M -- Kinematic --> K["Actor direkt bewegen"]
    H -.-> D[(Data:<br/>SpeedKnots, Heading,<br/>Rudder, Heel …)]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef out fill:#2563eb,stroke:#1e40af,color:#ffffff
    class I,E,R,V,Y,H,P,K s
    class D out
```

Standardwerte passen zu 150 m, 9500 t, 35 kn: 100 s bis 90 % Fahrt, Drehkreis 675 m, bis 6° Krängung. Formeln und Wasserlage: [Fahrmodell](details/fahrmodell.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((🚢 Schiffsbewegung))
    st[🪑 Terminal-Platz] -- Tasten --> me
    me -- "Kurs, Fahrt, Ruder, Krängung" --> helm[🪟 Terminal-Inhalt<br/>HELM, Lage, Werteliste]
    me <-- "Fahrt, Maschine, Ruder" --> mm[⚓ Hauptmenü]
    ai[🧠 Schiffs-KI] -- "Maschine, Ruder" --> me
    crew[🧍 Spielfigur] -. steht auf dem Deck .-> me
    dc[🛸 Drohnenkamera] -. am selben Schiff .-> me
    sink[🌊 Sinken] -. schaltet ab .-> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class st,helm,ai,mm partner
    class crew,dc,sink optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🪑 Terminal-Platz](../terminal_station/README.md) | gibt die Tasten weiter, solange jemand am Platz sitzt | `ControlFilter` am Platz |
| [🪟 Terminal-Inhalt](../terminal_content/README.md) | HELM und Lageanzeige lesen Kurs, Fahrt, Ruder, Krängung | nichts, Feldnamen unter *Helm › Erweitert* |
| [🧠 KI für Schiffe](../ship_ai/README.md) | fährt das Schiff ohne Spieler. Übernimmt ein Spieler, pausiert sie | beide am selben Actor |
| [⚓ Hauptmenü](../main_menu/README.md) | speichert Fahrt, Maschine und Ruder, lässt das Schiff im Menü fahren | nichts |
| [🧍 Spielfigur](../crew_character/README.md) | läuft ruhig auf dem fahrenden Deck | `bCameraFollowsDeckTilt` an der Figur |
| [🌊 Sinken](../sinking/README.md) | schaltet die Schiffsbewegung ab, wenn das Schiff untergeht | nichts nötig |
| [🚀 Antrieb](../drive/README.md) | Alternative ohne Wasserphysik, nicht zusammen nutzen | – |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Fahrphysik** `sm_core` | ✓ | Maschine, Ruder, Widerstand, Krängung, beide Modi, `IBcsShipControl` für die KI. `SetThrottleOrder`, `SetRudderOrder`, `CenterRudder`, `AllStop`, `SetSpeedKnots`, `GetSaveState`, `RestoreSaveState` |
| **Wasserlage beruhigen** `sm_stabilize` | ✓ | Nur mit Physik: dämpft Auf und Ab, Rollen, Stampfen, ohne die Fahrt zu bremsen |
| **Steuerung** `sm_input` | ✓ | Gruppe *Ship* (Priorität 1): W/S Fahrhebel, A/D Ruder, R mittschiffs, X Alle Maschinen stopp. `IBcsControllable` |
| **Debug und Konsolenbefehle** `sm_debug` | ✓ | Anzeige über dem Schiff, Fahrtpfeil, Ruderlinie, Drehkreis. `LogShipMovement` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Höchstfahrt ändern | `MaxSpeedKnots` (35) | *Ship › Engine* |
| träger oder flotter anfahren | `AccelerationTime` (100 s), `EngineSpoolUpTime` (20 s) | *Ship › Engine* |
| schneller auslaufen | `CoastDrag` (*Ship › Hull*), `EngineSpoolDownTime` (10 s) | *Ship › Engine* |
| rückwärts schwächer | `ReverseThrustRatio` (0,2) | *Ship › Engine* |
| engere Kurven | `TurningCircleDiameter` (675 m) | *Ship › Rudder* |
| Bug reagiert direkter | `YawResponseTime` (6 s) | *Ship › Rudder* |
| Ruder schneller, mehr Ausschlag | `RudderRate` (5 °/s), `MaxRudderAngle` (35°) | *Ship › Rudder* |
| Ruder federt beim Loslassen zurück | `RudderInputMode` = Hold | *Ship › Rudder* |
| mehr oder andere Schräglage | `MaxHeelAngle` (6°), `HeelDirection`, `HeelStrength` | *Ship › Heel* |
| ohne Wasser testen | `MoveMode` = Kinematic (Auto wählt selbst) | *Ship › Hull* |
| weniger Schaukeln | `HeaveDamping`, `RollDamping`, `PitchDamping` | *Ship › Water* |
| andere Tasten | Mapping Context `IMC_ShipMovement_Ship` | Content Browser |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.ShipMovement.List [Filter]` | alle Werte ins Output Log |
| `bcs.ShipMovement.Throttle <-1..1>` | Fahrhebel befehlen |
| `bcs.ShipMovement.Rudder <Grad>` | Ruder, negativ = backbord |
| `bcs.ShipMovement.Speed <kn>` | Fahrt sofort setzen, zum Testen von Kurven |
| `bcs.ShipMovement.Stop` | Alle Maschinen stopp, Ruder mittschiffs |
| `bcs.ShipMovement.Stabilize <0\|1>` | Wasserlage beruhigen aus oder an |
| `bcs.ShipMovement.Damping [AufAb Rollen Stampfen [MaxAufAb]]` | Dämpfung zeigen oder im Spiel setzen |
| `bcs.ShipMovement.Control` | Schiffstasten direkt, ohne Platz |
| `bcs.ShipMovement.Input` / `.CreateInput` | aktive Input-Gruppen / Assets anlegen |
| `bcs.ShipMovement.Enable <0\|1\|toggle>` | Komponente aus oder an |
| `bcs.ShipMovement.Debug 1` | Fahrt, Hebel, Ruder, Krängung, Kurs, Modus über dem Schiff, Pfeil und Drehkreis |

Pro Instanz `bDrawDebug`, aus Blueprints `LogShipMovement()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Setup im ShipTest](details/setup-shiptest.md) | Komponente einbauen, Level ohne und mit Wasser, Pontoons, Fehlersuche |
| [Fahrmodell und Wasserlage](details/fahrmodell.md) | Formeln, alle Regler, Fahrgefühl einstellen, Wippen beruhigen |

<details>
<summary>💡 Ideen für später</summary>

- Server-RPCs für die Steuerung, replizierte Bewegung.
- Mehrere Plätze mit eigenen Aufgaben über `ControlFilter`.

</details>
