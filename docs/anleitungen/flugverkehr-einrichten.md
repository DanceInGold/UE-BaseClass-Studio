# Anleitung: Flugverkehr einrichten

Am Ende fliegen Flugzeuge sichtbar von der Hauptbasis zu anderen Basen: **Start → Steigflug → Reiseflug → Anflug → Landung**. Geplant und gestartet werden die Flüge an einem **Tower-Terminal**. Die Schritte sind auf Windows und macOS gleich.

## Überblick

| Klasse | Preset | Grundtyp | Aufgabe |
|---|---|---|---|
| `AirportComponent` | Flughafen | Actor Component | an jeder Basis: findet Flughäfen und Landebahnen |
| `Aircraft` | Flugzeug | Actor | das Flugzeug, fliegt die Phasen selbst |
| `TerminalTowerContent` | Terminal-Inhalt (*Inhalt: Tower*) | User Widget | Flüge planen, Warteschlange mit Wartezeit |

```mermaid
flowchart LR
    subgraph H["Hauptbasis: BP_MainBase"]
        HA[AirportComponent<br/>bMainBase an]
        M1[SM_Airport_North<br/>Runway_09, Runway_27]
        M2[SM_Airport_South<br/>Runway_01]
    end
    subgraph O["andere Basis: BP_Airport_East"]
        OA[AirportComponent]
        M3[Mesh mit Runway_27]
    end
    T[🗼 WBP_Tower] -- liest Bahnen --> HA & OA
    T -- spawnt --> F[✈️ BP_Aircraft]
    F -- landet auf --> M3
```

## 1. Klassen erzeugen

App starten (`pnpm dev` oder Desktop-App), im Editor unter **Tools > BaseClass Studio** verbinden und anlegen:

| Klassenname | Preset | Bausteine |
|---|---|---|
| `AirportComponent` | Flughafen | alle drei bleiben an |
| `Aircraft` | Flugzeug | beide bleiben an |
| `TerminalTowerContent` | Terminal-Inhalt | *Inhalt: Kontaktkarte* **aus**, *Inhalt: Tower (Flugverkehr)* **an** |

Beim `Aircraft` zeigt *Funktionen* den Graphen **Flugprofil**: Balken unten = Etappen mit ihrer Länge, obere Punkte = Höhe, grüne Punkte = Tempo an frei gewählten Stellen, **+** fügt eigene Etappen ein. Die Standardwerte passen für den Anfang, ändern kannst du sie jederzeit ([Flugprofil](../presets/aircraft/details/flugprofil.md)).

Dann **In Projekt schreiben**.

## 2. Build.cs und bauen

| Module | Nötig für |
|---|---|
| `Core`, `CoreUObject`, `Engine` | alles (stehen schon drin) |
| `UMG`, `Slate`, `SlateCore`, `InputCore` | den Tower (hat jedes Projekt mit Terminal schon) |

Editor schließen und bauen:

- **Windows:** `.sln` in Visual Studio oder Rider, *Development Editor*, *Build*.
- **macOS:** Rechtsklick auf die `.uproject` > *Generate Xcode Project*, Schema `<Projekt>Editor`, *Build*.

## 3. Landebahnen als Sockets

Im **Static Mesh Editor** jedes Flughafen-Meshes (*Window > Socket Manager*):

1. Pro Bahn einen Socket an den **Anfang** der Bahn setzen, Name `Runway_…` (z. B. `Runway_09`).
2. Den Socket so drehen, dass sein **roter X-Pfeil entlang der Bahn** zeigt, in Start- und Landerichtung.
3. Das Mesh-Asset so benennen, dass `Airport` im Namen steht (z. B. `SM_Airport_North`).

> Kommt das Mesh aus Blender und die Sockets sind gedreht: später einfach `RunwayAxis` am Component umstellen (Schritt 9 zeigt, wie du es siehst).

## 4. Hauptbasis

1. Den **Manager-Actor** der Hauptbasis öffnen (z. B. `BP_MainBase`).
2. *Add* > `AirportComponent`.
3. Im Details-Panel unter **Airport**: `bMainBase` **an**.

Alle Static Meshes des Actors mit `Airport` im Namen sind jetzt Flughäfen, alle ihre `Runway…`-Sockets Bahnen. Andere Gebäude im Actor stören nicht.

## 5. Andere Basen

1. Flughafen-Actor der Basis öffnen (z. B. `BP_Airport_East`, ein Mesh mit einem `Runway_…`-Socket).
2. *Add* > `AirportComponent`. `bMainBase` bleibt **aus**.

Heißt das Mesh nur `StaticMeshComponent`, reicht es, wenn der **Actor** `Airport` im Namen hat.

## 6. Flugzeug-Blueprint

1. *Blueprint Class* `BP_Aircraft` mit Elternklasse `Aircraft`.
2. Dein Flugzeug-Mesh **unter `FlightRoot`** hängen, **Nase entlang X** (roter Pfeil).
3. Steht es nach dem Landen zu tief oder zu hoch: `GroundOffset` unter *Aircraft › Landing*.
4. Später das Flugprofil im Graphen geändert und neu geschrieben: im Blueprint unter *Aircraft › Profile* **Reset to default** klicken, dann gelten die Werte aus dem Graphen.

