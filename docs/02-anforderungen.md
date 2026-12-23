# 02 Anforderungen

Jede Anforderung hat eine ID, damit Issues, PRs und Tests darauf verweisen können. Priorität nach MoSCoW:

- **M** (Muss): ohne das ist die erste Version nicht brauchbar.
- **S** (Soll): gehört in die erste Version, wenn es irgendwie geht.
- **K** (Kann): später oder wenn Zeit bleibt.
- **N** (Nicht jetzt): bewusst ausgeschlossen, siehe Begründung.

Die Spalte **MS** nennt den Meilenstein aus der [Roadmap](10-roadmap.md).

## Überblick

```mermaid
mindmap
  root((UE BaseClass Studio))
    Presets
      Grundtyp wählen
      Themen-Preset wählen
      Funktionen an/aus
      Parameter pro Funktion
      Regeln: benötigt, schließt aus
    Generator
      Header und Cpp
      Gemeinsame Typen
      Base plus eigene Klasse
      Vorschau live
    Schnittstellen
      Daten-Struct pro Klasse
      Event bei Änderung
      Quelle wählen
      Entscheidung nach Werten
    Workspace-Analyse
      Blueprints und Widgets
      Components im Blueprint
      Tags
      Level-Filter
      C++-Properties
    Editor-Integration
      Dateien schreiben
      Build anstoßen
      Component an Blueprint
      Widget umhängen
    App
      Getrennt vom Plugin
      Mock ohne Unreal
      Projekte speichern
```

## Funktionale Anforderungen

### Klasse zusammenstellen (FR-P)

| ID | Anforderung | Prio | MS |
|---|---|---|---|
| FR-P01 | Der Nutzer legt eine Klasse an und vergibt einen Namen. Das Tool ergänzt das passende Präfix (`A` oder `U`) und prüft den Namen auf gültige C++-Bezeichner und Kollisionen im Projekt. | M | M1 |
| FR-P02 | Der Nutzer wählt einen Grundtyp: Actor, Actor Component, Scene Component oder User Widget. | M | M1 |
| FR-P03 | Der Nutzer wählt ein Themen-Preset. Das Preset schlägt einen Grundtyp vor und aktiviert seine Standardfunktionen. | M | M1 |
| FR-P04 | Jede Funktion eines Presets lässt sich einzeln an- und abschalten. Abgeschaltete Funktionen erzeugen keinen Code. | M | M1 |
| FR-P05 | Funktionen haben Parameter (z. B. Suchradius, Tag, Feuerrate) mit Standardwerten. Der Nutzer kann sie ändern, sie landen als Default im erzeugten Code. | M | M1 |
| FR-P06 | Beim Aktivieren einer Funktion werden ihre Abhängigkeiten mit aktiviert. Beim Abschalten werden abhängige Funktionen mit abgeschaltet. Das Tool zeigt, warum. | M | M1 |
| FR-P07 | Funktionen, die zum gewählten Grundtyp nicht passen, sind gesperrt und zeigen den Grund (z. B. „Auf Ziel ausrichten“ braucht eine Transformation, also Actor oder Scene Component). | M | M1 |
| FR-P08 | Funktionen können sich gegenseitig ausschließen. Das Tool verhindert die Kombination. | S | M1 |
| FR-P09 | Die Systembasis (Zustand, Energiebedarf, Schaden) steht allen Nicht-Widget-Klassen zur Verfügung. | M | M1 |
| FR-P10 | Allgemeine Bausteine (Ziele finden, Ausrichten, Werte lesen, Entscheidung, Replikation, Debug) sind in jedem Preset verfügbar, soweit der Grundtyp passt. | M | M1 |
| FR-P11 | Ein Arbeitsstand mit mehreren Klassen lässt sich speichern und wieder öffnen (Projektdatei, versionierbar im Repo des Nutzers). | M | M2 |
| FR-P12 | Neue Presets werden als Datei hinzugefügt, ohne App oder Plugin neu zu bauen. | M | M1 |
| FR-P13 | Presets lassen sich im Tool bearbeiten und neu anlegen (Preset-Editor). | K | M5 |
| FR-P15 | Jedes Preset und jeder Baustein zeigt, ob er multiplayerfähig ist (ja, eingeschränkt, nein, nur lokal) und warum. Die Angabe steht in der Preset-Datei. | S | M1 |
| FR-P14 | Projekte können eigene Presets zusätzlich zum mitgelieferten Katalog haben (z. B. im Ordner `Config/BaseClassStudio/Presets`). | S | M4 |

### Code erzeugen (FR-G)

