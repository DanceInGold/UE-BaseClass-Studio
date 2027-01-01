# Eigene Texturen für Häuser

[Übersicht](README.md) · gehört zu: [Orte und Häfen](orte-und-haefen.md) · verwandt: [Eigene Gebäude aus Blender](eigene-gebaeude.md), [Eigene Materialien](materialien.md) für einzelne Gebäude

> **Die Idee:** Du legst kachelbare Bilder in einen Ordner je Oberfläche, zum Beispiel *Backstein*. Jedes Haus sucht sich davon eins aus, das in seine Region passt. Neu bauen musst du nichts.

## So läuft es

```mermaid
flowchart LR
    BILD[Deine Bilder] --> ORDNER[Ordner<br/>Oberfläche / Region]
    ORDNER -->|liest der Editor<br/>von allein| SATZ[Alle Sätze]
    SATZ --> FILTER{Passt Oberfläche<br/>und Region?}
    FILTER -->|mehrere| WUERFEL[Jedes Haus<br/>nimmt fest einen]
    FILTER -->|keiner| RECHNEN[Oberfläche wird<br/>gerechnet wie bisher]
    WUERFEL --> NASS[Dazu Schmutz,<br/>Nässe, Schnee]
    RECHNEN --> NASS

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class BILD,ORDNER e
    class SATZ,FILTER s
    class WUERFEL,RECHNEN,NASS a
```

| | Schritt | Was zu tun ist |
|---|---|---|
| 1 | Ordner öffnen | Im Editor *Tools › Eigene Texturen für Häuser*. Für jede Oberfläche liegt dort ein Ordner |
| 2 | Bilder ablegen | Direkt in den Ordner für alle Regionen, in einen Unterordner für eine |
| 3 | Warten | Nach ein paar Sekunden liest der Editor sie ein, nach Play erst, wenn es beendet ist |

```text
<Projekt>/BuildingKits/Textures/
 ├─ Backstein/
 │   ├─ Ziegel_BaseColor.png          überall
 │   └─ Nordeuropa/
 │       ├─ Klinker_BaseColor.png     nur in Nordeuropa
 │       ├─ Klinker_Normal.png
 │       ├─ Klinker_Roughness.png
 │       └─ Klinker_Metallic.png
 └─ Dachziegel/
     └─ Rot_3m_BaseColor.png          eine Kachel ist 3 m groß
```

In Nordeuropa nimmt ein Backsteinhaus dann *Ziegel* oder *Klinker*, überall sonst *Ziegel*.

## Regeln

| Was | Wert |
|---|---|
| Nötig | Nur BaseColor. Ohne Normal ist die Fläche glatt, ohne Roughness matt, ohne Metallic kein Metall |
| Formate | PNG, JPG, TGA, BMP. Endungen wie bei ambientCG und Poly Haven gehen auch (`Color`, `diff`, `NormalGL`, `Metalness`) |
| Größe einer Kachel | 2 m, sonst im Namen: `Klinker_3m_BaseColor.png` |
| `Bunt` im Namen | Das Haus färbt den Satz in seiner eigenen Farbe, bei Putz, Holzbrettern und Lackholz. Dafür die Textur hell und grau anlegen |
| Normal | Wie in Unreal (DirectX). `NormalGL` wird umgerechnet |
| Anzahl | Bis 64 Sätze |
| Auflösung | Bis 12 Sätze 2048 Pixel, darüber 1024. So bleibt es unter 200 MB Grafikspeicher |

| Oberflächen | |
|---|---|
| Wände | Backstein, Naturstein, Putz, Holzbretter, Beton, Sockelstein |
| Dächer | Dachziegel, Schiefer, GlasierteZiegel, Blech, Flachdach, Kupfer |
| Teile daran | DunklesHolz, Lackholz, Zierleiste, Weiss |

**Regionen:** Nordeuropa, England, Mittelmeer, Skandinavien, Ostasien, Orient, Tropen, Amerika.

Glas, Türen, Lampen und Markisen bleiben gerechnet, sonst fehlt nachts das Licht. Module aus Blender benutzen die Texturen auch, wenn ihr Material eine *Oberfläche des Spiels* ist.

## Selbst ansehen

| Befehl | Zeigt |
|---|---|
| `bcs.Towns.Textures` | Wie viele Sätze da sind, wie `LogOwnTextures()` |
| `bcs.Towns.Textures 0` | Gerechnete Oberflächen zum Vergleich, `1` wieder die eigenen. Aus Blueprint `ShowOwnTextures` |

## Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| Fenster *Nicht alle Texturen sind angekommen* | Es nennt Datei und Grund, meist ein Ordner mit falschem Namen |
| Es ändert sich nichts | Läuft Play noch? Erst beenden. Im Log steht *BCS house textures* mit allen Sätzen |
| Muster zu groß oder zu klein | Größe in Metern in den Namen schreiben |
| Kanten zwischen den Kacheln | Das Bild ist nicht kachelbar |

## Annahmen, die sich ändern lassen

| Frage | So ist es jetzt | Ändern |
|---|---|---|
| Je Modul (Wand, Dach) oder je Oberfläche? | Je Oberfläche, entschieden von Thies am 28.12.2026. So bekommt ein Fenster-Modul die Wandtextur nur auf der Wand | `SURFACES` in `textures.py` |
| Überall und Region gemischt? | Beide stehen zur Auswahl | `fitting` in `textures.py` |
| Hochhäuser im Stil Modern? | Zählen zur Region der Stadt | `PackRegion` in `TownPlanner.h` |

**Im Code:** `Content/Python/bcs_living_world/textures.py`, `hlsl/surface.hlsl`, `BuildSurfaceTextures` in `BcsLivingWorldEditorLibrary.cpp`. Test: `scripts/test/house-textures.py`.
