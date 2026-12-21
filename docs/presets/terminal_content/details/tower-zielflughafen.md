# 🪟 Terminal-Inhalt · Tower: Zielflughafen übergeben

← [Tower](tower.md) · [Terminal-Inhalt](../README.md)

Baustein `tc_atc`. Der Tower bekommt einen beliebigen Actor als Zielflughafen, auch von einem anderen Bildschirm des Towers. Ohne übergebenen Actor gilt die Liste aller Landebahnen.

```mermaid
flowchart LR
    B[🖥️ Bildschirm B<br/>z. B. Karte] -- "Schnittstelle BcsDestinationSource<br/>oder Variable DestinationAirport" --> T[🗼 Tower-Inhalt<br/>auf Bildschirm A]
    BP[Blueprint] -- SetDestinationAirport --> T
    T -- Flugplan.Destination --> F[✈️ Flugzeug]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class T self
    class B,BP,F partner
```

## Drei Wege

| Weg | So geht's | Vorrang |
|:-:|---|:-:|
| 1 | Blueprint ruft am Tower-Inhalt `SetDestinationAirport(Actor)`. *None* oder `ClearDestinationAirport` setzt zurück | 1 |
| 2 | Quelle hat die Schnittstelle **BcsDestinationSource**: *Class Settings › Interfaces › Add* `BcsDestinationSource`, Funktion `Get Bcs Destination Airport` gibt den Actor zurück | 2 |
| 3 | Quelle hat eine Actor-Variable oder eine Funktion ohne Parameter namens `DestinationField` (Standard `DestinationAirport`) | 2 |

Gelesen wird bei jedem Auffrischen. Gibt die Quelle *None* zurück, gilt wieder die Liste (`bDestinationList` an) oder *No destination passed*.

## Quelle finden (*Tower › Destination*)

| Einstellung | Standard | Findet |
|---|---|---|
| `DestinationSourceTag` | leer | Bildschirm in einer Widget Component, deren Actor oder Component diesen Tag hat |
| `DestinationSourceName` | leer | Bildschirm, dessen Widget, Widget Component oder Actor diesen Text im Namen hat. Auch ein Widget im Viewport (nur Widget-Name) |
| `SetDestinationSource(Objekt)` | – | genau dieses Widget oder diesen Actor, zur Laufzeit. Geht vor Tag und Name |

Beide leer: das eigene Terminal. Gesucht wird im Widget und in allen Widgets darin, also auch im Inhalt eines Fensters.

```mermaid
flowchart TD
    D{SetDestinationAirport?} -- ja --> A[dieser Actor]
    D -- nein --> S{Quelle}
    S -- gesetzt --> O[SetDestinationSource]
    S -- Tag oder Name --> F[Suche, höchstens 1× pro Sekunde bis gefunden]
    S -- nichts --> E[eigenes Terminal]
    O & F & E --> R{Schnittstelle oder<br/>DestinationAirport?}
    R -- Actor --> A
    R -- None --> L[Liste aller Bahnen]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class D,S,O,F,E,R,A,L s
```

## Einrichten: Ziel auf dem Kartenbildschirm wählen

| Schritt | |
|:-:|---|
| 1 | Bildschirm-Actor mit der Auswahl bekommt einen Tag, z. B. `MapScreen` |
| 2 | Dessen Widget Blueprint: Variable `DestinationAirport` (Actor) anlegen und beim Klick auf einen Flughafen setzen. Oder die Schnittstelle `BcsDestinationSource` einbauen |
| 3 | `WBP_Tower` › *Class Defaults* › *Tower › Destination* › `DestinationSourceTag` = `MapScreen` |
| 4 | Im Tower zeigt *Destination* jetzt den Actor. *<* / *>* wählt *best runway* oder eine Bahn des Actors |

## Was das Flugzeug bekommt

| Ziel | Flugplan |
|---|---|
| Actor mit Flughafen-Component, *best runway* | `Destination` = Actor, das Flugzeug wählt die Bahn |
| Actor mit Flughafen-Component, Bahn gewählt | `Destination` und `DestinationRunway` |
| Actor ohne Flughafen-Component | `Destination` = Actor, Landung am Actor |

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalTower.Destination <ActorName>` | Actor übergeben wie `SetDestinationAirport` |
| `bcs.TerminalTower.Destination clear` | zurück zu Quelle oder Liste |
| `bcs.TerminalTower.List` | Zeile *destination source*: Quelle, *found* oder *NOT found*, übergebener Actor |
