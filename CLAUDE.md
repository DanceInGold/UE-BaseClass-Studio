# Hinweise für Claude

Gilt für jede Arbeit in diesem Repo. Ausführlich: [CONTRIBUTING.md](CONTRIBUTING.md), [Entwicklung](docs/11-entwicklung.md).

## Immer

- **Windows und macOS gleichwertig:** Skripte als Node-Skripte unter `scripts/`, keine `.ps1`, `.bat`, `.sh`. Pfade mit `node:path`. Siehe [ADR 0006](docs/adr/0006-windows-und-macos-gleichwertig.md).
- **Debugbar:** Jede generierte Klasse ist zur Laufzeit per Konsole testbar: Befehle `bcs.<Kurzname>.<Befehl> [ActorFilter]`, CVar `bcs.<Kurzname>.Debug`, eine `BlueprintCallable` `Log…()`-Funktion pro Klasse, alles in `#if !UE_BUILD_SHIPPING`.
- **Neutrale Begriffe** in Texten, Presets und Code: *Erfassungssystem*, *Turmsystem*, *Auslösen*.
- **Sprache:** Doku und Oberfläche Deutsch, Bezeichner und Kommentare im erzeugten C++ Englisch.
- **Terminal-Inhalte:** Alles, was ein Inhalt (`tc_*`) anzeigt und einen Namen hat (Überschriften, Knöpfe, Zustände, Hinweise), ist eine `FText`-Property unter `<Kategorie>|Texts`, nie ein fester Text im Code. Platzhalter wie `{Seconds}` per `FText::Format`. `pnpm test` prüft das (`scripts/test/terminal-texts.test.mjs`).
- **Datenaustausch der Terminal-Inhalte:** Jeder Terminal-Inhalt bekommt wie die Klassen selbst Schnittstellen, über die er Daten (z. B. Actors) an andere Terminal-Bildschirme gibt und von ihnen nimmt: `IBcsTerminalExchange` aus `tc_core` mit Kanälen. Ein neuer Inhaltstyp mit eigener Auswahl oder eigenen Actors bringt eigene Kanäle mit (`Add<Typ>Channels`, `Get<Typ>Exchange`, `Receive<Typ>Exchange`) und dokumentiert sie in `docs/presets/terminal_content/details/datenaustausch.md`. Nie einen Sonderweg für einen einzelnen Inhalt bauen. `pnpm test` prüft das (`scripts/test/terminal-exchange.test.mjs`).
- **Effekte:** Jeder Effekt eines Presets oder einer Klasse ist ein Blueprint-Actor (`FBcsEffect`, `BcsEffects::Spawn`), nie eigene Felder oder Code für Niagara, Volumen (VDB) usw. Einstellbar bleiben Laufzeit (`EffectActorLifeSpan`) und Nachlaufzeit (`EffectLingerTime`), die auch gilt, wenn der Träger schon aus oder zerstört ist. Gilt nur für Effekte, nicht für Scharniere, Rückstoß und andere Bewegungen. Siehe [Effekte](docs/presets/_gemeinsam/effekte.md). `pnpm test` prüft das (`scripts/test/effects.test.mjs`).
- **Vor jedem PR:** `pnpm validate:presets`, `pnpm typecheck`, `pnpm test`, `pnpm check:cpp`.
- **macOS-Prüfungen auf GitHub:** Stehen sie nur aus oder wurden abgebrochen, weil kein Rechner frei war, nicht darauf warten (Entscheidung von Thies, 27.12.2026). Rote macOS-Prüfungen weiterhin beheben, und ein Merge braucht weiterhin seine Freigabe.

## Doku für Presets

Jedes Preset hat einen eigenen Ordner, und **jedes neue oder geänderte Preset wird so dokumentiert**. `pnpm test` prüft die Struktur (`scripts/test/preset-docs.test.mjs`).

```text
docs/presets/
 ├─ README.md            Übersicht: alle Presets mit Kurzbeschreibung, Landkarte
 ├─ <preset-id>/
 │   ├─ README.md        Hauptseite
 │   └─ details/         Setup im Beispielprojekt, einzelne Funktionen, Fehlersuche
 ├─ _gemeinsam/          Einrichtung, Verbindungen, Bausteine, Multiplayer, Beispielprojekt ShipTest
 └─ _vorlage/            Vorlage für neue Presets
```

**Neues Preset:** `docs/presets/_vorlage/` nach `docs/presets/<id>/` kopieren, ausfüllen, Zeile in `docs/presets/README.md` ergänzen. Neuer allgemeiner Baustein: Zeile in `docs/presets/_gemeinsam/bausteine.md`.

**Geändertes Preset:** Bausteine, Properties, Kategorien, Konsolenbefehle und kompatible Presets auf der Preset-Seite im selben PR nachziehen. Neue Funktion mit eigener Einrichtung: eigene Seite unter `details/`, in *Mehr dazu* verlinken.

**Stil:** nicht überladen, visuell. Tabellen und Mermaid-Diagramme statt Fließtext, höchstens zwei Sätze am Stück. Graph *Kompatible Presets* mit den Farben der Vorlage. Kategorien (*Turret › Fire*) und Standardwerte aus der Baustein-JSON übernehmen, nicht raten. Alle Regeln: [CONTRIBUTING › Doku für Presets](CONTRIBUTING.md#doku-für-presets).
