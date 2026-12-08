# 0004 App mit Tauri und TypeScript

- **Status:** vorgeschlagen
- **Datum:** 2026-12-08

## Kontext

Die App braucht eine reichhaltige Oberfläche (Schritte, Graph, Code-Vorschau mit Hervorhebung), muss Prozesse starten (UBT, Editor) und Dateien lesen (`session.json`, Presets). Die Preview ist bereits HTML und JavaScript, der Generator soll in TypeScript entstehen.

## Entscheidung (Vorschlag)

- **Tauri 2** als Hülle: kleine Installer, nutzt die System-WebView, Prozess- und Dateizugriff über Rust-Befehle.
- **TypeScript** für Oberfläche und `@bcs/core`. Oberflächen-Framework: React oder Svelte, Entscheidung in M1.
- Monorepo mit pnpm-Workspaces.

## Alternativen

| Alternative | Für | Gegen |
|---|---|---|
| Electron | Sehr verbreitet, alles in Node | Große Installer, hoher Speicherbedarf |
| Reine Web-App im Browser | Kein Installer | Kann keine Prozesse starten und keine lokalen Dateien lesen, Build-Ablauf unmöglich |
| .NET (WPF, Avalonia) | Nah an Unreal-Werkzeugen (UBT ist C#) | Generator müsste in C# entstehen, Preview-Code nicht wiederverwendbar |
| Qt / C++ | Gleiche Sprache wie Unreal | Langsamere UI-Entwicklung |

## Folgen

- Zwei Sprachen in der App (TypeScript, etwas Rust für Systemzugriff).
- `@bcs/core` läuft auch in Node, dadurch CLI und Build-Testmatrix ohne zusätzliche Arbeit.
- Bleibt „vorgeschlagen“, bis M1 startet. Wer andere Erfahrungen oder Vorlieben hat: jetzt ist der Zeitpunkt.