| ID | Anforderung | Prio | MS |
|---|---|---|---|
| FR-G01 | Das Tool erzeugt Header und Cpp nach den Unreal-Konventionen (UCLASS, UPROPERTY, UFUNCTION, GENERATED_BODY, Export-Makro des Moduls). | M | M1 |
| FR-G02 | Pro Klasse entstehen eine generierte Base (`…Base.h/.cpp`, gehört dem Tool) und einmalig eine eigene Unterklasse (gehört dem Nutzer). Neu-Generieren überschreibt nur die Base. | M | M1 |
| FR-G03 | Gemeinsame Typen (Daten-Structs, Enums, Delegates) liegen in einem gemeinsamen Header pro Modul. | M | M1 |
| FR-G04 | Die Code-Vorschau aktualisiert sich live bei jeder Änderung. | M | M1 |
| FR-G05 | Der erzeugte Code ist deterministisch: gleiche Eingabe ergibt Byte für Byte gleiche Ausgabe. So bleiben Diffs im Repo des Nutzers klein. | M | M1 |
| FR-G06 | Erzeugte Dateien tragen einen Kopfkommentar mit Tool-Version, Preset und Hash der Eingabe. Das Tool erkennt, wenn eine Base von Hand geändert wurde, und warnt vor dem Überschreiben. | S | M2 |
| FR-G07 | Kategorien, Tooltips und `meta`-Angaben (ClampMin, Units) werden gesetzt, damit die Properties im Details-Panel sauber aussehen. `Units` nur mit Einheiten, die Unreal kennt, sonst steht die Einheit im Tooltip. | S | M1 |
| FR-G08 | Die Ausgabe lässt sich ohne Plugin als Text kopieren oder als ZIP exportieren. | M | M1 |
| FR-G09 | Ziel-Modul und Ordner im Projekt sind wählbar (z. B. `Source/MyGame/Systems/`). | S | M2 |
| FR-G10 | Eine Klasse, die im Projekt schon verwendet wird, lässt sich durch eine generierte ersetzen, ohne Blueprints neu aufzusetzen: alte Dateien werden gesichert, bei anderem Namen leitet ein Core Redirect um. Früher erzeugte eigene Klassen gelten beim Neu-Generieren nicht als Namenskonflikt. | M | M2 |

### Schnittstellen (FR-S)

| ID | Anforderung | Prio | MS |
|---|---|---|---|
| FR-S01 | Jede Klasse, deren aktive Funktionen Ausgaben haben, bekommt eine Daten-Struct `F<Name>Data`, einen Getter `GetData()` und ein Event `On<Name>DataChanged`. | M | M1 |
| FR-S02 | Der Baustein „Werte lesen von …“ wählt eine Quelle aus generierten Klassen oder aus vorhandenem C++ im Projekt. | M | M1 |
| FR-S03 | Wie die Quelle gefunden wird, ist wählbar: am gleichen Actor, an einem Actor mit Tag, an einem Actor einer Klasse, oder per Referenz-Property, die im Editor gesetzt wird. | M | M2 |
| FR-S04 | Bei generierten Quellen bindet sich der Leser an das Event. Bei vorhandenem C++ ohne Event liest er per Timer. | M | M2 |
| FR-S05 | Der Baustein „Entscheidung nach Werten“ schaltet zwischen Modi, wenn ein gelesener oder eigener Wert eine Schwelle kreuzt. | S | M1 |
| FR-S06 | Eine Klasse kann mehrere Quellen lesen. | S | M4 |
| FR-S07 | Ein Graph zeigt alle Klassen und ihre Verbindungen. | S | M2 |
| FR-S08 | Werte, die nur als Blueprint-Variable existieren, werden über einen Vorschlag angebunden: Variable in die C++-Basis verschieben, oder ein generiertes Interface, das der Blueprint implementiert. | K | M4 |

### Workspace-Analyse (FR-W)

| ID | Anforderung | Prio | MS |
|---|---|---|---|
| FR-W01 | Das Plugin listet alle Blueprints mit ihrer Elternklasse, ohne sie zu laden. | M | M2 |
| FR-W02 | Das Plugin listet alle Widget-Blueprints. | M | M2 |
| FR-W03 | Das Plugin liest den Component-Baum eines Blueprints (Name, Klasse, Elternteil). | M | M3 |
| FR-W04 | Das Plugin sammelt Actor-Tags aus Klassen-Defaults und platzierten Instanzen. | S | M3 |
| FR-W05 | Der Nutzer kann die Analyse auf ein Level filtern. Bei World Partition werden Actor-Deskriptoren gelesen statt das Level zu laden. | K | M3 |
| FR-W06 | Das Plugin listet C++-Klassen des Projekts mit ihren öffentlichen, Blueprint-lesbaren UPROPERTYs. | M | M2 |
| FR-W07 | Die Analyse läuft im Hintergrund, wird gecacht und über Registry-Events aktuell gehalten. | M | M2 |
| FR-W08 | Die Analyse prüft Annahmen: z. B. „Tag `Enemy` ist auf keinem Blueprint gesetzt, niemand würde gefunden“. | S | M3 |

### Editor-Integration (FR-E)

