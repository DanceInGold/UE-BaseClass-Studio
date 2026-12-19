# Basen und Landebahnen einrichten

[← Flughafen](../README.md)

## Sockets am Flughafen-Mesh

| Schritt | Was | Wo |
|:-:|---|---|
| 1 | Pro Bahn ein Socket an den **Anfang** der Bahn, Name z. B. `Runway_09`, `Runway_27` | Static Mesh Editor › *Socket Manager* oder Blender (Empty `SOCKET_Runway_09`) |
| 2 | Socket so drehen, dass **X** entlang der Bahn in Start- und Landerichtung zeigt | Static Mesh Editor |
| 3 | Mesh-Asset oder Component so benennen, dass es zu `AirportNamePattern` passt, z. B. `SM_Airport_North` | Content Browser bzw. Blueprint |

Eine Bahn, die in beide Richtungen benutzt wird, bekommt zwei Sockets: einen an jedem Ende, jeweils zur Mitte zeigend.

```mermaid
flowchart LR
    S(("Socket Runway_09<br/>X →")) == Bahn ==> E[Bahnende]
    F["Etappen mit<br/>Bahnachse"] -. Gleitpfad .-> S
```

## Achse aus Blender

| Was du siehst | `RunwayAxis` |
|---|---|
| Pfeil von `bcs.Airport.Debug 1` liegt entlang der Bahn | X (Standard) |
| Pfeil steht quer | Y oder -Y |
| Pfeil zeigt senkrecht nach oben oder unten | Achse wechseln, bis er entlang der Bahn liegt (Blender-Export: oft Z vorn) |
| Pfeil zeigt von der Bahn weg | -X |

Mehr zu gedrehten Sockets: [Socket-Achsen](../../_gemeinsam/socket-achsen.md).

## Senkrechte Landeplätze (Helikopter)

Zeigt die Achse aus `RunwayAxis` nach oben oder unten, ist der Socket ein **senkrechter Landeplatz**. `bcs.Airport.Debug 1` zeigt dann einen magenta Pfeil nach oben, `bcs.Airport.List` hängt *(vertical)* an den Namen.

| Am Platz | Flugzeug |
|---|---|
| Start | Boden-Etappen am Anfang steigen senkrecht, ihre Länge ist die Höhe |
| Landung | fliegt zum Punkt über dem Platz, die Boden-Etappen am Ende sinken senkrecht |
| Ausrichtung beim Start | Socket-X-Achse waagrecht, sonst Y |

Etappen dafür einstellen: [Flugprofil › Senkrecht starten und landen](../../aircraft/details/flugprofil.md#senkrecht-starten-und-landen).

## Hauptbasis und andere Basen

| | Hauptbasis | andere Basis |
|---|---|---|
| Component an | Manager-Actor der Basis | Flughafen-Actor |
| `bMainBase` | an | aus |
| Flughäfen | mehrere Static Meshes, Name passt zum Muster | der Actor selbst, sein Name passt zum Muster |
| Bahnen | mehrere Sockets pro Flughafen | ein Socket |

Ein Flughafen-Actor, dessen Mesh schlicht `StaticMeshComponent` heißt, zählt trotzdem, wenn der **Actor-Name** passt (z. B. `BP_Airport_East`). Die Bahnen heißen dann nach dem Actor.

## Fehlersuche

| Problem | Prüfen |
|---|---|
| `0 runways` im Log | `bcs.Airport.List`: Steht das Mesh dort als „no airport“? Muster oder Namen anpassen. Hat das Mesh Sockets? |
| Bahn fehlt nach dem Ausbau | `bAutoRescan` an oder `RescanRunways()` nach dem Bauen aufrufen |
| Tower bietet keinen Start an | an der Hauptbasis `bMainBase` an. Ohne Hauptbasis nimmt der Tower alle Flughäfen und sagt *no main base marked* |
| Flugzeug landet quer | `RunwayAxis` falsch, siehe Tabelle oben |
