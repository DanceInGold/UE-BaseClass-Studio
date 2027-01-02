# 🧍 Spielfigur · Kollision

← [Spielfigur](../README.md)

Die Figur stößt nur an markierte Meshes. Alle anderen gehen für sie durch, für Schiffe, Geschosse und Blickstrahlen ändert sich nichts.

```mermaid
flowchart LR
    M[Mesh in der Nähe] --> B{blockt Pawns?}
    B -- nein --> D[durchlässig]
    B -- ja --> T{"Tag CrewCollision<br/>oder Klasse aus der Liste?"}
    T -- ja --> F[fest]
    T -- nein --> D

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class M,B,T,F,D s
```

## Was von selbst fest ist

| Was | Woher |
|---|---|
| Landscape von Unreal | `CollisionClasses` |
| Gelände, Küsten und Packeis des [Weltsystems](../../world/README.md) | tragen den Tag |
| Kaimauern, Docks, Molen, Häuser, Hallen, Kräne, Container der [lebendigen Welt](../../../konzepte/lebendige-welt.md) | tragen den Tag, Gebäude im Umkreis von 35 m um die Figur |
| Wasser, Bäume, Boote | nicht fest |

## Ein Mesh fest machen

| # | Was | Einstellung |
|:-:|---|---|
| 1 | Mesh-Komponente auswählen | *Tags › Component Tags* `+`, Wert `CrewCollision` |
| 2 | Kollision der Komponente | *Pawn* = *Block* |
| 3 | Ganzer Actor auf einmal | statt 1: *Actor › Tags* `CrewCollision` |

## Eigenes Kollisionsmesh für ein Schiff

| Einstellung | Wert | Warum |
|---|---|---|
| Static Mesh, *Collision Complexity* | Use Complex Collision As Simple | das Mesh selbst ist die Kollision |
| *Collision Enabled* | Query Only | das Schiff schwimmt weiter mit seiner eigenen Form |
| *Object Responses* | nur *Pawn* auf *Block*, Rest *Ignore* | Geschosse und Blickstrahlen treffen weiter das sichtbare Schiff |
| *Component Tags* | `CrewCollision` | |
| *Relative Rotation* | 0, 0, 0 | die Kamera liest die Neigung des Decks von dieser Komponente |
| *Hidden in Game* | an | |
| Steile Treppen | eigenes Mesh, *Walkable Slope Override* = *Increase Walkable Slope* | sonst endet das Laufen bei 44,8° |

Die Figur ist 176 cm hoch und 68 cm breit (Kapsel 34 / 88), Stufen bis 45 cm steigt sie von selbst.

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Figur fällt durch den Boden | `bcs.Crew.Collision`: Steht der Boden unter *passable*, fehlt der Tag. Fehlt er ganz, blockt er keine Pawns |
| Figur bleibt an nichts hängen | `bcs.Crew.Debug 1` zeichnet feste Meshes grün |
| Liegt es am Filter? | `bcs.Crew.OnlyTagged 0` schaltet ihn zum Vergleich ab |
| Häuser sind durchlässig | `bcs.LivingWorld.Solids 1`, die Zeile im Log nennt die Zahl der Dreiecke |
| Mit `bPushPhysicsObjects` schieben auch unmarkierte Meshes | Der Filter gilt fürs Laufen, nicht für Physik-Stöße. Aus lassen |
