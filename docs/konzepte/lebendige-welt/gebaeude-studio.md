# Gebäude-Studio

[Übersicht](README.md) · gehört zu: [Orte und Häfen](orte-und-haefen.md) · verwandt: [Eigene Materialien](materialien.md), [Eigene Gebäude aus Blender](eigene-gebaeude.md), [Echte Häuser](echte-haeuser.md), [Kaimauern](kaimauern.md)

> **Die Idee:** Eine App wie ein Ordnerfenster, nur mit einer 3D-Vorschau statt Ordnersymbolen. Von hier geht es mit einem Klick nach Blender und mit einem zweiten nach Unreal.

![Alle Bausätze als 3D-Vorschau](bilder/studio-bibliothek.jpg)

> Unter Windows geprüft: Bibliothek, Module in Blender 5.3 öffnen, geänderter Bausatz kommt in App und Spiel an. Unter macOS noch nicht ausprobiert.

## So läuft es

```mermaid
flowchart LR
    APP[Gebäude-Studio:<br/>ansehen, einstellen] -->|In Blender bearbeiten| BLENDER[Blender mit den<br/>gewählten Modulen]
    BLENDER -->|In die App übernehmen| APP
    APP -->|An Unreal übergeben| ORDNER[Ordner BuildingKits<br/>im Unreal-Projekt]
    ORDNER -->|liest der Editor<br/>von allein| SPIEL[Orte im Spiel]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class APP e
    class BLENDER,ORDNER s
    class SPIEL a
```

## Was alles drin ist

| Fach | Inhalt | Ersetzt im Spiel |
|---|---|---|
| Eingebaute Teile | Alles, woraus das Spiel Häuser und Bauwerke baut | |
| Hafen und Bauwerke | Kai, Steg, Kräne, Container, Lagerhalle, Tank, Silo, Laterne, 8 Wahrzeichen, 3 Hochhäuser, Boote und Boje | Dasselbe Bauwerk an jeder Stelle |
| Kaimauern | Die Mauer in Bauzonen | [Kaimauern](kaimauern.md) |
| Bekannte Gebäude | 15 echte Häuser aus Hamburg, von der Elbphilharmonie bis zum Fernsehturm | Genau dieses eine Haus |

![Hafen, Wahrzeichen, Hochhäuser und Boote](bilder/studio-bauwerke.jpg)

## Starten

