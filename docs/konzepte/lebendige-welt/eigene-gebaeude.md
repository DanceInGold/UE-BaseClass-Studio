# Eigene Gebäude aus Blender

[Übersicht](README.md) · gehört zu: [Orte und Häfen](orte-und-haefen.md)

> **Die Idee:** Du baust in Blender einzelne Teile, zum Beispiel eine Wand, ein Fenster und ein Dach. Ein Klick übergibt sie ans Spiel, und dort entstehen daraus ganze Straßenzüge.

![Beispielhaus aus dem mitgelieferten Bausatz, in Blender gerendert](bilder/bausatz-haus.jpg)

Der Backstein-Speicher aus dem Beispiel: 15 Module, daraus baut das Spiel jedes Haus anders.

> Unter Windows mit Unreal 5.8 geprüft: Der Bausatz kommt an, Hamburg wird daraus gebaut. Mit Klicks in der Oberfläche von Blender und unter macOS noch nicht ausprobiert.

## So läuft es

```mermaid
flowchart LR
    BLENDER[Blender:<br/>Module bauen] --> VOR[Haus oder Straße<br/>ansehen]
    VOR --> PRUEF{Prüfen}
    PRUEF -->|Problem| BLENDER
    PRUEF -->|in Ordnung| ORDNER[Ordner BuildingKits<br/>im Unreal-Projekt]
    ORDNER -->|liest der Editor<br/>von allein| ASSET[Bausatz unter<br/>/Game/BuildingKits]
    ASSET --> ORTE[Orte und Häfen<br/>bauen damit]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class BLENDER,VOR,PRUEF e
    class ORDNER,ASSET s
    class ORTE a
```

## Einrichten

| | Schritt | Was zu tun ist |
|---|---|---|
| 1 | Blender | 4.2 oder neuer installieren und wieder schließen |
| 2 | Lebendige Welt | Muss auf dem neuen Stand im Projekt sein, siehe [Hauptseite](../lebendige-welt.md) |
| 3 | Plugin | Im Ordner des Repos `pnpm blender "<Pfad>/ShipTest.uproject"`. Ohne Pfad gilt das Projekt vom letzten Mal |

Findet das Skript Blender nicht, nennt es die Zip-Datei. Die ziehst du mit der Maus in das offene Blender-Fenster.

## Vom ersten Modul bis zum Haus im Spiel

Im 3D-Fenster von Blender die Taste **N** drücken, dann den Reiter **BCS** öffnen.

| | Schritt | Was zu tun ist |
|---|---|---|
| 1 | Beispiel ansehen | **Beispiel einfügen**. Ein fertiges Haus steht daneben |
| 2 | Etwas ändern | Ein Modul der Reihe bearbeiten, zum Beispiel das Fenster. Die Vorschau zieht nach |
| 3 | Vorschau | *Haus* mit Breite, Tiefe und Stockwerken oder *Straße* mit Region. Der Knopf neben der Zahl würfelt ein anderes Haus |
| 4 | **Prüfen** | Jedes Problem steht in der Liste. **Zeigen** springt an die Stelle, **Beheben** löst, was sich von allein lösen lässt |
| 5 | **Ans Spiel übergeben** | Beim ersten Mal das Unreal-Projekt wählen, falls es noch nicht eingetragen ist |
| 6 | Unreal | Der offene Editor liest den Bausatz nach ein paar Sekunden ein, nach Play erst, wenn es beendet ist |
| 7 | Im Spiel | Play, dann `bcs.Towns.House Speicher_Beispiel`. Das Haus steht vor der Kamera auf dem nächsten Land |

**Eigener Bausatz:** *Neuer Bausatz*, Breite und Höhe eintragen, Mesh auswählen und im Feld *Modul* seinen Platz wählen.

## Welche Module es gibt

![Die Module des Beispiels nebeneinander](bilder/bausatz-module.jpg)

| Modul | Nötig | Steht |
|---|---|---|
| Wand, Fenster, Tür | ja | Überall an der Fassade, die Tür einmal in der Mitte der Front |
| Dach und Giebel, 2, 3 oder 4 tief | mindestens eine Tiefe | Über die ganze Tiefe des Hauses |
| Flachdach | statt Dach und Giebel | Eine Platte je Feld, dazu wahlweise der Dachrand |
| Sockel | empfohlen | Unter dem Erdgeschoss bis 9 m tief, gleicht Hänge aus |
| Hausecke | nein | Auf jeder Ecke und jedem Stockwerk |
| Zweites Fenster, Laden, eigenes Erdgeschoss | nein | Fehlen sie, steht dort das normale Fenster oder die normale Wand |
| Dachaufbau | nein | Schornstein, auf 7 von 10 Häusern |

