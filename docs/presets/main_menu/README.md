# ⚓ Hauptmenü und Speichern

> Das Hauptmenü zeigt das eigene Schiff auf See, bei Uhrzeit und Wetter des Spielstands. Auf *Weiterspielen* fliegt die Kamera dorthin zurück, wo man stand.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `main_menu` | Actor | `MainMenuActor` | `MainMenu` | 🔴 | `UMG`, `Slate`, `SlateCore`, `InputCore`, `EnhancedInput`, `AssetRegistry` |

🔴 Ein Menü und ein Spielstand für den ersten Spieler. Das Spiel läuft im Menü weiter.

## Was es macht

- **Kein eigenes Menü-Level:** einmal ins Level setzen, das Schiff im Hintergrund ist das echte.
- **Gleiches Wetter:** der Spielstand ist schon geladen, bevor das Bild erscheint. Beim Losspielen ändert sich nichts.
- **Kamerafahrt:** vom Menü über das Schiff von hinten in die Augen der Spielfigur, das Schiff bleibt dabei im Bild. Aufbauten weicht sie nach oben aus.
- **Hafen:** wer dort speichert und beendet, findet das Schiff beim nächsten Start stehend am Pier.
- **Aus dem laufenden Spiel** (Taste `P`) wechselt nur die Perspektive, das Schiff bleibt, wo es ist.

## So funktioniert es

```mermaid
flowchart LR
    ST([Level startet]) --> L["schwarzes Bild:<br/>Spielstand laden<br/>mm_save"]
    L --> H{Im Hafen<br/>gespeichert?}
    H -- ja --> P["Schiff steht<br/>am Pier"]
    H -- nein --> S["Schiff fährt,<br/>wo es war"]
    P --> M["⚓ Menü<br/>feste Perspektive"]
    S --> M
    M -- Weiterspielen --> F[Kamerafahrt] --> G([Spiel])
    G -- "Taste P" --> M
    M -- "Speichern<br/>und beenden" --> E([Ende])

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class ST,L,H,P,S,M,F,G,E s
```

| Frage | Antwort |
|---|---|
| Erster Start ohne Spielstand? | Das Schiff fährt vom Startplatz des Levels los, der Knopf heißt *Spielen* |
| Läuft das Spiel im Menü weiter? | Ja. Das Schiff nimmt solange keinen Schaden und hält vor Land an |
| Wann ist das Schiff im Hafen? | Höchstens 1000 m bis zu einem Liegeplatz und höchstens 6 kn, beim Speichern |
| Das Schiff hängt im Level über dem Wasser? | Es startet auf dem Wasser, alle an Bord kommen mit |
| Was, wenn es auf See stand? | Im Startmenü fährt es gleich in langsamer Fahrt. Danach bekommt es seine alten Befehle zurück |

## Kompatible Presets

