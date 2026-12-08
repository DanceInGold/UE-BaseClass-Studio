# 0006 Windows und macOS gleichwertig, Skripte in Node

- **Status:** angenommen
- **Datum:** 2026-12-08

## Kontext

Entwickelt wird auf Windows und auf macOS. Das erste Build-Skript der Testmatrix war eine PowerShell-Datei und ließ sich auf dem Mac nicht starten. So etwas soll nicht wieder passieren, weder bei Werkzeugen für die Entwicklung noch bei App, Plugin oder erzeugtem Code.

## Entscheidung

- **Windows und macOS sind gleichwertige Zielplattformen** für App, Plugin, Kommandozeile, Skripte und den erzeugten Code (NFR-03). Linux läuft in CI mit und soll funktionieren, ist aber kein Muss.
- **Skripte sind Node-Skripte** (`scripts/*.mjs`), aufgerufen über `pnpm <name>`. Keine `.ps1`, `.bat` oder `.sh` für Aufgaben, die jeder braucht. Node ist ohnehin Voraussetzung und verhält sich auf allen Systemen gleich.
- **Was je System anders ist, steht an genau einer Stelle** im Skript (Beispiel: Tabelle `PLATFORMS` in `scripts/build-matrix.mjs` mit Standardort der Engine, Build-Skript und Zielplattform).
- **CI läuft auf Windows, macOS und Linux.** Ein PR ist erst grün, wenn alle drei grün sind.

## Regeln im Alltag

| Thema | Regel |
|---|---|
| Pfade | Mit `node:path` (`join`, `dirname`) bauen, nie mit `/` oder `\` zusammenkleben. Für `import()` eine `file://`-URL (`pathToFileURL`), sonst scheitert Windows am Laufwerksbuchstaben |
| Pfade in Daten | In `.bcsproj`, Workspace-Schnappschuss und erzeugten `#include`-Zeilen immer `/` |
| Zeilenenden | Im Repo überall LF (`.gitattributes`). Erzeugter Code hat LF, Unreal und MSVC kommen damit klar |
| Kodierung | Dateien UTF-8 ohne BOM schreiben, beim Lesen eine BOM tolerieren. Erzeugter C++-Code nur ASCII |
| Shell | In `package.json` nur, was in `cmd` und `sh` gleich funktioniert (`&&` ja, `rm`, `cp`, `export` nein). Alles andere in ein Node-Skript |
| Umleitung | Keine Anleitung mit `>`: Windows PowerShell 5 schreibt dann UTF-16. Befehle bekommen stattdessen eine Option wie `--out` |
| Fremdprogramme | Über `spawn`/`execFile` mit Argumentliste starten, nicht als zusammengesetzten Text. `.bat` unter Windows über `cmd.exe` |
| Native Pakete | Werkzeuge mit nativem Anteil (rolldown, lightningcss, Tauri-CLI) werden für x64 und arm64 installiert (`supportedArchitectures` in `pnpm-workspace.yaml`), damit ein Mac mit Apple Silicon und Windows on ARM auch dann laufen, wenn pnpm und Node unter verschiedenen Prozessoren starten |
| Groß und klein | Dateinamen so schreiben, wie sie heißen. macOS und Windows verzeihen Abweichungen, Linux und Unreal-Builds auf anderen Rechnern nicht |
| Plugin (ab M2) | Nur Unreal-Abstraktionen (`FPaths`, `FPlatformProcess`, `IFileManager`), keine Win32- oder POSIX-Aufrufe |
| App (ab M2) | Systemzugriff über Tauri-Befehle mit `std::path` und `std::process::Command`, Engine-Ordner je System ermitteln |

## Alternativen

| Alternative | Für | Gegen |
|---|---|---|
| PowerShell 7 auf allen Systemen | Eine Skriptsprache, auf macOS installierbar | Zusätzliche Installation, auf dem Mac unüblich |
| Je ein `.ps1` und ein `.sh` | Jeweils die gewohnte Shell | Doppelte Pflege, läuft auseinander |
| Python | Überall verfügbar | Weitere Voraussetzung neben Node |

## Folgen

- CI braucht dreimal so viele Läufe. Das ist gewollt, weil nur so Unterschiede früh auffallen.
- Der echte Unreal-Build läuft auf dem Rechner, auf dem er gestartet wird: unter Windows mit MSVC, unter macOS mit Xcode. Beide Compiler melden unterschiedliche Warnungen, darum sollte die Matrix vor einem Release auf beiden einmal laufen.