| | Schritt | Was zu tun ist |
|---|---|---|
| 1 | Voraussetzung | Blender 4.2 oder neuer, dazu [Rust](https://rustup.rs) zum Bauen der App |
| 2 | Starten | Im Ordner des Repos `pnpm kits "<Pfad>/ShipTest.uproject"`. Beim ersten Mal wird die App gebaut, das dauert einige Minuten |
| 3 | Danach | `pnpm kits`, das Projekt ist gemerkt. `update-tool.mjs` baut die App mit |

Das Blender-Plugin bringt die App mit und richtet es beim ersten Öffnen selbst ein.

## Einen Bausatz bearbeiten

![Ein Bausatz mit Modulen, Varianten und Einstellungen](bilder/studio-bausatz.jpg)

| | Schritt | Was passiert |
|---|---|---|
| 1 | Kachel anklicken | Haus in 3D: drehen, zoomen, ein Modul am Haus anklicken |
| 2 | **Ein Haus**, **Straße**, **Modul** | Breite, Tiefe, Stockwerke, Gebäudeart und Zufall wirken sofort |
| 3 | **Als Variante merken** | Dieses Haus liegt unten unter *Varianten* |
| 4 | **In Blender bearbeiten** | Blender öffnet den Bausatz. Das gewählte Modul ist ausgewählt und im Bild |
| 5 | In Blender: **In die App übernehmen** | Taste **N**, Reiter **BCS**. Die App zeigt den neuen Stand nach ein bis zwei Sekunden |
| 6 | **An Unreal übergeben** | Der offene Editor liest ihn ein, nach Play erst, wenn es beendet ist |

**Eigene Materialien** aus Substance Painter legst du links unter *Materialien* an und wählst sie rechts je Teil: [so geht es](materialien.md). Varianten merken sich nur das Haus, Materialien gelten für den ganzen Bausatz.

Eingebaute Teile bleiben, wie sie sind. Die erste Änderung legt einen eigenen Bausatz an.

## Häuser ohne Blender verändern

![Eigene Geschosse in eigener Farbe, Dach mit Überstand](bilder/studio-geschosse.jpg)

| Was | Wo rechts in der App | Was passiert |
|---|---|---|
| Dach ragt über die Wand | *Bausatz › Dachüberstand* | Wirkt, sobald eine Hausseite frei ist. Beide Giebel sehen dann gleich aus, am Nachbarhaus endet das Dach davor oder ragt über das niedrigere. Fehlt der Regler, zuerst **Giebel mit Überstand ergänzen** |
| Reihenhäuser versetzt | *Bausatz › Versatz in der Reihe* | Jedes Haus steht so weit vor dem links daneben, mit Minus dahinter. Nach *Häuser je Treppe* fängt es von vorn an |
| Eigenes Erdgeschoss oder oberstes Geschoss | *Geschosse › … eigens gestalten* | Das Geschoss bekommt eigene Wände, Fenster und Ecken als Kopie. Danach gilt *Material* oder *Neue Farbe* für das ganze Geschoss |
| Modul löschen | Modul anklicken, **Modul löschen** | Die App sagt vorher, was dann dort steht. Auch Blender nimmt es beim nächsten Mal weg |

![Eine versetzte Reihe](bilder/studio-versatz.jpg)

Zählt ein Haus nur ein Stockwerk, gilt es als Erdgeschoss. Jeder alte Stand liegt danach in `BuildingLibrary/.trash`.

## Hafen und Bauwerke bearbeiten

![Der Hafen, wie das Spiel ihn aufstellt](bilder/studio-hafen.jpg)

Der Weg ist derselbe wie bei Häusern. Nur steht hier jedes Modul für ein ganzes Bauwerk.

| Regel | Was das heißt |
|---|---|
| Was fehlt, bleibt eingebaut | Ein Bausatz nur mit einem Kran tauscht nur den Kran |
| Mehrere Varianten | `CraneBig_A` und `CraneBig_B` wechseln sich ab, jede Stelle behält ihre |
| Region, Orte, Anteil | Gelten wie bei Häusern. In Bauzonen zählt der Name der Zone |
| Platz | *Prüfen* in Blender warnt, wenn etwas über den Platz des eingebauten Modells ragt |
| Hochhäuser | Ein Abschnitt ist 14 m hoch und wird gestapelt, *Dach* kommt obendrauf |

## Ein ganz neues Modul anlegen

![Neues Modul im Bausatz Hafen](bilder/studio-neues-modul.jpg)

| | Schritt | Was passiert |
|---|---|---|
| 1 | Bausatz öffnen, unten **+ Neues Modul** | Rechts erscheinen Platz, Name und Vorlage |
| 2 | **Platz** wählen | *Neues am Kai* für alles, was es im Hafen noch nicht gibt. Jeder andere Platz bekommt eine weitere Variante |
| 3 | **Anfangen mit** | Kasten in passender Größe oder Kopie eines vorhandenen Moduls |
| 4 | **In Blender bauen** | Das neue Modul ist ausgewählt und im Bild |
| 5 | **In die App übernehmen**, dann **An Unreal übergeben** | Wie bei jedem anderen Modul |

| *Neues am Kai* | Regel |
|---|---|
| Anzahl | Beliebig viele Module, jedes mit eigenem Namen |
| Vorderseite | +X, zum Wasser. Höhe 0 ist der Kai |
| Größe | Bis 22 × 38 m, *Prüfen* in Blender warnt ab einem Viertel darüber |
| Im Spiel | Kommt in Häfen und Docks dazu und ersetzt nichts. Region, Orte und Anteil gelten wie sonst |

> `bcs.Towns.Parts` zeigt im Log, welche Module der nächste Ort bekommt.

## Ein bekanntes Gebäude nachbauen

| | Schritt | Was passiert |
|---|---|---|
| 1 | Fach **Bekannte Gebäude**, Kachel anklicken | Die echte Form aus den Daten der Stadt |
| 2 | **In Blender bearbeiten** | Form als Drahtgitter und als Rohbau zum Weiterbauen |
| 3 | In Blender: **Haus ans Spiel übergeben** | Dein Modell steht statt des echten Hauses, in der App unter *Einzelne Häuser* |

Alle anderen echten Häuser gehen weiter über das Spiel: [Ein Haus in Blender nachbauen](echte-haeuser.md#ein-haus-in-blender-nachbauen).

## Was die Schilder bedeuten

| Schild | Bedeutung |
|---|---|
| Eingebaut | Gehört zum Spiel, nur ansehen oder kopieren |
| Echte Form | Bekanntes Gebäude ohne eigenes Modell |
| Nur hier | Noch nie an Unreal übergeben |
| Geändert | In Unreal liegt ein älterer Stand |
| In Unreal | Beide Seiten sind gleich |

## Wo alles liegt

| Ordner im Unreal-Projekt | Inhalt |
|---|---|
| `BuildingLibrary/<Bausatz>` | Die Bibliothek der App, auch halb fertige Bausätze |
| `BuildingLibrary/Materials/<Material>` | Eigene Materialien, für alle Bausätze |
| `BuildingLibrary/.trash` | Gelöschtes, lässt sich von Hand zurückholen |
| `BuildingKits/<Bausatz>` | Was an Unreal übergeben ist |
| `BuildingKits/Templates` | Formen echter Häuser für Blender |

Bausätze, die schon in `BuildingKits` liegen, erscheinen von allein in der App.

## Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| Blender wird nicht gefunden | Oben rechts auf den Projektnamen, dort den Pfad zu Blender eintragen |
| Blender ist offen, aber es öffnet sich ein zweites | Nur ein Blender, das die App gestartet hat, nimmt den Auftrag an. Das andere kann offen bleiben |
| Kein Überstand zu sehen | Ein Haus mit Nachbarn auf beiden Seiten behält den gewöhnlichen Giebel. Unter *Ein Haus* sind beide Seiten frei |
| „An Unreal übergeben“ ist grau | Darunter steht unter *Bausatz*, was fehlt |
| Nach der Übergabe ändert sich nichts | Play beenden, dann liest der Editor ein. Mehr unter [Eigene Gebäude](eigene-gebaeude.md#wenn-etwas-nicht-klappt) |

**Im Code:** `kit-app/` (Oberfläche `src/`, Module ohne Blender `src/Modules.tsx`, Hülle `src-tauri/`), `blender/bcs_building_kit/studio.py`, `scripts/kits.mjs`. Die Regeln für Häuser stehen in `rules.json`, `layout.py`, `layout.ts` und `HouseLayout.h`; `pnpm test` vergleicht alle. Welche Bauwerke es gibt, steht in `scripts/lib/builtin-kits.mjs`, die bekannten Gebäude liest `scripts/lib/known-houses.mjs`.
