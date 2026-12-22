# 🌍 Weltsystem · Ozean und Buoyancy

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Baustein `ws_ocean`. Ein Water Body Ocean für die ganze Erde ist nicht möglich. Das Weltsystem hält darum einen normal großen Ozean unter dem Schiff.

> ⚠️ Noch nicht in Unreal getestet. Bitte zuerst mit den Schritten unten prüfen.

## Einrichten

| Actor | Einstellung | Wert | Warum |
|---|---|---|---|
| **Water Zone** | *Zone Extent* | etwa 4.000.000 × 4.000.000 cm | 20 km Wasser in jede Richtung |
| **Water Zone** | *Local Tessellation* | an | feines Wasser nur um die Kamera, sonst zu teuer |
| **Water Body Ocean** | Spline | innerhalb der Water Zone, um deren Mitte | wandert mit |
| **Water Body Ocean** | Höhe | 0 | sonst `SeaLevel` am Weltsystem gleich setzen |
| **Schiff** | Buoyancy Component wie bisher | – | findet das Wasser über den Ozean |

Der Ozean wandert in Schritten von `OceanStep` (978.400 cm, knapp 10 km). Das hält ihn ruhig und baut ihn selten neu. Steht er auf *Static*, stellt ihn das Weltsystem beim Start auf *Movable*.

## Testen

| Schritt | Erwartung |
|---|---|
| `bcs.WorldSystem.List` | nennt die gefundenen Wasser-Actors |
| `bcs.WorldSystem.Goto 54.0 8.2` | Wasser ist sofort da, das Schiff schwimmt auf |
| 10 km geradeaus | beim Versatz des Ozeans kein Ruck und kein Loch im Wasser |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Schiff fällt nach `Goto` durch das Wasser | Ozean zu klein oder nicht gefunden. `OceanClasses` prüfen |
| kurzer Ruck alle paar Kilometer | `OceanStep` vergrößern, aber kleiner als die Hälfte der Water Zone lassen |
| Ozean bleibt stehen | `bcs.WorldSystem.List` zeigt *ocean actors 0*: eigene Klasse in `OceanClasses` eintragen |
| Kamerasicht im Terminal zeigt kein oder falsches Wasser | bekannter Fehler im Water-Plugin mit *Local Tessellation* und Scene Captures ([Forum](https://forums.unrealengine.com/t/waterzone/2719663)) |
| du willst den Ozean selbst verwalten | `bFollowWithOcean` aus |
