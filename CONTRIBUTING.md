# Mitmachen

Danke, dass du helfen willst. Das Projekt ist in der Konzeptphase, darum sind gerade **Ideen für Presets und Funktionen** am wertvollsten.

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
- **TypeScript:** Formatierung per Prettier, sobald die App existiert.
- **Diagramme:** Mermaid direkt im Markdown, damit GitHub sie rendert und sie mit dem Code versioniert sind.
- **Entscheidungen:** Wer eine Architekturentscheidung ändert, legt ein neues ADR unter `docs/adr/` an.

## Neue Presets

Ein Preset ist eine Datei mit Funktionsbausteinen. Bevor du eins schreibst, lies [Preset-System](docs/04-preset-system.md). Jeder Baustein braucht:

1. erlaubte Grundtypen (Actor, Component, Scene, Widget),
2. Abhängigkeiten („benötigt“) und Ausschlüsse,
3. Ausgaben, falls andere Klassen den Wert lesen sollen,
4. mindestens einen erfolgreichen Build in Unreal für die betroffenen Kombinationen.
