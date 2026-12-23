# 🛠️ Einrichtung

← [Alle Presets](../README.md)

Wie aus einem Preset eine fertige Klasse im Spiel wird. Wie die Klassen miteinander reden: [Verbindungen](verbindungen.md). Ein ganzes Schiff Schritt für Schritt: [Beispielprojekt ShipTest](beispielprojekt-shiptest.md).

## Ablauf

```mermaid
flowchart LR
    A["1 · Klasse anlegen<br/>App oder CLI"] --> B["2 · In Projekt<br/>schreiben"]
    B --> C["3 · Module in<br/>.Build.cs"]
    C --> D["4 · Bauen<br/>Development Editor"]
    D --> E["5 · Input-Assets<br/>(nur mit Tasten)"]
    E --> F["6 · In Blueprint<br/>einbauen"]
    F --> G["7 · Werte im<br/>Details-Panel"]
    G --> H["8 · Im Spiel prüfen<br/>bcs.‹Kurzname›.List"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,B,C,D,E,F,G,H s
```

| # | Schritt | Wo |
|---|---|---|
| 1 | Klasse anlegen: Name, Preset, Bausteine wählen | App (`pnpm dev`, im Editor *Tools > BaseClass Studio* verbinden) oder `pnpm bcs generate <projekt>.bcsproj` |
| 2 | **In Projekt schreiben** | App |
| 3 | Module in die `.Build.cs` eintragen (Tabelle unten) | IDE |
| 4 | Bauen, Konfiguration *Development Editor* | Visual Studio, Rider oder Xcode |
| 5 | Einmal die Input-Assets anlegen (nur Klassen mit Tasten) | Knopf *Create Input Assets* oder `bcs.<Kurzname>.CreateInput` |
| 6 | Komponente in einen Blueprint hängen bzw. Widget-Blueprint mit der Klasse als Elternklasse anlegen | Editor |
| 7 | Werte im Details-Panel einstellen | Editor |
| 8 | Im Spiel prüfen: `bcs.<Kurzname>.List`, `bcs.<Kurzname>.Debug 1` | Konsole (`^` bzw. `` ` ``) |

Der **Kurzname** ist der Klassenname ohne `Component`, `Widget`, `Actor`, `Content`, `Character` oder `Pawn`: aus `ShipMovementComponent` wird `ShipMovement`.

## Module in der `.Build.cs`

| Preset | Module |
|---|---|
| alle | `Core`, `CoreUObject`, `Engine` |
| mit Tasten (Schiffsbewegung, Terminal-Platz, Drohnenkamera, Spielfigur) | `InputCore`, `EnhancedInput`, `AssetRegistry` |
| Widgets (Terminal, Terminal-Inhalt, Anzeige) | `UMG`, `Slate`, `SlateCore`, `InputCore` |
| Weltsystem | `ProceduralMeshComponent`, `Json`, `Slate`, `SlateCore`, `InputCore` |

Fehlt ein Modul, baut das Projekt nicht. Die Fehlermeldung steht im Ausgabefenster der IDE, nicht im Log des Editors.

## Tasten

Alle Tasten sind generierte **Input Actions** und **Mapping Contexts** ([Preset-System › Eingaben](../../04-preset-system.md#eingaben-input-actions)). Wer die Tasten bekommt, regelt die Priorität. Die höhere gewinnt.

| Priorität | Gruppe | Tasten | Aktiv |
|:-:|---|---|---|
| 0 | Spielfigur, Drohne an/aus | WASD, Maus, Leertaste, Shift, E · V | solange du die Figur bist |
| 1 | Schiff | W/S, A/D, R, X | am Terminal-Platz |
| 3 | Platz | E verlassen, Maus umsehen, Alt Mauszeiger | am Terminal-Platz |
| 4 | Drohne | Maus, Mausrad, Tab | Drohne fliegt |
| 5 | Drohne frei | WASD, Leertaste, Strg, Shift | freier Flug |
| 6 | Mauszeiger | Klick, Mausrad auf Bildschirme | am Platz mit Alt eingeschaltet |

Tasten änderst du in den generierten Assets unter `Content/BaseClassStudio/Input/`. Vorhandene Assets werden nie überschrieben. Fehlen sie, laufen eingebaute Ersatz-Assets mit denselben Tasten und eine Warnung steht im Log.

## Wenn etwas nicht klappt

| Problem | Prüfen |
|---|---|
| Projekt baut nicht | Module in der `.Build.cs` (Tabelle oben). Meldung im Ausgabefenster der IDE |
| Build bricht in einer erzeugten Klasse ab, der Editor startet deshalb nicht | Tool aktualisieren, dann ohne App und Editor neu erzeugen: `pnpm bcs generate "<Projekt>/<Projekt>.bcsproj" --out "<Projekt>/Source/<Modul>/<Ordner>"`. Danach `pnpm unreal build` |
| Keine Tasten | Input-Assets angelegt? `EnhancedInput` in der `.Build.cs`? `bcs.<Kurzname>.Input` zeigt aktive Gruppen |
| Klasse tut nichts | `bcs.<Kurzname>.List`: gefunden, an (`Enable`), online? |
| Zwei Klassen reden nicht | [Verbindungen](verbindungen.md): selber Actor? Feldname gleich? |

Mehr pro Preset steht jeweils unter *Wenn etwas nicht klappt* auf den Setup-Seiten im Ordner `details/`.