```mermaid
flowchart LR
    me((⚓ Hauptmenü))
    sm[🚢 Schiffsbewegung] <-- "Fahrt, Fahrhebel, Ruder" --> me
    hp[❤️ Lebenspunkte] <-- "Zonen, Schutz im Menü" --> me
    wo[🌍 Weltsystem] -- "Schiff, Karte, Land voraus" --> me
    lw[🌦️ Lebendige Welt] <-- "Uhrzeit, Wetter, Meer, Kai" --> me
    crew[🧍 Spielfigur] -- "Platz und Blick" --> me
    own[deine Blueprints] <-. "GetSaveState" .-> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class sm,hp,wo,lw,crew partner
    class own optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🚢 Schiffsbewegung](../ship_movement/README.md) | fährt im Menü, speichert Fahrt, Fahrhebel und Ruder | nichts. **Ohne** sie steht das Schiff im Menü |
| [❤️ Lebenspunkte](../health/README.md) | speichert Leben und Panzerung jeder Zone, kein Schaden im Menü. Zerstört: kein Speichern | nichts |
| [🌍 Weltsystem](../world/README.md) | nennt das Schiff, wartet auf die Karte, prüft Land voraus | nichts. **Ohne** es hält das Schiff nicht vor Land |
| [🌦️ Lebendige Welt](../../konzepte/lebendige-welt.md) | Uhrzeit, Wetter, Meer, Nässe und Schnee. Kai der Hafenstädte als Liegeplatz | nichts |
| [🧍 Spielfigur](../crew_character/README.md) | Platz auf dem Deck und Blickrichtung | nichts |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Blick und Kamerafahrt** `mm_core` | ✓ | Menü beim Start und per Taste, `OpenMenu`, `PlayGame`, `QuitToDesktop`, `GetMenuState`, `MoveShipWithCrew`, Events `OnMenuOpened`, `OnMenuClosed` |
| **Knöpfe und Texte** `mm_widget` | ✓ | fertiges Menü für Maus, Tastatur und Gamepad, alle Texte änderbar, eigenes Widget möglich |
| **Speichern und Laden** `mm_save` | ✓ | `SaveGameNow`, `LoadGameNow`, `StartNewGame`, `DeleteSavedGame`, `HasSavedGame`, Events `OnGameLoaded`, `OnGameSaved` |
| **Im Hafen am Pier liegen** `mm_harbor` | ✓ | `FindShipBerth`, `IsShipInHarbour`, `DockShipNow` |
| **Debug und Konsolenbefehle** `mm_debug` | ✓ | `LogMainMenu()`, Befehle unten, CVar `bcs.MainMenu.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| gleich ins Spiel, Menü nur per Taste | `bStartWithMenu` (an) aus | *Menu* |
| ein bestimmtes Schiff im Bild | `MenuShip` (leer = wird gefunden) | *Menu*, am Actor im Level |
| auch im Menü Schaden nehmen | `bProtectShipInMenu` (an) aus | *Menu* |
| länger auf Karte und Spielstand warten | `LongestLoadTime` (10 s) | *Menu* |
| die Kamerafahrt schneller oder als Schnitt | `FlightTime` (4 s, 0 = Schnitt) | *Menu › Camera* |
| eine andere Perspektive | `ViewAngle` (35°, 0 = von vorn), `ViewDistance` (1,5) und `ViewHeight` (0,12) in Schiffslängen, `ViewFOV` (50°) | *Menu › Camera* |
| die Perspektive selbst setzen | Szenen-Komponente im Schiff mit dem *Component Tag* `BcsMenuView` | Schiff-Blueprint |
| dass das Schiff im Menü steht | `bSailInMenu` (an) aus | *Menu › Ship* |
| schneller im Menü fahren | `MenuThrottle` (0,25) | *Menu › Ship* |
| nicht vor Land anhalten | `bStopBeforeLand` (an) aus | *Menu › Ship* |
| Titel und Knöpfe umbenennen | `TitleText`, `PlayText`, `ContinueText` und weitere | *Menu › Texts* |
| andere Farben | `MenuAccentColor`, `MenuTextColor` | *Menu › Look* |
| ein eigenes Widget | `MenuWidgetClass` ([so geht's](details/einrichten.md#eigenes-widget)) | *Menu › Look* |
| mehrere Spielstände | `SaveSlotName` (`BcsSave`) | *Menu › Save* |
| immer frisch starten | `bLoadOnStart` (an) aus | *Menu › Save* |
| früher oder später als „im Hafen“ gelten | `HarbourRange` (1000 m), `HarbourSpeed` (6 kn) | *Menu › Harbour* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.MainMenu.List [Filter]` | Zustand, Schiff, Liegeplatz und alles, was gespeichert wird, mit Wert |
| `bcs.MainMenu.Open`, `bcs.MainMenu.Play` | Menü öffnen, Kamera zurückfliegen lassen |
| `bcs.MainMenu.Save`, `bcs.MainMenu.Load` | sofort speichern, Level mit dem Spielstand neu öffnen |
| `bcs.MainMenu.New` | Spielstand löschen und von vorn anfangen |
| `bcs.MainMenu.Dock` | Schiff an den nächsten Liegeplatz setzen |
| `bcs.MainMenu.Input`, `bcs.MainMenu.CreateInput` | Tasten prüfen, Input-Assets anlegen |
| `bcs.MainMenu.Debug 1` | türkis: Menü-Kamera (nur im Spiel), grün: nächster Liegeplatz, Linie zum Bug |

Pro Instanz `bDrawDebug`, aus Blueprints `LogMainMenu()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Einrichten und testen](details/einrichten.md) | vom Preset zum Menü, Prüfliste, eigenes Widget, Fehlersuche |
| [Speichern](details/speichern.md) | was im Spielstand steht, eigene Klassen und Blueprints mitspeichern |
| [Im Hafen anlegen](details/hafen.md) | Kai der Hafenstädte, eigene Liegeplätze |

<details>
<summary>💡 Ideen für später</summary>

- Munition, Aufgaben, Gegner und Zonen mitspeichern.
- Seite für Optionen: Grafik, Ton, Tasten.
- Mehrere Spielstände zur Auswahl, mit Datum und Bild.

</details>
