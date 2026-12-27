# 🚢 Schiffsbewegung · Setup im ShipTest

← [Schiffsbewegung](../README.md) · [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md)

**Voraussetzung:** Schritte 1 bis 3 im [Beispielprojekt](../../_gemeinsam/beispielprojekt-shiptest.md): Klassen gebaut, Input-Assets da, `BP_Ship` mit Meshes.

## 1. Komponente einbauen

`BP_Ship` öffnen, *Add* > `ShipMovementComponent`. Die Standardwerte passen schon zu 150 m, 9500 t, 35 kn. Alle Regler: [Fahrmodell](fahrmodell.md#alle-regler).

## 2. Level: erst ohne, dann mit Wasser

Fang **ohne Wasser** an. So siehst du zuerst, ob Steuerung, Platz und Kamera stimmen.

| | Ohne Wasser (kinematisch) | Mit Wasser (Physik) |
|---|---|---|
| **Level** | *File > New Level > Basic*, Boden auf Scale 2000 × 2000 × 1 | *Water Body Ocean* oder *Lake* aus *Place Actors > Water*, groß genug |
| **`BP_Ship` ins Level** | knapp über den Boden, Z etwa 450 | ins Wasser |
| **Rumpf `Hull`** | *Simulate Physics* **aus** | *Simulate Physics* **an**, *Linear Damping* 0,1, *Angular Damping* 0,5 |
| **Zusätzlich** | – | *Add* > **Buoyancy** (siehe unten) |
| **`MoveMode`** | Auto (wird Kinematic) | Auto oder Physics |

### Buoyancy einstellen

- **Pontoons:** 6 bis 10 entlang des Rumpfs, links und rechts, **auf Höhe der Wasserlinie**. *Radius* 400 bis 600. Sinkt das Schiff: Radius oder Anzahl hoch. Liegt es zu hoch: runter.
- **Apply Drag Forces In Water: aus.** Fahrt und Widerstand rechnet die Schiffsbewegung, beides zusammen macht das Schiff matschig.
- `bApplyMassToBody` bleibt aus, außer die Pontoons sind auf `MassTons` abgestimmt.

> Pontoon-Werte sind Startwerte. Mit `bcs.ShipMovement.Debug 1` siehst du, ob die Komponente im Modus *Physics* läuft. Wippt das Schiff: [Wasserlage beruhigen](fahrmodell.md#wasserlage-beruhigen).

## 3. Testen

Ohne Platz geht es sofort per Konsole. Mit Platz: [Terminal-Platz › Setup](../../terminal_station/details/setup-shiptest.md).

| Schritt | Erwartung |
|---|---|
| `bcs.ShipMovement.Debug 1` | Anzeige über dem Schiff: Fahrt, Hebel, Ruder, Krängung, Kurs, Modus |
| `bcs.ShipMovement.Throttle 1` | Hebel springt auf voll, Maschine folgt in ~20 s, Fahrt steigt langsam |
| `bcs.ShipMovement.Rudder 20` | Ruder dreht mit 5 °/s, Bug folgt träge, Schiff legt sich in die Kurve |
| `bcs.ShipMovement.Speed 20` | sofort 20 kn, gut für Kurventests |
| `bcs.ShipMovement.Stop` | Maschine stoppt, Schiff läuft aus |
| `bcs.ShipMovement.Enable 0` | keine Steuerung mehr: mit Wasser treibt es, ohne bleibt es stehen |
| `bcs.ShipMovement.Control` | Tasten W/S, A/D, R, X direkt, ohne Platz |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Schiff fährt seitwärts oder rückwärts | Rumpf zeigt nicht nach +X. Meshes im Blueprint drehen, nicht den Actor im Level |
| Warnung *Move Mode is Physics, but the root component does not simulate physics* | *Simulate Physics* am Rumpf an, oder `MoveMode` Auto |
| Mit Wasser kaum Fahrt | *Apply Drag Forces In Water* aus, *Linear Damping* am Rumpf kleiner |
| Unter 30 Bildern pro Sekunde zu langsam, Bewegung ruckelt | *Project Settings › Physics › Framerate › Substepping* an, sonst kürzt Unreal den Physikschritt |
| Fahrt bricht nach einem Ruckler ein, Figur steht an Deck | Die Figur hält den Rumpf auf: [Spielfigur](../../crew_character/README.md) neu erzeugen. Eigene Figur: Kapsel auf *Collision Enabled* = *Query Only* |
| Mit Wasser sinkt es | Pontoons zu klein oder zu wenige |
| Mit Wasser wippt oder springt es | [Wasserlage beruhigen](fahrmodell.md#wasserlage-beruhigen). Nicht *Linear Damping* hoch, das bremst auch die Fahrt |
| Am Platz bewegt sich nichts | `ControlFilter` am Platz passt nicht. `bcs.ShipMovement.List` zeigt, ob gesteuert wird |
| Build-Fehler zu `EnhancedInput` oder `FAssetRegistryModule` | Module in der `.Build.cs` fehlen |
