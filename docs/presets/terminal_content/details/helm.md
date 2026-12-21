# 🪟 Terminal-Inhalt · HELM

← [Terminal-Inhalt](../README.md) · [Setup im ShipTest](../../terminal/details/setup-shiptest.md)

Baustein `tc_helm`. Der Steuerstand für das Schiff. Liest die Ausgaben der [Schiffsbewegung](../../ship_movement/README.md) und der [Drohnenkamera](../../drone_camera/README.md). Ohne Schiffsbewegung nimmt er Kurs, Krängung und Fahrt aus Lage und Geschwindigkeit des Actors.

```text
┌──────────────────────── Kompassband ────────────────────────┐
│  330    W    300 ... 030    N    030 ...      ▲ Kurs         │
├────────────────────┬──────────────────────┬─────────────────┤
│                    │  Krängung (Heck-     │  THR      KN    │
│   Kompassrose      │  ansicht, Rumpf      │   █        █    │
│   mit Kurs und     │  kippt, Skala oben)  │   █ ─ Befehl █  │
│   Drehrate         ├──────────────────────┤   █        █    │
│                    │  Ruderlage P ◄─► S   │  +60 %   12.4   │
├────────────────────┴──────────────────────┴─────────────────┤
│ SPD 12.4 kn   HDG 042   ROT +1.2   │ RUD +10   HEEL -3.1 ... │
│ THR +60 %     DRONE Orbit           │ SYS 5/5 online  100 %  │
└──────────────────────────────────────────────────────────────┘
```

**Cyan** = Ist-Werte, **orange** = befohlene Werte (Ruder, Fahrhebel) und Drehrate.

## Teile

| Teil | Bereich im Layout | Zeigt | Einstellung |
|---|---|---|---|
| Kompassband | `HelmTape` | `TapeSpan` Grad um den Kurs, Striche alle 5°, Beschriftung alle 30° | `TapeSpan` (90°) |
| Kompassrose | `HelmRose` | Kurs, oranger Bogen = wohin der Bug in 10 s zeigt | `bRoseHeadingUp` (an) |
| Krängung | `HelmHeel` | Querschnitt von hinten, Wasserlinie waagerecht | `HeelScale`, `bInvertHeel` (*Erweitert*) |
| Ruderlage | `HelmRudder` | Zeiger Ist, orange Marke befohlen, Steuerbord rechts | Skala aus `MaxRudderAngle` |
| Fahrhebel und Fahrt | `HelmThrottle` | Hebel voll zurück bis voll voraus, Fahrt bis `MaxSpeedKnots` | – |
| Textblock | `HelmInfo` | Fahrt, Kurs, Drehrate, Ruder, Krängung, Hebel, Drohne, Systeme. `SYS` in `WarningColor`, wenn etwas offline oder zerstört ist | – |

Jedes Teil lässt sich unter *Helm › Parts* abschalten (`bShowTape`, `bShowRose`, `bShowHeel`, `bShowRudder`, `bShowThrottle`, `bShowInfo`). `bDrawHelm` aus zeichnet gar nichts und überlässt alles dem Blueprint (`GetHelmState`, `GetHelmLines`).

## Eigene Aufteilung

Ohne Layout gilt die Standardaufteilung oben. Im Widget-Blueprint leere Elemente (z. B. *Border*) mit den Namen aus der Tabelle anlegen, dann wird das Teil genau dort gezeichnet. Texte gehen genauso: `SpeedText`, `HeadingText`, `TurnRateText`, `RudderText`, `HeelText`, `ThrottleText`, `DroneText`, `HelmStatusText`.

## Drohne

`ToggleDrone` startet oder holt die Drohne für den Spieler, dem das Widget gehört, `SwitchDroneMode` wechselt Orbit und Freiflug. Gedacht für Knöpfe im Widget-Blueprint. Auf einem Bildschirm ohne Besitzer nimmt der Steuerstand den ersten lokalen Spieler.

## Gelesene Werte

| Wert | Quelle | Feldname ändern |
|---|---|---|
| `Heading`, `SpeedKnots`, `MaxSpeedKnots`, `TurnRate` | Schiffsbewegung | `HeadingField`, `SpeedField`, `MaxSpeedField`, `TurnRateField` |
| `Throttle`, `OrderedThrottle` | Schiffsbewegung | `ThrottleField`, `OrderedThrottleField` |
| `Rudder`, `OrderedRudder`, `MaxRudderAngle` | Schiffsbewegung | `RudderField`, `OrderedRudderField`, `MaxRudderField` |
| `Heel` | Schiffsbewegung | `HeelField` |
| `DroneState` | Drohnenkamera | `DroneStateField` |
| `bOnline`, `HealthRatio`, `bDead` | alle Systeme | `OnlineField`, `HealthField`, `DeadField` |

Die Feldnamen stehen unter *Helm › Erweitert*, falls eine eigene Komponente die Werte anders nennt.

## Texte

Beschriftungen unter *Helm › Texts*: `SpeedLabel` (*SPD*), `HeadingLabel`, `TurnRateLabel`, `RudderLabel`, `HeelLabel`, `ThrottleLabel`, `DroneLabel`, `SystemsLabel`, Einheiten `SpeedUnit` (*kn*), `DegreeUnit`, `TurnRateUnit`, Wörter `MaxWord`, `OrderWord`, `OnlineWord`, `HealthWord`, `DestroyedWord`, `NoValueText`, Himmelsrichtungen `NorthText` … `WestText`, Ruderseiten `StarboardText`, `PortText`.

## Testen

```text
bcs.TerminalHelm.List           alle Zeilen und welche Werte gefunden wurden (heading 1, speed 1, …)
bcs.TerminalHelm.Debug 1        Kurs, Fahrt, Ruder, Krängung pro sichtbarem Steuerstand
bcs.TerminalHelm.Drone mode     Drohne Orbit / frei
bcs.ShipMovement.Rudder 20      der Steuerstand muss dasselbe zeigen wie bcs.ShipMovement.Debug 1
```
