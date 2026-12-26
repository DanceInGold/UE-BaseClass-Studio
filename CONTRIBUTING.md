# Mitmachen

Danke, dass du helfen willst. Generator, Katalog und Offline-App stehen (Meilenstein 1). Besonders wertvoll sind gerade **Ideen für Presets und Funktionen** und Rückmeldungen, ob der erzeugte Code in echten Projekten kompiliert. Wie man das Repo baut und testet: [Entwicklung](docs/11-entwicklung.md).

## Wege zum Beitragen

| Du willst … | Dann … |
|---|---|
| ein neues Preset oder eine Funktion für ein bestehendes Preset vorschlagen | Issue mit der Vorlage „Preset oder Funktionsbaustein vorschlagen“ |
| einen Fehler melden | Issue mit der Vorlage „Fehler melden“ |
| eine Fähigkeit für Tool, App oder Plugin vorschlagen | Issue mit der Vorlage „Funktion vorschlagen“ |
| Code oder Doku ändern | Fork, Branch, Pull Request gegen `main` |

## Regeln für `main`

- Direkte Pushes auf `main` sind gesperrt. Alles läuft über Pull Requests.
- Gemergt wird per **Squash**. Der PR-Titel wird zur Commit-Nachricht, also bitte aussagekräftig formulieren.
- Nur der Maintainer merged.

## Konventionen

