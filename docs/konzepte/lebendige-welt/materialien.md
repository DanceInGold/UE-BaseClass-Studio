# Eigene Materialien

[Übersicht](README.md) · gehört zu: [Gebäude-Studio](gebaeude-studio.md) · verwandt: [Eigene Gebäude aus Blender](eigene-gebaeude.md), [Eigene Texturen](texturen.md)

> **Die Idee:** Drei Bilder aus Substance Painter ins Gebäude-Studio ziehen, einfärben, auf ein Gebäude legen. Mit dem Gebäude kommt das Material in Unreal an.

![Ein Material mit Farbe, Texturen und Größe](bilder/studio-material.jpg)

## So läuft es

```mermaid
flowchart LR
    PAINTER[Substance Painter:<br/>drei Bilder] -->|hineinziehen| MAT[Material<br/>im Gebäude-Studio]
    MAT -->|einfärben| MAT
    MAT -->|zuweisen| HAUS[Ganzes Gebäude<br/>oder ein Modul]
    HAUS -->|An Unreal übergeben| UE[Material Instance<br/>auf den Meshes]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class PAINTER e
    class MAT,HAUS s
    class UE a
```

| | Schritt | Was zu tun ist |
|---|---|---|
| 1 | Anlegen | Links **Materialien**, dann die Bilder hineinziehen oder **Dateien wählen**. Bilder mehrerer Materialien auf einmal gehen auch |
| 2 | Einfärben | **Einfärben** und **Helligkeit**, **Originalfarbe** nimmt beides zurück |
| 3 | Ganzes Gebäude | Bausatz öffnen, unter *Materialien* je Teil eins wählen |
| 4 | Ein Modul | Modul am Haus anklicken, dann dort wählen. Das zählt mehr als das ganze Gebäude |
| 5 | **An Unreal übergeben** | Die Materialien kommen von allein mit |

![Das Material auf den Wänden eines Hauses](bilder/studio-material-am-haus.jpg)

## Jedes Teil hat seine Auswahl

Steht unter dem Namen noch eine Oberfläche, ist das Teil daraus gemacht, zum Beispiel *Fensterrahmen* aus *Blech*.

![Halle mit Klinker an der Wand und einem blauen Duplikat am Fensterrahmen](bilder/studio-material-teile.jpg)

| Auswahl | Was dazugehört |
|---|---|
| Nur die Oberfläche, z. B. *Backstein* | Wand und alles, was keinen eigenen Namen hat |
| *Laibung* | Die Mauer seitlich im Fenster- und Türloch |
| *Fensterrahmen*, *Fensterbank und Einfassung*, *Fensterläden* | Je eigene Auswahl, auch wenn die Oberfläche dieselbe ist |
| *Türrahmen*, *Torrahmen*, *Türstufe*, *Vordach*, *Ladenschild* | Ebenso |
| *Balkon*, *Balkongeländer*, *Fachwerk* | Ebenso |
| Name aus Blender | Jedes Material aus Blender, das du selbst benannt oder dupliziert hast |

**Standard (eingebaut)** ist das Aussehen, das das Spiel selbst mitbringt. Seine Farbe wechselt von Haus zu Haus.

> Bausätze, die vor dieser Aufteilung entstanden sind, zeigen die eingebauten Teile weiter zusammen. Ein neuer Bausatz aus *Eingebaut* hat sie getrennt.

## Andere Farbe, gleiche Bilder

**Material duplizieren** legt eine Kopie mit eigener Farbe, Helligkeit und Größe an. Unreal erkennt gleiche Bilder am Inhalt und legt sie nur einmal an, auch wenn du dieselben PNGs noch einmal importierst.

| Ich will … | Weg |
|---|---|
| Dieselben Texturen in anderer Farbe | Material duplizieren |
| Denselben Bausatz mit anderen Materialien | Im Bausatz **Kopie anlegen**, dort andere wählen. Der *Anteil* regelt, wie oft jeder vorkommt |
| Andere Größe oder Gebäudeart merken | **Als Variante merken**. Materialien gelten für alle Varianten |

