# 🗼 Turmsystem · Fehlersuche

← [Turmsystem](../README.md)

Erst `bcs.Turret.Sockets` und `bcs.Turret.Targets`, die zeigen die meisten Ursachen.

| Problem | Ursache und Abhilfe |
|---|---|
| Dropdown für Socket oder Teil leer | Meshes hängen nicht unter der `TurretComponent`. Darunter ziehen, Blueprint kompilieren |
| Log `is not attached below the turret component` | ein Eintrag nennt ein Mesh außerhalb. Unter die Komponente ziehen |
| `socket found 0` | Socket-Name falsch oder Empties nicht exportiert. Im Static-Mesh-Editor unter *Socket Manager* nachsehen |
| `pivot 0` bei einer Achse | kein Moving Part gewählt, oder das Teil ist die Root-Komponente. Unter eine andere Komponente hängen |
| dreht falsch herum oder um die falsche Achse | Empty nicht X vorn, Z oben. *Axis* und *Forward* am Socket |
| `bcs.Turret.Aim` lehnt ab | Actor nicht in der Liste des Erfassungssystems. `bcs.Turret.Targets` zeigt die erlaubten |
| löst nicht aus | `bcs.Turret.Fire` nennt den Grund: Rate, offline, Munition, Hitze, Sperrzone, nicht ausgerichtet |
| keine Effekte | [Effekte › Testen](effekte.md#testen) |
| Kamerasicht schwarz | Baustein `cam` an? Zustand *Online*? `bcs.Turret.Camera log` |
| Projekt baut nicht | `Niagara` fehlt in der `.Build.cs` |
