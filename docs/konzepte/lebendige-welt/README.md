# Lebendige Welt: So funktionieren die Systeme

> **Wofür:** Das Konzept hinter jedem Teil, eine Seite pro System. Ausprobieren, Einstellungen, Befehle und Fehlersuche stehen auf der [Hauptseite](../lebendige-welt.md).

![Die acht Systeme der lebendigen Welt in einem Bild](bilder/landkarte.svg)

| | System | Die Idee in einem Satz |
|---|---|---|
| 1 | [Himmel](himmel.md) | Sonne, Mond und Sterne stehen da, wo sie an diesem Ort zu dieser Zeit wirklich stehen |
| 2 | [Wetter](wetter.md) | Hochs, Tiefs und Schauer ziehen als Felder über die Erde, das Schiff fährt hindurch |
| 3 | [Wolken und Luft](wolken-und-luft.md) | Aus wenigen Zahlen des Wetters werden Wolken, Nebel, Regen, Blitze und die Farbstimmung |
| 4 | [Meer](meer.md) | Wind und freie Wasserstrecke machen die Wellen, das Schiff schwimmt auf genau denselben |
| 5 | [Schiff im Wasser](schiff-im-wasser.md) | Die gemessene Form des Rumpfs treibt Bugwelle, Strömung und Schaum an |
| 5b | [Bugwelle](bugwelle.md) | Ein Wasserband steigt am Bug hoch, und wo er in eine Welle schlägt, spritzt es |
| 6 | [Orte und Häfen](orte-und-haefen.md) | Echte Orte werden beim Näherkommen auf dem Gelände geplant und aus Teilen gebaut |
| 6a | [Gebäude-Studio](gebaeude-studio.md) | App mit allen Bausätzen in 3D, Weg nach Blender und Unreal |
| 6a | [Eigene Materialien](materialien.md) | Bilder aus Substance Painter einfärben und auf Gebäude und Module legen |
| 6b | [Kaimauern](kaimauern.md) | Mauer statt Strand in Zonen der Weltkarte, aus eigenen Modulen |
| 6b | [Eigene Gebäude aus Blender](eigene-gebaeude.md) | Eigene Wände, Fenster und Dächer werden zu Häusern in den Orten |
| 6c | [Echte Häuser](echte-haeuser.md) | Bekannte Gebäude in Hamburg stehen echt, jedes Haus ist durch ein eigenes Modell ersetzbar |
| 6d | [Eigene Texturen für Häuser](texturen.md) | Backstein, Putz oder Dachziegel aus eigenen Bildern, auf Wunsch je Region |
| 7 | [Wälder](waelder.md) | Jeder Platz auf der Erde hat seine feste Zufallszahl, darum steht der Wald immer gleich |
| 8 | [Tiere](tiere.md) | Vögel, Delfine und Wale kommen zu Besuch, wenn Ort, Wetter und Tageszeit passen |
| | [Technik](technik.md) | Wie Modelle und Materialien entstehen, warum weit weg vom Ursprung nichts zittert, was es kostet |

## Wer gibt wem was

```mermaid
flowchart LR
    WELT[Weltsystem<br/>Ort, Küste, Boden] --> HIMMEL[1 Himmel]
    ZEIT[Datum und Uhrzeit] --> HIMMEL
    WELT --> LAND{{Landschaft<br/>12 Arten}}
    LAND --> WETTER[2 Wetter]
    ZEIT --> WETTER
    WETTER -->|Wolken, Regen,<br/>Nebel, Gewitter| LUFT[3 Wolken und Luft]
    HIMMEL -->|Sonnenhöhe| LUFT
    WETTER -->|Wind| MEER[4 Meer]
    WELT -->|Küste im Wind| MEER
    MEER -->|Wellen| SCHIFF[5 Schiff im Wasser]
    SCHIFF <-->|Rumpf, Einschlag| BUG[5b Bugwelle]
    MEER -->|Wellen am Bug| BUG
    WELT -->|Boden, Orte| STADT[6 Orte und Häfen]
    STADT -->|belegter Platz| WALD[7 Wälder]
    LAND --> WALD
    WETTER --> TIERE[8 Tiere]
    WELT --> TIERE

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class WELT,ZEIT e
    class LAND,HIMMEL,WETTER s
    class LUFT,MEER,SCHIFF,BUG,STADT,WALD,TIERE a
```

**Farben in allen Diagrammen:** grau = kommt von außen, blau = wird gerechnet, grün = ist im Bild zu sehen, gelb = [FluidNinja LIVE](../lebendige-welt.md#fluidninja-live).

## Start

```mermaid
flowchart LR
    PLAY([Play]) --> FRAGE{Weltsystem oder<br/>Ozean im Level?}
    FRAGE -->|nein| AUS[Bleibt aus]
    FRAGE -->|ja| ACTOR[Ein Actor entsteht:<br/>BcsLivingWorldActor]
    ACTOR --> LICHT[Übernimmt die<br/>Lichter des Levels,<br/>ergänzt, was fehlt]
    LICHT --> SEE[Blendet die<br/>Wasserfläche aus,<br/>der Auftrieb bleibt]
    SEE --> REST[Lädt Orte, Modelle<br/>und FluidNinja]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    class PLAY,FRAGE,AUS e
    class ACTOR,LICHT,SEE,REST s
```

Steht schon ein `BcsLivingWorldActor` im Level, wird dieser benutzt. Ein Server ohne Bild startet nichts, denn alles hier ist nur Kulisse.

## Ein Bild, Schritt für Schritt

Der Actor rechnet **nach** Schiff und Weltsystem. So liegen Meer, Wellen und Schaum genau dort, wo das Schiff in diesem Bild steht.

```mermaid
flowchart LR
    A[Schiff und Welt<br/>sind bewegt] --> B[Zeit und<br/>Wetter]
    B --> C[Licht, Wolken,<br/>Nebel, Regen]
    C --> D[Rumpf, Meer,<br/>Schiffswellen]
    D --> E[FluidNinja,<br/>Schaum, Bugwelle]
    E --> F[Wälder, Orte,<br/>Boote, Tiere]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef n fill:#fef3c7,stroke:#d97706,color:#78350f
    class A e
    class B,C,D,F s
    class E n
```

Nicht alles muss in jedem Bild neu gerechnet werden:

| Wie oft | Was |
|---|---|
| jedes Bild | Sonne, Mond, Licht, Übergänge des Wetters, Platz der Wellen, Wellen am Schiff, Tiere |
| alle 0,2 s | Welche Waldstücke fehlen oder feiner werden müssen |
| alle 0,5 s | Höhe der 32 großen Wellen |
| jede Sekunde | Wetter am Ort des Schiffs |
| alle 1,5 s | Welche Orte in Reichweite sind |
| alle 2 s | Freie Wasserstrecke im Wind |
| alle 4 s | Hat sich das Gelände unter einem Ort geändert? |
| einmal pro Schiff | Form des Rumpfs |

`bcs.LivingWorld.Cost` schreibt die Rechenzeit jedes Schritts ins Log.