Mehrere Varianten je Platz sind erlaubt, das Spiel wechselt sie ab.

## Regeln für ein Modul

![Maße und Nullpunkt von Fassade, Ecke, Dach und Giebel](bilder/bausatz-masse.svg)

| Regel | Wert |
|---|---|
| Breite und Höhe | Gelten für den ganzen Bausatz. Im Beispiel 3 m und 3,4 m |
| Fugen | Beide Ränder schließen auf 2 cm genau |
| Nullpunkt | Grüner Punkt im Bild |
| Dreiecke | Gut bis 3.000 je Modul, ab 20.000 lässt sich der Bausatz nicht mehr übergeben |
| Materialien | Gut bis 3 je Modul. Alle Oberflächen des Spiels zählen zusammen als eines |
| Texturen | Gut bis 2048 Pixel |
| Namen | Vergibt das Plugin selbst, zum Beispiel `Window_A` |

### Oberfläche

| Auswahl am Material | Was du bekommst |
|---|---|
| **Oberfläche des Spiels**, z. B. Backstein, Fensterglas | Licht in den Fenstern bei Nacht, Nässe, Schnee und kleine Unterschiede je Haus. Keine Texturen nötig |
| **Eigenes Material** | Farbe, Rauheit, Metall, Leuchten und Normal Map aus dem *Principled BSDF*, jeweils Zahl oder Textur. Kein Schnee und keine Nässe |

## Was ein Bausatz kostet

**Prüfen** zeigt es für einen Hafenort mit 30.000 Einwohnern. Gezeichnet wird jedes Modul einmal für alle Häuser, darum zählt die Zahl der verschiedenen Module mehr als die der Häuser.

| Beispielbausatz | Wert |
|---|---|
| Ein Haus | 64 Teile, 4.912 Dreiecke |
| 200 Häuser | 1 Million Dreiecke, 15 Zeichenaufrufe |

Gemessen in Hamburg mit 1.364 Häusern aus dem Bausatz: höchstens etwa 0,2 ms mehr je Bild als mit den eingebauten Häusern. Der Vergleich ist grob, weil die Stadt ohne Bausatz etwas anders geplant wird.

## Wo der Bausatz steht

