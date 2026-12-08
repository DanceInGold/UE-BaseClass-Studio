# 0002 Presets als JSON-Daten, nicht als Code

- **Status:** angenommen
- **Datum:** 2026-12-08

## Kontext

Der Katalog soll laufend wachsen: neue Presets, neue Bausteine, Projekt-eigene Anpassungen. Das soll ohne neuen Build von App oder Plugin gehen und auch für Leute möglich sein, die den Tool-Code nicht kennen.

## Entscheidung

Presets und Bausteine sind JSON-Dateien mit einem versionierten JSON-Schema. Code-Schnipsel sind Text mit einfachen Platzhaltern und `if`/`unless`, ohne Schleifen oder eigene Logik.

## Alternativen

| Alternative | Warum nicht |
|---|---|
| Bausteine als TypeScript-Funktionen (wie in der Preview) | Flexibel, aber jede Änderung braucht einen App-Build, und Projekt-eigene Presets wären ausführbarer Code |
| YAML | Angenehmer bei mehrzeiligen Schnipseln, braucht aber eine zusätzliche Bibliothek im Plugin, und Einrückungsfehler sind schwer zu finden |
| Vollständige Template-Sprache (Handlebars, Jinja) | Verführt zu Logik in Templates, die man nicht mehr testen kann |

## Folgen

- Neue Presets per Pull Request oder im Projektordner, ohne Build.
- JSON-Schema ermöglicht Autovervollständigung im Editor und Prüfung in CI.
- Mehrzeilige Code-Schnipsel in JSON sind unhandlich. Der spätere Preset-Editor (M5) gleicht das aus. Bis dahin hilft ein kleines Skript, das Schnipsel aus `.cpp.tmpl`-Dateien einbettet, falls das zu mühsam wird.
- Was sich nicht mit Platzhaltern ausdrücken lässt, wird ein eigener Baustein oder ein Grundtyp-abhängiger Platzhalter im Generator.
