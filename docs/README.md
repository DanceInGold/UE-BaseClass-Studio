# Dokumentation

Lesereihenfolge für den Einstieg: Vision → Anforderungen → Architektur → Preset-System. Der Rest ist Nachschlagewerk.

```mermaid
flowchart TD
    V[01 Vision und Umfang] --> A[02 Anforderungen]
    A --> R[03 Architektur]
    R --> PS[04 Preset-System]
    PS --> K[Preset-Katalog]
    R --> CG[05 Code-Generierung]
    R --> SI[06 Schnittstellen]
    R --> WA[07 Workspace-Analyse]
    R --> PR[08 Protokoll App ↔ Plugin]
    A --> GR[09 Grenzen und Risiken]
    GR --> RM[10 Roadmap]
    RM --> DEV[11 Entwicklung]
    R -.-> ADR[ADRs]
```

| Dokument | Inhalt |
|---|---|
| [01 Vision und Umfang](01-vision-und-umfang.md) | Ziel, Zielgruppe, Beispiele, Nicht-Ziele |
| [02 Anforderungen](02-anforderungen.md) | FR und NFR mit IDs und Priorität |
| [03 Architektur](03-architektur.md) | Komponenten, Verantwortlichkeiten, Abläufe |
| [04 Preset-System](04-preset-system.md) | Datenmodell, Slots, Regeln, Dateiformat |
| [Preset-Katalog](presets/README.md) | Alle Presets auf einen Blick, Einrichtung und Verbindungen, Kurzreferenz, Bausteine |
| [Kurzreferenz der Presets](presets/kurzreferenz.md) | Schnittstellen aller Presets auf einer Seite, wo man was einstellt |
| [05 Code-Generierung](05-code-generierung.md) | Pipeline, Dateien, Base plus eigene Klasse |
| [06 Schnittstellen](06-schnittstellen.md) | Wie Klassen Werte austauschen |
| [07 Workspace-Analyse](07-workspace-analyse.md) | Was das Plugin im Projekt findet und wie |
| [08 Protokoll App ↔ Plugin](08-protokoll-app-plugin.md) | WebSocket, JSON-RPC, Methoden, Mock |
| [09 Grenzen und Risiken](09-grenzen-und-risiken.md) | Machbarkeit, Einschränkungen, Risiken |
| [10 Roadmap](10-roadmap.md) | Meilensteine M0 bis M5 |
| [11 Entwicklung](11-entwicklung.md) | Repo, Befehle, CLI, Formate `.bcsproj` und Workspace, Prüfungen |
| [Konzept: Terminal mit Fenstern und Kamera](konzepte/terminal-fenster-und-kamera.md) | Entwurf: wechselbare Fenster, Inhalte, Kamera-Baustein |
| [ADRs](adr/README.md) | Architekturentscheidungen |
| [Glossar](glossar.md) | Begriffe |
| [Repo-Einrichtung](repo-einrichtung.md) | Ruleset und Einstellungen für GitHub |
| [Anleitung: Schiff-Testprojekt](anleitungen/schiff-testprojekt.md) | Neues Projekt mit fahrbarem Schiff, Ego-Spielfigur, possessbarem HELM-Platz, Drohnenkamera, Wasserphysik und Lebenspunkten Schritt für Schritt testen |
| [Anleitung: HELM-Terminal testen](anleitungen/terminal-helm-test.md) | Terminal mit Steuerstand (HELM) und Live-Status als Bildschirm an der Brücke des Schiff-Testprojekts einrichten und testen |
| [Anleitung: Neue Versionen testen](anleitungen/neue-versionen-testen.md) | Neuen Stand oder PR-Branch holen und im Unreal-Projekt testen: was einmalig ist, was bei jedem Wechsel, und wie man mit mehreren offenen PRs umgeht |

## Entschieden

| Frage | Entscheidung | Betrifft |
|---|---|---|
| Unreal-Version | **UE 5.8** als Zielversion | Plugin, Generator, Testmatrix |
| Multiplayer | **Vorerst nicht geplant.** Jedes Preset und jeder Baustein ist trotzdem gekennzeichnet, ob er multiplayerfähig ist (siehe [Preset-Katalog](presets/multiplayer.md)). Der Baustein „Replikation“ bleibt optional | Generator, Schnittstellen, Katalog |
| Lizenz | MIT | Repo |
| Plattformen | **Windows und macOS gleichwertig**, Linux läuft in CI mit ([ADR 0006](adr/0006-windows-und-macos-gleichwertig.md)) | alles |
| Technologie der App | Tauri 2, TypeScript, React mit Vite ([ADR 0004](adr/0004-app-technologie.md)) | App |

## Offene Fragen

Derzeit keine. Neue Fragen bitte als Issue.
