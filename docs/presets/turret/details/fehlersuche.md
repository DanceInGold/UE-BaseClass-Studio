# 🗼 Turmsystem · Fehlersuche

← [Turmsystem](../README.md)

Erst `bcs.Turret.Sockets` und `bcs.Turret.Targets`, die zeigen die meisten Ursachen.

| Problem | Ursache und Abhilfe |
|---|---|
| Dropdown für Socket oder Teil leer | Meshes hängen nicht unter der `TurretComponent`. Darunter ziehen, Blueprint kompilieren |
| Log `is not attached below the turret component` | ein Eintrag nennt ein Mesh außerhalb. Unter die Komponente ziehen |
| `socket found 0` | Socket-Name falsch oder Empties nicht exportiert. Im Static-Mesh-Editor unter *Socket Manager* nachsehen |
| `pivot 0` bei einer Achse | kein Moving Part gewählt, oder das Teil ist die Root-Komponente. Unter eine andere Komponente hängen |
| dreht falsch herum oder um die falsche Achse | [`SocketAxes`](../../_gemeinsam/socket-achsen.md) passt nicht zum Export. `bcs.Turret.SocketAxes` und `bcs.Turret.Debug 1` (rot = vorn) prüfen, sonst *Axis* und *Forward* am Socket |
| Kamera schaut nach oben oder zur Seite | ebenfalls `SocketAxes` |
| Nickachse kippt ganz nach oben oder unten, während der Turm sich zu einem Ziel hinter ihm dreht | behoben ab `tu_core` v8: die Höhe wird über der Turmebene gerechnet, nicht in der Nickebene. Klasse neu erzeugen |
| Schiff ruckelt oder driftet, wenn der Turm dreht | Turmteile nicht physikneutral. `bcs.Turret.Physics` zeigt `can move the actor`, siehe [Physik](physik.md) |
| `bcs.Turret.Aim` lehnt ab | Actor nicht in der Liste des Erfassungssystems. `bcs.Turret.Targets` zeigt die erlaubten |
| löst nicht aus | `bcs.Turret.Fire` nennt den Grund: Rate, offline, Munition, Hitze, außer Reichweite, Sperrzone, nicht ausgerichtet |
| reagiert nicht auf ein erfasstes Ziel | weiter als `MaxRange`. `bcs.Turret.Range` zeigt Entfernung und *in range*, `bcs.Turret.Range 0` hebt die Grenze auf |
| Nickachse zeigt zu hoch, Geschosse fliegen zu weit | Projektil schneller als `GetLaunchSpeed()`, oder ohne Schwerkraft: `RangeElevation` auf *Direct*. Siehe [Reichweite](reichweite.md) |
| kein Projektil zu sehen | `ProjectileMesh` leer, oder Schuss ohne Ziel und `bRequireAim` aus: fliegt dann geradeaus. `bcs.Turret.Shots` |
| Treffer explodiert in der Mitte des Kontakts | Kontakt hat keine Kollision auf *Visibility*. Kollision an, oder `HitSpread` kleiner |
| trifft nie oder immer | `bcs.Turret.Shots` zeigt Tempo und Chance. Zum Testen `bcs.Turret.Chance 1` bzw. `0` |
| Terminal meldet keine Treffer | `bcs.Terminal.Shots` zeigt, wie viele Turmsysteme melden. Turm braucht `tu_shot`, Terminal `tm_aim` |
| keine Effekte | [Effekte › Testen](effekte.md#testen) |
| Effekt nur bei jedem 2. oder 3. Auslösen, im festen Takt | mehrere Einträge auf einem Socket bei *abwechselnd*. Behoben ab `tu_fire` v8, siehe [Mehrere Effekte an einer Mündung](ziele-und-ausloesen.md#mehrere-effekte-an-einer-mündung) |
| Effekt (Niagara oder Volumen) nur bei jedem zweiten oder dritten Auslösen | behoben ab `tu_core` v10: jedes Auslösen startet einen eigenen Effekt. Klasse neu erzeugen, mit `bcs.Turret.Effects` prüfen, siehe [Effekte](effekte.md#jedes-auslösen-zeigt-den-effekt) |
| Kamerasicht schwarz | Baustein `cam` an? Zustand *Online*? `bcs.Turret.Camera log` |
| Kamerabild flackert nach einer Weile und verschwindet | behoben ab `cam` v3 und `tc_camera` v3: Bild wird deckend gezeichnet, die Kamera richtet sich selbst neu ein. Beide Klassen neu erzeugen, mit `bcs.Turret.Camera state` prüfen, siehe [Kamera](kamera.md#bild-flackert-oder-verschwindet) |
| Projekt baut nicht | `Niagara` fehlt in der `.Build.cs` |
