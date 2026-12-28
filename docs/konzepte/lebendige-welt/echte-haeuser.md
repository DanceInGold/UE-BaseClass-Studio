# Echte Häuser

[Übersicht](README.md) · gehört zu: [Orte und Häfen](orte-und-haefen.md) · verwandt: [Eigene Gebäude aus Blender](eigene-gebaeude.md)

> **Die Idee:** In Hamburg steht jedes Haus dort, wo es wirklich steht, mit echtem Grundriss, echter Höhe und echter Dachform. Jedes davon kannst du durch ein eigenes Modell ersetzen.

> Unter Windows mit Unreal 5.8 geprüft: rund 12.800 Häuser um das Schiff, aus der Ferne 0,3 bis 0,4 ms mehr je Bild. Beide Wege für eigene Modelle funktionieren. macOS noch nicht.

## Was woher kommt

```mermaid
flowchart LR
    STADT[3D-Gebäudemodell<br/>der Stadt Hamburg] -->|umgerechnet,<br/>liegt dem Plugin bei| FORM[Grundriss, Höhe,<br/>Dachform, Name]
    FORM --> FERN[Weit weg:<br/>Form mit gemalten Fenstern]
    FORM --> NAH[Bis 350 m:<br/>Module vor jeder Außenwand]
    TEILE[Eingebaute Teile<br/>oder dein Bausatz] --> NAH
    EIGEN[Dein Modell<br/>für ein Haus] --> STATT[Steht statt des<br/>echten Hauses]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class STADT,TEILE,EIGEN e
    class FORM s
    class FERN,NAH,STATT a
```

| Aus den Daten der Stadt | Vom Spiel dazu erfunden |
|---|---|
| Lage, Grundriss, Höhe, Dachform, Nutzung, Name bekannter Gebäude | Fenster, Türen, Farben, Material |

Hafen, Kai, Kräne und Boote baut weiter der Planer, in Hamburg am Containerterminal Altenwerder. Erfundene Häuser stehen im Gebiet der echten keine mehr.

## Durch eigene Modelle ersetzen