- **Sprache:** Doku und Oberfläche auf Deutsch. Code-Bezeichner und Code-Kommentare im erzeugten C++ auf Englisch, damit sie zu Unreal passen. Kommentare im Tool-Code dürfen Deutsch sein.
- **C++:** [Unreal Coding Standard](https://dev.epicgames.com/documentation/en-us/unreal-engine/epic-cplusplus-coding-standard-for-unreal-engine) (Tabs, Präfixe `A`, `U`, `F`, `E`, `I`, `b` für bool).
- **TypeScript:** strikter Modus, Logik gehört nach `@bcs/core`, die Oberfläche ruft sie nur auf.
- **Windows und macOS:** Alles muss auf beiden laufen: App, Kommandozeile, Skripte, erzeugter Code. Skripte sind Node-Skripte unter `scripts/`, keine `.ps1`, `.bat` oder `.sh`. Pfade mit `node:path` bauen, nichts voraussetzen, was es nur in einer Shell gibt. Die Regeln im Einzelnen: [ADR 0006](docs/adr/0006-windows-und-macos-gleichwertig.md). CI prüft jeden PR auf Windows, macOS und Linux.
- **Vor jedem PR:** `pnpm validate:presets`, `pnpm typecheck`, `pnpm test`, `pnpm check:cpp`. CI prüft dasselbe.
- **Diagramme:** Mermaid direkt im Markdown, damit GitHub sie rendert und sie mit dem Code versioniert sind. Was Mermaid nicht kann (Querschnitte, Karten, Kurven), kommt als SVG in einen Ordner `bilder/` neben der Seite.
- **Entscheidungen:** Wer eine Architekturentscheidung ändert, legt ein neues ADR unter `docs/adr/` an.

## Neue Presets

Ein Preset ist eine Datei mit Funktionsbausteinen. Bevor du eins schreibst, lies [Preset-System](docs/04-preset-system.md). Jeder Baustein braucht:

1. erlaubte Grundtypen (Actor, Component, Scene, Widget),
2. Abhängigkeiten („benötigt“) und Ausschlüsse,
3. Ausgaben, falls andere Klassen den Wert lesen sollen,
4. in `meta=(Units=…)` nur Einheiten aus der geprüften Liste (`packages/core/src/uht.ts`), sonst die Einheit in den `ToolTip`,
5. grüne Prüfungen (`pnpm validate:presets`, `pnpm test`, `pnpm check:cpp`) und, wenn möglich, einen Lauf von `pnpm build:matrix` mit Unreal.

Jedes Preset bekommt eine eigene Doku-Seite nach den Regeln unter [Doku für Presets](#doku-für-presets).

Terminal-Inhalte (`tc_*`) zeigen keine festen Texte: Überschriften, Knöpfe, Zustände und Hinweise sind `FText`-Properties unter `<Kategorie>|Texts`, Texte mit Zahlen haben Platzhalter wie `{Seconds}` (`FText::Format`). Englische Namen im Code sind nur fürs Log und als Ersatz erlaubt. `scripts/test/terminal-texts.test.mjs` prüft das.

Terminal-Inhalte tauschen Daten wie die Klassen über Schnittstellen aus: Jeder Inhalt gibt und nimmt Actors über Kanäle (`IBcsTerminalExchange` in `tc_core`, gemeinsam `Actor`, `Selection`, `HandedOver`). Ein neuer Inhaltstyp mit eigener Auswahl oder eigenen Actors bringt eigene Kanäle mit (`Add<Typ>Channels`, `Get<Typ>Exchange`, bei Eingängen `Receive<Typ>Exchange`, eingehängt in `tc_core`) und trägt sie in [Datenaustausch](docs/presets/terminal_content/details/datenaustausch.md) ein. Kein Sonderweg für einzelne Inhalte. `scripts/test/terminal-exchange.test.mjs` prüft das.

Effekte sind immer Blueprint-Actors ([ADR 0008](docs/adr/0008-effekte-als-blueprint-actors.md)): Ein Baustein mit Effekten übernimmt `FBcsEffect` und `BcsEffects` aus `tu_core` bzw. `h_zones` (gleicher Schlüssel, gleicher Text) und hat keine eigenen Felder für Niagara, Volumen oder Cascade. Laufzeit und Nachlaufzeit bleiben einstellbar, dauerhafte Effekte klingen aus, wenn der Träger zerstört wird. Bewegungen wie Scharniere und Rückstoß zählen nicht dazu. `scripts/test/effects.test.mjs` prüft das, Anleitung: [Effekte](docs/presets/_gemeinsam/effekte.md).

Jedes Preset bringt außerdem einen Debug-Baustein `<präfix>_debug` in der Standardauswahl mit (oder nutzt den allgemeinen `debug`). Konvention: Konsolenbefehle `bcs.<Kurzname>.<Befehl> [ActorFilter]`, CVar `bcs.<Kurzname>.Debug`, eine `BlueprintCallable` `Log…()`-Funktion, alles in `#if !UE_BUILD_SHIPPING`. Er schließt `debug` aus, damit kein Befehl doppelt registriert wird. Die Tests in `packages/core/test/generator.test.ts` („Debug-Konvention für alle Presets“) prüfen das für jedes Preset.

Schritt für Schritt: [Ein neues Preset hinzufügen](docs/11-entwicklung.md#ein-neues-preset-hinzufügen).

## Doku für Presets

Jedes Preset wird gleich dokumentiert, damit die Doku übersichtlich bleibt. `pnpm test` prüft die Regeln (`scripts/test/preset-docs.test.mjs`).

```text
docs/presets/
 ├─ README.md                 Übersicht: jedes Preset eine Zeile mit Kurzbeschreibung
 ├─ <preset-id>/              Ordnername = "id" aus presets/themes/<id>.preset.json
 │   ├─ README.md             Hauptseite, aus der Vorlage
 │   └─ details/              mindestens eine Seite: Setup im Beispielprojekt, einzelne Funktionen, Fehlersuche
 ├─ _gemeinsam/               was für alle gilt: Einrichtung, Verbindungen, Bausteine, Multiplayer, Beispielprojekt
 └─ _vorlage/                 Vorlage zum Kopieren
```

| Regel | |
|---|---|
| Hauptseite | Steckbrief-Tabelle (Preset-ID, Grundtyp, Beispielname, Kurzname, Multiplayer, `.Build.cs`), dann genau diese Abschnitte: *Was es macht*, *So funktioniert es*, *Kompatible Presets*, *Bausteine*, *Einstellungen*, *Konsole und Debug*, *Mehr dazu*. Ideen für später zugeklappt am Ende |
| Kompatible Presets | Mermaid-Graph mit dem Preset in der Mitte (Farben wie in der Vorlage: blau = dieses Preset, hellblau = direkte Partner, gestrichelt = optional) plus Tabelle *Preset, Verbindung, Einstellen* |
| Bausteine | jeder Baustein des Presets mit seiner ID in Backticks, z. B. `` `tc_values` `` |
| Einstellungen | Tabelle *Ich will … / Einstellung (Standard) / Wo* mit der Kategorie aus dem Details-Panel |
| Konsole | Befehle nach der Debug-Konvention oben, mit dem Kurznamen des Beispielnamens |
| Detailseiten | eine Seite pro Thema, Kopfzeile mit Link zurück. Lange Anleitungen gehören hierher, nicht auf die Hauptseite |
| Stil | knapp und visuell: Tabellen und Diagramme statt Fließtext, höchstens zwei Sätze am Stück. Neutrale Begriffe (*Erfassungssystem*, *Turmsystem*) |
| Übersicht | neue Zeile in `docs/presets/README.md` und, wenn es passt, ein Knoten in der Landkarte |
| Änderungen | ändert ein PR Bausteine oder Properties, ändert er die Preset-Seite im selben PR mit |
