# 🖥️ Terminal · Helligkeit

← [Terminal](../README.md)

Ein Bildschirm im Raum (Widget Component) wird von der automatischen Belichtung mit hochgezogen. In einem dunklen Raum mit hellen Fenstern ist er dann überstrahlt. Dagegen gibt es `Brightness`.

| Wo | Einstellung | Wirkung |
|---|---|---|
| Terminal | `Brightness` (*Terminal*) | alles: Rahmen, Reiter, alle Inhalte |
| Inhalt | `Brightness` (*Content*) | nur dieser Inhalt, **zusätzlich** zum Terminal |

```mermaid
flowchart LR
    T["Terminal<br/>0,5"] --> X((×))
    C["Inhalt<br/>0,5"] --> X
    X --> R["sichtbar<br/>0,25"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef r fill:#2563eb,stroke:#1e40af,color:#ffffff
    class T,C s
    class R r
```

| Wert | |
|:-:|---|
| 1 | normal |
| 0,2 bis 0,4 | guter Start für eine dunkle Brücke |
| bis 2 | heller (Regler), mehr per Eingabe |

## Ausprobieren ohne Neustart

```text
bcs.Terminal.Brightness 0.3        ganzes Terminal
bcs.TerminalHelm.Brightness 0.8    nur die Steuerstände
```

Passt der Wert, in den *Class Defaults* eintragen. Konsolenwerte gelten bis Spielende. Zur Laufzeit gibt es `SetBrightness` am Terminal und `SetContentBrightness` am Inhalt, z. B. für Dimmer oder Tag und Nacht.

`Brightness` setzt *Color and Opacity* des Widgets. Texte, Bilder und Rahmen dunkeln dadurch von selbst ab, was die Inhalte selbst zeichnen (Karte, Steuerstand, eigene Bilder), rechnen sie mit derselben Helligkeit.
