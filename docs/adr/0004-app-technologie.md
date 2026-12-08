# 0004 App mit Tauri, TypeScript und React

- **Status:** angenommen (mit Start von M1)
- **Datum:** 2026-12-08

## Kontext

Die App braucht eine reichhaltige Oberfläche (Schritte, Graph, Code-Vorschau mit Hervorhebung), muss Prozesse starten (UBT, Editor) und Dateien lesen (`session.json`, Presets). Die Preview ist bereits HTML und JavaScript, der Generator soll in TypeScript entstehen.

## Entscheidung

- **Tauri 2** als Hülle: kleine Installer, nutzt die System-WebView, Prozess- und Dateizugriff über Rust-Befehle.
- **TypeScript** für Oberfläche und `@bcs/core`.
- **React** als Oberflächen-Framework, gebaut mit Vite. Gewählt, weil es am weitesten verbreitet ist und Mitwirkende es am ehesten kennen. Der Zustand liegt in einem einzigen Reducer, die Logik komplett in `@bcs/core`, damit ein späterer Wechsel des Frameworks die Regeln nicht berührt.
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
- Die Oberfläche läuft auch im normalen Browser (`pnpm dev`). Das hält die Entwicklung schnell; Funktionen, die Systemzugriff brauchen, kommen ab M2 über Tauri-Befehle.
- Ajv übersetzt die JSON-Schemas zur Laufzeit in Funktionen. Die Content-Security-Policy der Hülle erlaubt darum `unsafe-eval`. Sollte das stören, lassen sich die Validatoren beim Build vorab erzeugen.
