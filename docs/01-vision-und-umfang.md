# 01 Vision und Umfang

## Ziel

Wer in Unreal Engine Spielsysteme baut, schreibt immer wieder dieselben Grundgerüste: ein Component mit Zustand, ein paar Properties mit den richtigen `UPROPERTY`-Spezifizierern, ein Event, ein Timer, eine Suche nach Actors mit Tag, eine Replikation. **UE BaseClass Studio** nimmt diese Arbeit ab.

Das Tool liefert **Themen-Presets**, deren Funktionen breit vorgedacht sind, aber nur dann im Code landen, wenn man sie aktiviert. Es kennt das Projekt durch eine **Workspace-Analyse** und kann dadurch Klassen miteinander verbinden: Ein Radar gibt Werte aus, ein Radar-Display liest sie, ein Geschütz entscheidet anhand der Radar-Daten, ob es zielt.

## Leitgedanken

1. **Alles vorgedacht, nichts aufgezwungen.** Jede Funktion eines Presets ist einzeln an- und abschaltbar. Was aus ist, erzeugt keinen Code.
2. **Schnittstellen statt Verdrahtung von Hand.** Klassen geben Daten über generierte Structs und Events aus. Andere Klassen wählen die Quelle aus dem analysierten Projekt.
3. **Der erzeugte Code gehört dir.** Die generierte Base darf das Tool jederzeit überschreiben, deine Unterklasse nie.
4. **Struktur in C++, Verhalten in Blueprints.** Presets liefern Daten, Zustände und Events. Spielspezifisches Verhalten verfeinerst du in Blueprint oder in deiner Unterklasse.
5. **Erweiterbar über Daten.** Presets sind Dateien. Neue Presets brauchen keinen neuen Build von Plugin oder App.

## Zielgruppe

- Solo-Entwickler und kleine Teams, die in UE 5.8 mit C++ und Blueprints arbeiten.
- Leute, die C++ lesen können, aber nicht jedes Boilerplate-Detail auswendig wissen wollen.
- Designer, die über die App Klassen zusammenstellen und an Programmierer übergeben.

## Beispiel: Schiff mit Radar, Geschütz und Display

```mermaid
flowchart LR
    subgraph BP_PlayerShip
        R[URadarComponent<br/><i>Preset Radar</i>]
        T[UTurretComponent<br/><i>Preset Waffe</i>]
        E[UPowerCoreComponent<br/><i>Preset Energie</i>]
    end
    D[URadarScreenWidget<br/><i>Preset Anzeige, Eltern von WBP_RadarScreen</i>]
    X((Actors mit Tag „Enemy“))

    X -. "Ziele mit Tag finden" .-> R
    R -- "FRadarData: ContactCount, NearestDistance" --> D
    R -- "FRadarData → Entscheidung: zielen?" --> T
    E -- "FPowerCoreData: AvailablePower" --> R
    E -- "AvailablePower" --> T
```

1. Im Preset **Radar** sind „Kontakte erfassen“ und „Ziele mit Tag finden“ aktiv. Den Tag `Enemy` schlägt die Workspace-Analyse vor, weil er auf `BP_EnemyFrigate` und `BP_EnemyFighter` gesetzt ist.
2. Das Tool erzeugt `FRadarData` mit `ContactCount` und `NearestDistance` sowie das Event `OnRadarDataChanged`.
3. Das Widget mit Preset **Anzeige** liest `FRadarData` vom Radar auf dem eigenen Schiff und zeigt die Werte an.
4. Das Geschütz mit Preset **Waffe** nutzt „Entscheidung nach Werten“: Wenn `ContactCount > 0`, wechselt es in den Modus „Aktiv“ und richtet sich aus.
5. Das Plugin hängt Radar und Geschütz als Components an `BP_PlayerShip`, das Geschütz an `TurretMount_L`.

## Umfang der ersten Version

**Drin:**

- Acht Presets: Radar, Waffe, Navigation, Antrieb, Energie, Anzeige, Lebenspunkte und Schaden, Leer.
- Systembasis und sechs allgemeine Bausteine (siehe [Systembasis und allgemeine Bausteine](presets/_gemeinsam/bausteine.md)).
- Grundtypen Actor, Actor Component, Scene Component, User Widget.
- Workspace-Analyse für Blueprints, Components, Widgets, Tags, Level und C++-Properties.
- Generieren mit Base plus eigener Klasse, Dateien ins Projekt schreiben, Build anstoßen, Component an Blueprint hängen.

**Bewusst nicht (vorerst):**

- Freie Logik zusammenklicken. Das wäre ein zweites Blueprint-System (siehe [Grenzen](09-grenzen-und-risiken.md)).
- Blueprint-Variablen direkt aus C++ lesen. Geht technisch nicht ohne Umweg.
- Eigener Preset-Editor in der App. Kommt in einem späteren Meilenstein, bis dahin werden Preset-Dateien von Hand gepflegt.
- Multiplayer als Ziel. Presets sind aber gekennzeichnet, ob sie multiplayerfähig sind, und der Baustein „Replikation“ bleibt optional verfügbar.
- Laufzeit-Abhängigkeit: Das Plugin ist reines Editor-Werkzeug. Der erzeugte Code braucht es zur Laufzeit nicht.