| ID | Anforderung | Prio | MS |
|---|---|---|---|
| FR-E01 | Das Plugin schreibt die erzeugten Dateien in das gewählte Modul. Eigene Unterklassen werden nie überschrieben. | M | M2 |
| FR-E02 | Das Plugin stößt einen Build an und meldet Erfolg oder Compiler-Fehler zurück, zugeordnet zur Klasse. | M | M2 |
| FR-E03 | Nach erfolgreichem Build hängt das Plugin ein generiertes Component an den gewählten Blueprint, optional an ein bestimmtes Eltern-Component. | M | M3 |
| FR-E04 | Für Widgets setzt das Plugin die generierte Klasse als Elternklasse des gewählten Widget-Blueprints. | S | M3 |
| FR-E05 | Vor jedem Schreibvorgang zeigt das Tool eine Liste der geplanten Aktionen (Dateien, Blueprints) und braucht eine Bestätigung. | M | M2 |
| FR-E06 | Änderungen an Blueprints sind über das Undo-System des Editors rückgängig zu machen. | S | M3 |
| FR-E07 | Das Plugin hat ein eigenes Editor-Fenster mit Verbindungsstatus und kann die App starten. | S | M2 |
| FR-E08 | Das Plugin lädt, baut und installiert die Weltkarte ohne Terminal, mit Fortschritt und Abbruch. | S | M3 |

### App (FR-A)

| ID | Anforderung | Prio | MS |
|---|---|---|---|
| FR-A01 | Die App läuft als eigener Prozess und verbindet sich über eine lokale Verbindung mit dem Plugin. | M | M2 |
| FR-A02 | Die App funktioniert ohne Plugin im Offline-Modus: Presets, Generator und Vorschau gehen, Workspace-Daten kommen aus einem Mock oder einer gespeicherten Analyse. | M | M1 |
| FR-A03 | Die App zeigt den Verbindungsstatus und welches Projekt und welche Engine-Version verbunden sind. | M | M2 |
| FR-A04 | Die Oberfläche ist in klar getrennte Schritte gegliedert (Klasse, Funktionen, Schnittstellen, Platzierung, Vorschau), damit sie übersichtlich bleibt. | M | M2 |
| FR-A05 | Mehrere Unreal-Instanzen: Die App lässt den Nutzer wählen, mit welchem Projekt sie spricht. | K | M4 |

## Nicht-funktionale Anforderungen

| ID | Anforderung | Prio |
|---|---|---|
| NFR-01 | **Kompilierbarkeit:** Jede erlaubte Kombination aus Grundtyp und Funktionen kompiliert ohne Fehler und ohne Warnungen. Abgesichert durch eine Build-Testmatrix in CI. | M |
| NFR-02 | **Engine-Version:** Zielversion ist UE 5.8. Ältere Versionen werden nicht unterstützt. Neue Minor-Versionen werden nachgezogen, sobald sie erscheinen; die Testmatrix läuft dann gegen 5.8 und die neueste Version. | M |
| NFR-03 | **Plattform:** Plugin, App, Kommandozeile und Entwicklungs-Skripte laufen gleichwertig unter **Windows und macOS**. Der erzeugte Code baut auf beiden. Linux ist Soll und läuft in CI mit. Abgesichert durch CI auf allen drei Systemen ([ADR 0006](adr/0006-windows-und-macos-gleichwertig.md)). | M |
| NFR-04 | **Antwortzeit:** Die Code-Vorschau aktualisiert sich in unter 100 ms nach einer Änderung. | S |
| NFR-05 | **Analyse-Zeit:** Die Blueprint-Liste ist bei 10 000 Assets in unter 5 s da. Component-Bäume laden im Hintergrund nach, ohne den Editor zu blockieren. | S |
| NFR-06 | **Keine Laufzeit-Abhängigkeit:** Der erzeugte Code braucht weder das Plugin noch die App. Das Plugin ist ein reines Editor-Modul. | M |
| NFR-07 | **Sicherheit:** Die Verbindung App ↔ Plugin lauscht nur auf `127.0.0.1` und verlangt ein Token. Das Plugin schreibt nur innerhalb des Projektordners. | M |
| NFR-08 | **Testbarkeit:** Generator und Preset-Logik sind ohne Unreal testbar (Unit- und Snapshot-Tests). | M |
| NFR-09 | **Erweiterbarkeit:** Neue Presets und Bausteine sind reine Daten. Das Preset-Format ist versioniert und hat ein JSON-Schema. | M |
| NFR-10 | **Lesbarkeit:** Der erzeugte Code sieht aus wie von Hand geschrieben: Unreal-Coding-Standard, sinnvolle Kategorien, keine Füllkommentare. | S |
| NFR-11 | **Sprache:** Oberfläche zuerst Deutsch, vorbereitet für Englisch. Erzeugter Code verwendet englische Bezeichner. | S |

## Rückverfolgung zu Komponenten

```mermaid
flowchart LR
    FRP[FR-P Klasse zusammenstellen] --> APP[App]
    FRP --> CAT[Preset-Katalog]
    FRG[FR-G Code erzeugen] --> GEN[Generator]
    FRS[FR-S Schnittstellen] --> GEN
    FRS --> APP
    FRW[FR-W Workspace-Analyse] --> IDX[Plugin: Workspace-Index]
    FRE[FR-E Editor-Integration] --> ACT[Plugin: Aktionen]
    FRA[FR-A App] --> APP
    FRA --> PROTO[Protokoll]
    NFR01[NFR-01 Kompilierbarkeit] --> CI[Build-Testmatrix]
```
