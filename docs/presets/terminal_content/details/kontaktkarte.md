# 🪟 Terminal-Inhalt · Kontaktkarte

← [Terminal-Inhalt](../README.md)

Baustein `tc_map`. Runde Karte mit dem eigenen Schiff in der Mitte und den Kontakten eines [Erfassungssystems](../../detection/README.md). Mit einem Weltsystem im Level liegt die [Seekarte](seekarte.md) darunter.

```text
            N
        ·  ─┼─  ·
     ·      │      ·         ◆  Kontakt
    ·    ◆  │       ·        ◆  gewählt: größer, rot
   ─┼───────▲───────┼─       ◎  ans Turmsystem übergeben: mit Ring
    ·       │   ◆   ·        ▲  eigenes Schiff, Strich in Fahrtrichtung
     ·      │      ·
        ·  ─┼─  ·            Ringe bei vollem und halbem Radius
```

| Thema | So geht's |
|---|---|
| **Ausrichtung** | `bHeadingUp` an (Standard): Karte dreht mit dem Schiff. Aus: Norden (Welt-X) oben |
| **Zoom** | Mausrad über der Karte (mit [Seekarte](seekarte.md) in festen Messbereichen), `ZoomIn`, `ZoomOut`, `SetMapRange`, `bcs.TerminalMap.Zoom`. Jede Karte hat ihren eigenen Zoom |
| **Wählen** | Linksklick auf einen Kontakt, `SelectContact`, `SelectNextContact`. Geht ans Terminal und damit an alle Fenster, Erfassungs- und Turmsystem |
| **Größe** | Marker, Linien, Namen und Klickradius wachsen mit der Karte (`bScaleWithMap`, `ReferenceMapRadius`) |
| **Nur bestimmte Kontakte** | *Only These Actors* im Fenster-Eintrag, siehe [Nur bestimmte Actors](nur-diese-actors.md) |
| **Beschriftung** | mit `LabelFont` stehen Name und Entfernung daneben |
| **Eigene Bilder** | `ShipImage`, `ContactImage`, siehe [Eigene Bilder](eigene-bilder.md) |
| **Eigene Optik** | `bDrawMap` aus, im Widget-Blueprint mit `GetContacts` und `MapPositionToLocal` eigene Icons setzen |

## Einstellungen (*Map*)

| Einstellung | Standard | |
|---|---|---|
| `MapRange` | 50000 cm | Radius der Karte |
| `MinMapRange`, `MaxMapRange`, `ZoomStep` | –, –, 1,5 | Zoomgrenzen und Schritt |
| `PickRadius` | 16 | Klickradius in Pixeln |
| `ShipColor`, `ContactColor`, `SelectedColor`, `GridColor` | | Farben |
| `ContactListField` | „DetectedActors“ | Feldname der Liste |

## Layout (optional)

| Name im Widget-Blueprint | Wird |
|---|---|
| `ContactMap` | Bereich, in dem die Karte zeichnet. Ohne: ganzer Inhalt |
| `ContactListText` | Liste als Text |
| `SelectedContactText` | gewählter Kontakt |
