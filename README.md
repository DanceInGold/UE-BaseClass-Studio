# UE BaseClass Studio

**Baukasten für C++-Basisklassen in Unreal Engine.** Du wählst ein Themen-Preset (Erfassungssystem, Turmsystem, Navigation …), schaltest die Funktionen ein, die du brauchst, verbindest die Klasse über die Workspace-Analyse mit vorhandenen Blueprints und Klassen, und das Tool erzeugt sauberen, kompilierbaren C++-Code samt Schnittstellen.

> **Status:** Meilenstein 1 fertig, Meilenstein 2 in Arbeit. Generator, Preset-Katalog und App laufen offline, ohne Unreal: Klassen zusammenstellen, Code ansehen, kopieren oder als ZIP exportieren. Die App kann sich verbinden, Dateien in ein Projekt schreiben und den Arbeitsstand dort speichern, getestet gegen ein Mock-Plugin. Ein Graph zeigt, welche Klasse von welcher liest. Das [Unreal-Plugin](plugin/BaseClassStudio/README.md) ist geschrieben, sein erster Build mit Unreal Engine 5.8 steht noch aus ([Roadmap](docs/10-roadmap.md)).

## Schnellstart

```bash
corepack enable
pnpm install
pnpm build:packages
pnpm dev                 # App im Browser: http://localhost:1420
```

Unter Windows fehlt `corepack` bei Node 25 und neuer, und PowerShell blockiert oft `npm.ps1`. Lösungen stehen in [Entwicklung › Windows-Hinweise](docs/11-entwicklung.md#windows-hinweise).

Verbindung und Schreiben ohne Unreal ausprobieren, in einem zweiten Terminal:

```bash
pnpm mock                # spielt den Editor und gibt einen Link zum Verbinden aus
```

Ohne Oberfläche, über die Kommandozeile:

```bash
pnpm bcs new detection ShipDetectionComponent --out ship.bcsproj
pnpm bcs generate ship.bcsproj --out Source/MyGame/Systems
```

Läuft unter Windows, macOS und Linux. Alle Befehle, Formate und Prüfungen: [Entwicklung](docs/11-entwicklung.md).

---

## Die Idee in einem Bild

```mermaid
flowchart LR
    subgraph App["Desktop-App (Oberfläche)"]
        P[Preset wählen] --> F[Funktionen aktivieren]
        F --> S[Schnittstellen verbinden]
        S --> V[Code-Vorschau]
    end
    subgraph Plugin["Unreal-Editor-Plugin"]
        W[(Workspace-Index)]
        G[Dateien schreiben]
        B[Bauen und an Blueprints hängen]
    end
    W -- "Blueprints, Components, Tags, Level, lesbare Werte" --> S
    V -- "Generieren" --> G --> B
```

## Was das Tool können soll

| Bereich | Kurz |
|---|---|
| **Themen-Presets** | Erfassungssystem, Turmsystem, Navigation, Antrieb, Energie, Anzeige, Lebenspunkte und Schaden, Leer. Jedes mit einem breit vorgedachten Funktionskatalog, alles einzeln aktivierbar. |
| **Grundtypen** | Actor, Actor Component, Scene Component, User Widget. |
| **Systembasis** | Zustand mit Event, Energiebedarf, Schaden für jedes Schiffssystem. |
| **Allgemeine Bausteine** | Ziele mit Tag finden, auf Ziel ausrichten, Werte aus anderen Klassen lesen, Entscheidung nach Werten, Replikation, Debug-Anzeige. |
| **Schnittstellen** | Jede Klasse mit Ausgaben bekommt eine Daten-Struct, ein Event und einen Getter. Andere Klassen lesen davon (z. B. Erfassungssystem → Anzeige oder Turmsystem). |
| **Workspace-Analyse** | Findet Blueprints, Components, Widgets, Tags, Level und lesbare C++-Properties im Projekt. |
| **Sicheres Neu-Generieren** | Pro Klasse eine generierte Base (gehört dem Tool) und eine eigene Unterklasse (gehört dir). |

Details: [Anforderungen](docs/02-anforderungen.md) · [Preset-Katalog](docs/presets/README.md) · [Architektur](docs/03-architektur.md)

## Aufbau

Das Projekt besteht aus zwei Teilen, die getrennt entwickelt und getestet werden:

- **Unreal-Editor-Plugin** (C++): analysiert das Projekt, schreibt Dateien, stößt den Build an, hängt Components an Blueprints. Nur das Plugin kann Blueprint-Interna lesen.
- **Desktop-App** (TypeScript): Oberfläche, Preset-Katalog und Generator. Spricht über eine lokale WebSocket-Verbindung mit dem Plugin und lässt sich ohne Unreal gegen einen Mock entwickeln.

Warum diese Aufteilung: [ADR 0001](docs/adr/0001-plugin-plus-app.md).

## Dokumentation

| | |
|---|---|
| [Vision und Umfang](docs/01-vision-und-umfang.md) | Ziel, Zielgruppe, was bewusst nicht dazugehört |
| [Anforderungen](docs/02-anforderungen.md) | Funktionale und nicht-funktionale Anforderungen mit Priorität |
| [Architektur](docs/03-architektur.md) | Komponenten, Datenfluss, Abläufe |
| [Preset-System](docs/04-preset-system.md) | Bausteine, Slots, Regeln, Preset-Format |
| [Preset-Katalog](docs/presets/README.md) | Alle Presets auf einen Blick, mit Links zu Einrichtung, Kurzreferenz und Detailseiten |
| [Code-Generierung](docs/05-code-generierung.md) | Pipeline, Dateilayout, Base plus eigene Klasse |
| [Schnittstellen](docs/06-schnittstellen.md) | Daten-Structs, Events, Quellen finden |
| [Workspace-Analyse](docs/07-workspace-analyse.md) | Asset Registry, Index, Cache, Level-Filter |
| [Protokoll App ↔ Plugin](docs/08-protokoll-app-plugin.md) | Verbindung, Methoden, Events, Mock |
| [Grenzen und Risiken](docs/09-grenzen-und-risiken.md) | Was geht, was nicht, was schwierig ist |
| [Roadmap](docs/10-roadmap.md) | Meilensteine |
| [Entwicklung](docs/11-entwicklung.md) | Repo, Befehle, CLI, Dateiformate, Prüfungen |
| [Entscheidungen (ADR)](docs/adr/README.md) | Architekturentscheidungen mit Begründung |
| [Glossar](docs/glossar.md) | Begriffe |
| [Repo-Einrichtung](docs/repo-einrichtung.md) | Ruleset für `main` und Repo-Einstellungen |

## Mitmachen

Vorschläge für neue Presets und Funktionen sind ausdrücklich willkommen. Siehe [CONTRIBUTING.md](CONTRIBUTING.md).

## Lizenz

[MIT](LICENSE). Der Code, den das Tool in deinem Projekt erzeugt, gehört dir und unterliegt keinen Auflagen.