| Du willst | Weg | Aufwand |
|---|---|---|
| Alle Häuser im eigenen Stil | [Bausatz aus Blender](eigene-gebaeude.md) mit Region Nordeuropa oder *Nur in* `Hamburg`. Er füllt die echten Grundrisse von allein | Einmal rund 10 Module |
| Ein bestimmtes Haus neu bauen | [Vorlage in Blender](#ein-haus-in-blender-nachbauen) | Ein Modell |
| Ein fertiges Modell hinstellen | [Direkt im Spiel](#ein-fertiges-modell-hinstellen) | Ein Befehl |
| Ein Haus nur weghaben | Haus ansehen, `bcs.Towns.Replace -` | Ein Befehl |

```mermaid
flowchart TD
    HAUS[Ein echtes Haus] --> A{Eigenes Modell<br/>dafür?}
    A -->|ja| M[Dein Modell]
    A -->|nein| B{Passt ein Bausatz?<br/>Region, Art, Ort, Anteil}
    B -->|ja| K[Deine Module]
    B -->|nein| E[Eingebaute Teile]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class HAUS,A,B e
    class M,K,E a
```

### Ein Haus in Blender nachbauen

| | Wo | Was zu tun ist |
|---|---|---|
| 1 | Im Spiel | Das Haus in die Bildmitte nehmen, dann `bcs.Towns.Template` |
| 2 | Blender, **N**, Reiter **BCS** | Unter *Echtes Haus ersetzen* das Haus wählen, **Vorlage laden**. Es steht als Drahtgitter da |
| 3 | | **Mit Rohbau anfangen** gibt dir Mauern und Dach als Mesh. Oder ein eigenes Modell in die Sammlung des Hauses legen |
| 4 | | **Haus prüfen**, dann **Haus ans Spiel übergeben** |
| 5 | Unreal | Der Editor liest es nach ein paar Sekunden ein, nach Play erst, wenn es beendet ist |

| Regel | Wert |
|---|---|
| Was mitkommt | Alles in der Sammlung, was auch gerendert wird. Es wird ein Mesh daraus |
| Lage | Wie es zum Drahtgitter steht, so steht es im Spiel. Boden ist die Höhe 0 des Drahtgitters |
| Hang | Mauern 3 m unter den Boden ziehen, der Rohbau hat das schon |
| Materialien | Wie beim [Bausatz](eigene-gebaeude.md#oberfläche): Oberfläche des Spiels oder eigenes Material |
| Dreiecke | Gut bis 200.000, Nanite ist an |
| Größeres Gebäude | Weitere Häuser darunter bei *Ersetzt auch* eintragen, `bcs.Towns.Which` nennt ihre Kennung |

### Ein fertiges Modell hinstellen

| | Schritt | Was zu tun ist |
|---|---|---|
| 1 | Modell | Als Static Mesh im Projekt. Wo sein Nullpunkt liegt, ist egal |
| 2 | Pfad | Rechtsklick im Content Browser, *Copy Reference* |
| 3 | Im Spiel | Haus ansehen, `bcs.Towns.Replace <Pfad>`. Dahinter wahlweise Grad und Größe |
| 4 | Nachstellen | Asset `/Game/BuildingKits/Houses/<Kennung>`: Drehung, Größe, Verschiebung, *Ersetzt auch*. *Von selbst mittig* aus: Der Nullpunkt des Modells zählt |

`bcs.Towns.Restore` holt das echte Haus bis zum Spielende zurück. Für immer: das Asset `/Game/BuildingKits/Houses/<Kennung>` im Content Browser löschen.

## Einstellen

Vier Werte unter [Orte und Häfen › Einstellen](orte-und-haefen.md#einstellen): *Echte Häuser*, *Echte Häuser bis*, *Module an echten Häusern bis* und *Höhe der echten Häuser*.

| Frage | Antwort |
|---|---|
| Warum wirken die Häuser etwas flach? | Die Karte ist in Hamburg 1,68-mal so breit wie die Erde, die Höhen sind echt. *Höhe der echten Häuser* auf 1,7 gleicht das aus |
| Sind meine Module dann auch breiter? | Nein, es passen mehr davon auf eine Wand |

## Aus Blueprint und zum Testen

| Funktion an der Komponente **Towns** | Wofür |
|---|---|
| `FindRealHouse(Location)`, `FindRealHouseAhead(Start, Direction, Range)` | Welches Haus steht hier? Kennung, Name, Art, Größe, Stockwerke |
| `SetOwnHouse(Building, House)`, `RemoveOwnHouse(Building)` | Modell während des Spiels austauschen |

| Befehl | Zeigt |
|---|---|
| `bcs.Towns.Cities` | Zahl der echten Häuser, was gerade gebaut ist, alle eigenen Modelle |
| `bcs.Towns.Which` | Kennung, Name und Maße des Hauses in der Bildmitte, mit Rahmen |
| `bcs.Towns.Template` | Schreibt dieses Haus als Vorlage nach `<Projekt>/BuildingKits/Templates` |
| `bcs.Towns.Replace <Pfad oder -> [Grad oder auto] [Größe]` | Eigenes Modell an diese Stelle |
| `bcs.Towns.Restore` | Das echte Haus kommt zurück, bis das Spiel endet |

## Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| In Hamburg stehen erfundene Häuser | `bcs.Towns.Cities`. Nennt es keine Stadt, fehlt `Resources/cities/hamburg.bcscity` im Plugin |
| Graue Häuser ohne Fenster | Projekt einmal im Editor öffnen, das Material `M_LW_City` fehlt |
| Keine Vorlage in Blender | Unten im Panel das Unreal-Projekt wählen |
| Modell steht falsch herum | Drehung im Asset ändern oder in Blender am Drahtgitter ausrichten |
| Modell fehlt im gepackten Spiel | `/Game/BuildingKits` beim [Packen](../lebendige-welt.md#als-testbuild-packen) eintragen |

**Noch nicht da:** Straßen und Plätze, zwischen den Häusern liegt Rasen. Am groben Ufer der Karte ragen einzelne Häuser der HafenCity ins Wasser. Beim Näherkommen ändern sich die Fenster sichtbar. Kräne und andere Bauwerke der Stadt sind graue Klötze, etwa drei vor der Elbphilharmonie.

## Woher die Daten kommen

| | |
|---|---|
| Quelle | [3D-Gebäudemodell LoD2-DE Hamburg](https://suche.transparenz.hamburg.de/dataset/3d-gebaeudemodell-lod2-de-hamburg2), Ausgabe vom 28.04.2026 |
| Lizenz | [dl-de/by-2-0](https://www.govdata.de/dl-de/by-2-0), auch kommerziell erlaubt mit Namensnennung |
| Im Plugin | 150.898 von 388.729 Gebäuden, alle bis 3 km von befahrbarem Wasser |
| Genauigkeit | Höhen etwa 1 m. Dächer sind vereinfacht, Türme und Kuppeln nur grob |

**Vermerk für die Credits**, aus den Vorgaben der Lizenz zusammengesetzt:

> Freie und Hansestadt Hamburg, Landesbetrieb Geoinformation und Vermessung (LGV), Datenlizenz Deutschland – Namensnennung – Version 2.0 (www.govdata.de/dl-de/by-2-0), Datensatz: https://suche.transparenz.hamburg.de/dataset/3d-gebaeudemodell-lod2-de-hamburg2, Daten verändert

Das ist keine Rechtsberatung.

## Annahmen, die sich ändern lassen

| Frage | So ist es jetzt | Ändern |
|---|---|---|
| Neuere Daten der Stadt? | Eigene Modelle finden ihr Haus über die Kennung, sonst über Breite und Länge | `CollectOwnHouses` in `BcsLivingRealHouses.cpp` |
| Weitere Städte? | Nur Hamburg. Der Umrechner liest CityGML LoD2 in UTM 32 | `CITIES` in `scripts/world-buildings.mjs` |
| Wie weit vom Wasser? | 3 km | `--distance` |
| Wer behält recht, Blender oder das Asset? | Blender, jede Übergabe überschreibt Modell und Drehung im Asset | `kits.py` |

**Im Code:** `scripts/world-buildings.mjs`, `scripts/lib/city-buildings.mjs`, `RealHouses.h`, `BcsLivingRealHouses.cpp`, `BcsOwnBuilding.h`, `blender/bcs_building_kit/houses.py`, `kits.py`. Tests: `scripts/test/city-buildings.test.mjs`, `building-kit.test.mjs`.
