# 🌍 Weltsystem · Ozean und Buoyancy

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Baustein `ws_ocean`. Der ganze Aufbau des Levels Schritt für Schritt: [Einrichten](einrichten.md#3-level-aufsetzen).

Ein Water Body Ocean für die ganze Erde ist nicht möglich. Das Weltsystem hält darum einen normal großen Ozean unter dem Schiff.

> ⚠️ Noch nicht in Unreal getestet. Bitte zuerst mit den Schritten unten prüfen.

## Einrichten

| Actor | Einstellung | Wert | Warum |
|---|---|---|---|
| **Water Zone** | *Zone Extent* | etwa 4.000.000 × 4.000.000 cm | 20 km Wasser in jede Richtung |
| **Water Zone** | *Local Tessellation* | an | feines Wasser nur um die Kamera, sonst zu teuer |
| **Water Body Ocean** | *Affects Landscape* | aus | sonst verlangt er ein Landscape |
| **Water Body Ocean** | Knopf *Fill Water Zone With Ocean* | einmal drücken, nach jeder Änderung an *Zone Extent* wieder | Wasser füllt die ganze Zone |
| **Water Body Ocean** | *Collision Extents* | 2.000.000, 2.000.000, 10.000 cm | halbe Größe der Kollision. Außerhalb findet Buoyancy kein Wasser |
| **Water Body Ocean** | Spline | kleiner Ring in der Mitte | umrandet eine Insel ohne Wasser |
| **beide** | *Is Spatially Loaded* | aus | sonst entlädt World Partition das Wasser weit weg vom Start |
| **Water Body Ocean** | Höhe | 0 | sonst `SeaLevel` am Weltsystem gleich setzen |
| **Schiff** | Buoyancy Component wie bisher | – | findet das Wasser über den Ozean |

Der Ozean wandert in Schritten von `OceanStep` (978.400 cm, knapp 10 km). Das hält ihn ruhig und baut ihn selten neu. Steht er auf *Static*, stellt ihn das Weltsystem beim ersten Versatz auf *Movable*.

Unreal baut die Wasseroberfläche nur im Editor neu, wenn die Zone wandert. Das Weltsystem stößt den Neubau darum nach jedem Versatz selbst an.

## Himmel

Die *Sky Atmosphere* ist eine Kugel, die in der Standardeinstellung am Weltursprung hängt. 1000 km davon entfernt läge das Schiff rechnerisch 78 km über dem Boden, und der Himmel würde schwarz.

Das Weltsystem stellt sie darum beim Start auf *Planet Top at Component Transform* und nimmt sie in denselben Schritten wie den Ozean mit. Steht sie auf *Planet Center at Component Transform*, bleibt sie, wo sie ist. Ausschalten: `bFollowWithSky`.

Das *Sky Light* nimmt den Himmel von seinem eigenen Ort auf. Mit *Real Time Capture* wandert es darum mit, sonst fehlt weit weg vom Start das Himmelslicht: schwarze Schatten, Wasser ohne Spiegelung.

## Testen

| Schritt | Erwartung |
|---|---|
| `bcs.WorldSystem.List` | *ocean actors 2, sky 1, sky light 1* |
| `bcs.WorldSystem.Goto 36.0 -5.6` | Wasser ist sofort da, das Schiff schwimmt auf, Himmel, Schatten und Spiegelung im Wasser sehen aus wie am Start |
| 10 km geradeaus | beim Versatz des Ozeans kein Ruck und kein Loch im Wasser |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Wasser fehlt nach `Goto` | Weltsystem in der App aktualisieren und bauen. Meldet `bcs.WorldSystem.List` *SOME ARE UNLOADED*, *Is Spatially Loaded* ausschalten |
| Schiff fällt nach `Goto` durch das Wasser | *Collision Extents* zu klein, oder der Ozean wurde nicht gefunden: `OceanClasses` prüfen |
| Meldung, dass der Ozean ein Landscape braucht, oder nur der Spline ist zu sehen | *Affects Landscape* aus, dann *Fill Water Zone With Ocean* |
| Loch im Wasser | der Ring aus dem Spline. Kleiner ziehen |
| kurzer Ruck alle paar Kilometer | `OceanStep` vergrößern, aber kleiner als die Hälfte der Water Zone lassen |
| Gepacktes Spiel hängt manchmal im Ladebildschirm, wenn der Spielstand weit vom Startpunkt liegt | Weltsystem vor Version 7: Klasse in der App neu erzeugen. Bis dahin das Spiel mit `-nocrashreports` starten |
| Ozean bleibt stehen | `bcs.WorldSystem.List` zeigt *ocean actors 0*: eigene Klasse in `OceanClasses` eintragen |
| Kamerasicht im Terminal zeigt kein oder falsches Wasser | bekannter Fehler im Water-Plugin mit *Local Tessellation* und Scene Captures ([Forum](https://forums.unrealengine.com/t/waterzone/2719663)) |
| du willst den Ozean selbst verwalten | `bFollowWithOcean` aus |