## 7. Erster Test ohne Tower

1. `BP_Aircraft` irgendwo in den Level ziehen.
2. Details-Panel, **Aircraft › Route**: `StartAirport` = `BP_MainBase`, `DestinationAirport` = `BP_Airport_East`, `bStartOnBeginPlay` an.
3. **Play**, Konsole öffnen (`^` bzw. `` ` ``) und eingeben:

```text
bcs.Airport.Debug 1
bcs.Aircraft.Debug 1
```

Du siehst jede Bahn als Pfeil, über dem Flugzeug Phase, Geschwindigkeit und Höhe, eine gelbe Linie zum Steuerpunkt und einen orangen Ball am Beginn des Endanflugs.

Mit `bcs.Aircraft.Screen 1` stehen zusätzlich alle Werte aus *Aircraft › State* oben links im Viewport, also das, was das Details-Panel zeigt. Dauerhaft pro Flugzeug: `bPrintStateOnScreen` unter *Debug*.

## 8. Tower-Terminal

1. *Widget Blueprint* `WBP_Tower` mit Elternklasse `TerminalTowerContent`. Layout **leer** lassen.
2. *Class Defaults* > **Tower**: `AircraftClass` = `BP_Aircraft`.
3. Anzeigen, eine der beiden Arten:
   - **im Terminal:** `WBP_Tower` als Inhalt in ein Fenster deines Terminals (`Windows` › `Contents`),
   - **allein zum Testen:** im Level Blueprint *Event BeginPlay* > *Create Widget* (`WBP_Tower`) > *Add to Viewport*, dazu *Set Show Mouse Cursor* (an) und *Set Input Mode Game and UI*.
4. **Play**. Mit `<` und `>` Startflughafen, Startbahn und Ziel wählen, mit `-` und `+` die Wartezeit, dann **Add flight**. Mehrere Flüge anlegen, dann **Run**.

Ohne Maus geht es auch über die Konsole: `bcs.TerminalTower.AddFlight 5` und `bcs.TerminalTower.Flights run`.

Alle fliegenden Flugzeuge mit Tempo, Höhe und Ziel zeigt die [Flugzeugliste](../presets/terminal_content/details/flugzeugliste.md) in einem eigenen Fenster.

## 9. Schalter am Flugzeug

Unter **Aircraft › Switches** in `BP_Aircraft`:

| Schalter | An (Standard) | Aus |
|---|---|---|
| `bAlignToRunway` | richtet sich auf die Zielbahn aus, setzt gerade auf | fliegt direkt zum Zielflughafen-Actor |
| `bNeedsStartAirport` | startet von einer Bahn | spawnt in der Luft (Warenimport) |
| `bNeedsDestination` | landet auf dem Zielflughafen | fliegt weg, ohne zu landen (Warenexport) |

Von selbst fliegen Helikopter oder Flugzeuge von einer Nebenbasis zur Hauptbasis, wenn dort `FlightClass` gesetzt ist: [Zufällige Flüge](../presets/airport/details/zufaellige-fluege.md).

Am Flughafen unter **Airport › Auto Detection**: `bAutoRescan` an liest Flughäfen und Bahnen laufend neu ein, wenn der Spieler ausbaut. Aus: einmal beim Start.

## 10. Effekte an den Landebahnen (optional)

Dampf, Wasser oder eine Klappe beim Start, je Gruppe von Landebahnen: [Beispiel Flughafen der Effekt-Komponente](../presets/effect/details/beispiel-flughafen.md).

## Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| Tower zeigt *No airport found* | `bcs.Airport.List`: Steht das Mesh als *no airport* da, passt der Name nicht. Hat es `Runway…`-Sockets? |
| Tower zeigt *(no main base marked)* | an der Hauptbasis `bMainBase` an |
| Tower zeigt *Set Aircraft Class* | `AircraftClass` in `WBP_Tower` setzen |
| Pfeil einer Bahn zeigt quer oder nach oben | `RunwayAxis` am `AirportComponent` auf Y, Z, -X … stellen, bis der Pfeil entlang der Bahn liegt |
| Flugzeug bleibt stehen | `bcs.Aircraft.List`: Phase `idle`? Warnung im Log sagt, was fehlt (z. B. keine Startbahn) |
| Mesh bewegt sich nicht mit | Mesh liegt nicht unter `FlightRoot` |
| Flugzeug kreist vor der Bahn | *FinalApproach* im Graphen länger ziehen oder `TurnRate` höher |
| Flugzeug fliegt nicht wie im Graphen | im Blueprint unter *Aircraft › Profile* **Reset to default** |

Mehr Details: [Flughafen](../presets/airport/README.md), [Flugzeug](../presets/aircraft/README.md), [Tower](../presets/terminal_content/details/tower.md).