| Einstellung | Wirkung |
|---|---|
| Regionen | Die [neun Baustile](orte-und-haefen.md#neun-baustile). Keine ausgewählt heißt alle |
| Gebäudearten | Wohnhaus, Geschäftshaus in den ersten Reihen, Speicher am Hafen |
| Nur in diesen Orten | Zum Beispiel `Hamburg`. Mehrere mit Komma |
| Anteil | Wie viele der passenden Häuser daraus gebaut werden. 0 schaltet den Bausatz ab |
| Module breit und tief, Stockwerke | Kleinste und größte Häuser |

Das Beispiel steht als Wohnhaus und Speicher nur in Hamburg. Ohne Bausatz sehen alle Orte aus wie bisher.

## In Unreal

| Was | Wo |
|---|---|
| Noch einmal einlesen | *Tools › Gebäude-Bausätze aus Blender neu einlesen* |
| Einstellungen ansehen | `/Game/BuildingKits/<Name>/<Name>`. Die nächste Übergabe überschreibt sie, dauerhaft ändern geht in Blender |
| Anderes Material | Am Mesh in den Slot legen. Das bleibt auch nach der nächsten Übergabe |
| Einzelnes Haus aus Blueprint | `PlaceBuilding`, siehe [Orte und Häfen](orte-und-haefen.md#verbinden-mit-anderen-systemen) |

| Befehl | Zeigt |
|---|---|
| `bcs.Towns.Kits` | Liest alle Bausätze neu und nennt Module, Größen und Probleme, wie `LogKit()` am Bausatz |
| `bcs.Towns.House <Bausatz oder -> [breit] [tief] [Stockwerke] [Art 0-2]` | Ein Probehaus vor der Kamera, `-` nimmt die eingebauten Teile. Ohne Angaben verschwindet es |

## Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| Reiter **BCS** fehlt | *Edit › Preferences › Add-ons*, nach „BCS“ suchen und einschalten |
| Modul kommt nicht mit | Im Feld *Modul* einen Platz wählen |
| „Flächen zeigen nach innen“ | **Beheben** drücken |
| Haus erscheint nicht im Spiel | `bcs.Towns.Kits` nennt den Grund. Region, Ort und Anteil prüfen |
| Meldung „andere Version des Blender-Plugins“ | `pnpm blender` und das Update der lebendigen Welt vom selben Stand ausführen |
| Fehlt im gepackten Spiel | `/Game/BuildingKits` beim [Packen](../lebendige-welt.md#als-testbuild-packen) eintragen |

**Bekannte Grenze:** Am steilen Hang liegt die Tür bis etwa 1 m über dem Boden, eine Treppe dazu gibt es noch nicht.

## Hamburg nachbauen

Dafür braucht es Grundriss, Höhe und Dachform jedes Hauses. Satellitenbilder zeigen die Höhe nicht und sind meist nicht für ein Spiel freigegeben.

| Quelle | Inhalt | Für ein veröffentlichtes Spiel |
|---|---|---|
| [3D-Gebäudemodell LoD2 der Stadt Hamburg](https://suche.transparenz.hamburg.de/dataset/3d-gebaeudemodell-lod2-de-hamburg) | Grundriss, Höhe, Dachform | **Empfohlen.** Auch kommerziell erlaubt mit Namensnennung ([dl-de/by-2-0](https://www.govdata.de/dl-de/by-2-0)) |
| OpenStreetMap und Overture | Grundriss, Höhe nur teilweise | Erlaubt mit Namensnennung. Die daraus gebaute Datenbank muss offen angeboten werden (ODbL) |
| Satellitenbilder, Google 3D Tiles | Bild oder fertiges Modell | Nicht einplanen, die Bedingungen erlauben das Übernehmen meist nicht |

**Vermerk für die Credits**, aus den Vorgaben der Seite und der Lizenz zusammengesetzt:

> Freie und Hansestadt Hamburg, Landesbetrieb Geoinformation und Vermessung (LGV), Datenlizenz Deutschland – Namensnennung – Version 2.0 (www.govdata.de/dl-de/by-2-0), Datensatz: https://suche.transparenz.hamburg.de/dataset/3d-gebaeudemodell-lod2-de-hamburg, Daten verändert

Ganz Hamburg ist eine Datei in CityGML, die Ausgabe 2023 hat 657 MB. Es gibt eine [neuere Fassung](https://suche.transparenz.hamburg.de/dataset/3d-gebaeudemodell-lod2-de-hamburg1) von 2024, ihre Lizenz ist vor dem Laden noch anzusehen.

Das ist keine Rechtsberatung. Die echten Grundrisse sind ein eigener nächster Schritt, bis dahin steht der Beispielbausatz in Hamburg in erfundenen Straßen.

## Annahmen, die sich ändern lassen

| Frage | So ist es jetzt | Ändern |
|---|---|---|
| Woher kennen Blender und Unreal dieselben Regeln? | `rules.json` und `layout.py` in Blender, `HouseLayout.h` im Spiel. `pnpm test` vergleicht 80 Häuser Teil für Teil | Beide zusammen ändern |
| Eigener Weg statt FBX? | Ja. Maße, Achsen und Oberflächen kommen so ohne Einstellungen an | `export.py` und `kits.py` |
| Wer behält recht, Blender oder Unreal? | Blender, bis auf Materialien am Mesh | `kits.py` |
| Wie groß ist ein Modul? | Frei je Bausatz, 0,5 bis 20 m | Im Panel |
| Wo steht das Beispiel? | Nur in Hamburg | *Wo es steht* |
| Speicher am Hafen? | In den Reihen direkt am Kai | `BuildRows` in `TownPlanner.h` |

**Im Code:** `blender/bcs_building_kit/`, `scripts/blender.mjs`, `Content/Python/bcs_living_world/kits.py`, `BcsBuildingKit.h`, `HouseLayout.h`. Tests: `scripts/test/building-kit.test.mjs`, mit echtem Blender über `BCS_BPY=<Python mit bpy>`.
