# 🛸 Drohnenkamera · Setup im ShipTest

← [Drohnenkamera](../README.md) · [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md)

**Voraussetzung:** `BP_Ship` aus dem [Beispielprojekt](../../_gemeinsam/beispielprojekt-shiptest.md).

## 1. Startpunkt

1. *Add* > `DroneCameraComponent`, in `DroneStart` umbenennen.
2. Hinten auf das Deck setzen, etwa 2 m über dem Deck. **Hier startet die Drohne.**
3. Für den Anfang die Standardwerte lassen: 3 s Startflug, Orbit 120 m, Zoom 30 bis 400 m, freier Bereich 400 × 200 × 120 m, V bis 500 m vom Schiff.

## 2. Tasten

| Taste | Wo | Wirkung |
|---|---|---|
| V | überall | starten oder zurückholen |
| Maus / Mausrad | Orbit | um das Schiff drehen / zoomen |
| Tab | Drohne | Orbit oder frei |
| W A S D, Leertaste, Strg, Shift | frei | fliegen, hoch, runter, schneller |

## 3. Testen

| Schritt | Erwartung |
|---|---|
| **V** | Drohne startet am `DroneStart`, steigt auf, fliegt nach hinten, dann Orbit |
| Maus, Mausrad | drehen um das Schiff, weich zoomen |
| **Tab** | freier Flug ohne Sprung. An der Grenze des Bereichs hält sie an |
| **Tab**, dann **V** | zurück in den Orbit, dann zurück in die Figur |
| an HELM sitzen, **V** | Drohne fliegt, W/S steuert weiter das Schiff |
| `bcs.DroneCamera.Debug 1` | Startpunkt, Orbit-Kreis, Bereich als Kasten |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| V startet nicht | weiter als `ActivationRange` vom Schiff weg, oder abgeschaltet. `bcs.DroneCamera.List` |
| Drohne fliegt durch das Schiff | im Orbit hält sie nur `MinHeightAboveShip`, Kollision prüft sie nicht. `MinDistance` größer |
| WASD bewegt im freien Flug die Figur | Input-Assets fehlen oder Priorität geändert. `bcs.DroneCamera.Input` |
| Bild zittert | siehe [unten](#bild-zittert) |

## Bild zittert

**Nur beim Start, weit weg vom Ursprung** (z. B. nahe Hawaii)? Dann ist die Klasse ein alter Stand: Die Flugkurve verlor dort Rechengenauigkeit und sprang um rund 2 m je Bild. Klasse neu erzeugen und bauen.

**Sonst zuerst** *Project Settings › Physics › Framerate › Substepping* an. Unreal kürzt sonst unter 30 Bildern pro Sekunde den Physikschritt: Das Schiff fährt zu langsam, das Meer zieht ruckelnd vorbei.

Danach Drohne starten, Maus loslassen, `bcs.DroneCamera.Shake` eingeben. Nach 5 s steht das Ergebnis im Output Log als Abweichung je Bild, hoch heißt grob über 1 cm oder über 0,02°.

| Im Log | Bedeutung | Abhilfe |
|---|---|---|
| `only moves at … percent of real time` | Bilder sind länger als der Physikschritt | *Substepping* an |
| `camera seen from the ship`: `yaw` hoch | die Drohne dreht nicht ruhig mit dem Schiff | `FollowSmoothing` ändern |
| `ship`: `height` hoch | der Schiffskörper selbst zittert | Dämpfung unter *Ship › Water*, Pontons der Buoyancy prüfen |
| `camera`: `height` hoch | die Drohne macht die Wellen mit | `HeightSmoothing` größer |
| alles klein, `longest` weit über `average` | einzelne lange Bilder, kein Zittern | `stat unit` ansehen |
| `Tick Physics Async ON` und viele km vom Ursprung | das Water-Plugin rechnet die Wellen dort ungenau | *Project Settings › Physics › Tick Physics Async* aus |