## Die drei Bilder

Vorlage *Unreal Engine (Packed)* in Substance Painter, als PNG.

| Endung | Inhalt | Fehlt das Bild |
|---|---|---|
| `_BaseColor` | Farbe | Nur die eingestellte Farbe |
| `_Normal` | Normal Map, DirectX | Glatte Fläche |
| `_OcclusionRoughnessMetallic` | Rot Schatten, Grün Rauheit, Blau Metall | Matt, kein Metall |

## Einstellungen

| Einstellung | Wirkung | Standard |
|---|---|---|
| Einfärben | Legt eine Farbe über die BaseColor, Weiß ändert nichts | Weiß |
| Helligkeit | 20 bis 400 %. Mehr hilft, wenn das Bild dunkel ist | 100 % |
| Ein Bild deckt | So groß ist eine Kachel auf Oberflächen des Spiels, zum Beispiel *Backstein* | 2 m |

| Teil | Was das Material benutzt |
|---|---|
| Eingebaute Oberfläche | Kacheln in Metern. Das Muster läuft über alle Module durch, nur bei Booten beginnt es an jedem Modul neu. Das Bild muss kachelbar sein |
| Fensterglas, Tür, Papierfenster | Ein Bild füllt die ganze Fläche, *Ein Bild deckt* wirkt nicht |
| Eigenes Material aus Blender | Die UVs des Modells, genau wie in Substance Painter |

Auf waagerechten Flächen wie Flachdach und Türstufe liegt das Muster nach Himmelsrichtung, nicht nach dem Haus, genau wie bei [eigenen Texturen](texturen.md).

Mit eigenem Material leuchten Fenster nachts nicht mehr, und Nässe und Schnee fehlen dort.

## Material oder eigene Texturen?

| Ich will … | Weg |
|---|---|
| Genau dieses Gebäude oder Modul ändern | Material im Gebäude-Studio |
| Alle Backsteinhäuser einer Region ändern | [Eigene Texturen](texturen.md) |

## In Unreal

| Was | Wo |
|---|---|
| Material | `/Game/BuildingKits/Materials/<Name>/MI_<Name>`, Vorlage `M_LW_Painted` |
| Texturen | `/Game/BuildingKits/Materials/_Textures`, jedes Bild einmal. Was kein Material mehr trägt, räumt das Plugin weg |
| Später umfärben | Im Studio ändern und das Material übergeben. Alle Gebäude mit ihm ändern sich mit |
| Im Spiel ansehen | `bcs.Towns.House <Bausatz>` stellt ein Probehaus vor die Kamera |

## Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| „Nicht erkannt“ | Dateiname endet nicht wie oben, oder es ist kein PNG. Beim offenen Material geht über **Ersetzen** jeder Name |
| Auswahl ist grau | Eingebaute Teile: erst *Eigenen Bausatz daraus machen* |
| Zwei Teile hängen an einer Auswahl | In Blender tragen sie dasselbe Material. Modul wählen, **Nur dieses Modul ändern** |
| Löschen ist grau | Ein Gebäude trägt das Material noch, es steht darüber |
| In Blender fehlt das Material | Blender zeigt die Oberflächen darunter. Die Zuweisung bleibt beim Zurückgeben erhalten |
| Unreal meldet „Material fehlt“ | Bausatz im Studio noch einmal übergeben |
| Von fern andere Farbe | Weit entfernte Häuser zeigen die ursprüngliche Oberfläche |

**Im Code:** `kit-app/src/paint.ts` und `painted.ts`, `kit-app/src/Materials.tsx`, `Content/Python/bcs_living_world/paint.py`, `painted` in `materials.py`. Dateien: `BuildingLibrary/Materials/<Name>` und `BuildingKits/Materials/<Name>`, Zuweisung im Feld `paint` von `kit.json`. Test: `kit-app/test/paint.test.mjs`.
