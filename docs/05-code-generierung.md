# 05 Code-Generierung

## Pipeline

Der Generator in `@bcs/core` ist eine reine Funktion: gleiche Eingabe, gleiche Ausgabe, keine Dateizugriffe. Dateien schreibt erst das Plugin.

```mermaid
flowchart LR
    In1[/Klassen-Beschreibung<br/>aus .bcsproj/] --> V
    In2[/Preset-Katalog/] --> V
    In3[/Workspace-Schnappschuss/] --> V
    V[1 Prüfen<br/>Schema, Regeln, Namen] --> R[2 Auflösen<br/>Abhängigkeiten, Reihenfolge,<br/>Parameter einsetzen]
    R --> C[3 Kontext bauen<br/>Grundtyp, Location, Owner,<br/>Ausgaben, Quellen]
    C --> S[4 Slots rendern<br/>Platzhalter, if/unless]
    S --> M[5 Zusammenführen<br/>Includes deduplizieren,<br/>Abschnitte sortieren]
    M --> F[6 Formatieren<br/>Tabs, Leerzeilen,<br/>Kopfkommentar + Hash]
    F --> Out[/Dateien + Warnungen/]
```

| Schritt | Was passiert | Fehler hier bedeutet |
|---|---|---|
| 1 Prüfen | Preset-Dateien gegen Schema, Klassenname gegen C++-Regeln und vorhandene Klassen, Regeln (Grundtyp, benötigt, schließt aus) | Nutzer-Eingabe ungültig, Hinweis in der Oberfläche |
| 2 Auflösen | Bausteine in feste Reihenfolge bringen, Parameter-Defaults ergänzen | Fehler im Katalog |
| 3 Kontext | Grundtyp-abhängige Ausdrücke (`{{Location}}`, `{{Owner}}`), Daten-Struct aus Ausgaben, Quellen aus dem Schnappschuss | Quelle existiert nicht mehr → Warnung |
| 4 Rendern | Jeder Baustein füllt seine Slots | Fehler im Baustein-Template |
| 5 Zusammenführen | Includes und Forward-Deklarationen deduplizieren, Konstruktor, BeginPlay, Tick zusammensetzen | |
| 6 Formatieren | Einheitliche Einrückung, Kopfkommentar mit Hash der Eingabe | |

## Base plus eigene Klasse

Neu-Generieren darf nie eigenen Code zerstören. Darum entstehen pro Klasse zwei Ebenen ([ADR 0003](adr/0003-base-plus-eigene-klasse.md)):

```mermaid
classDiagram
    direction TB
    class USceneComponent {
        <<Unreal>>
    }
    class URadarComponentBase {
        <<generiert, gehört dem Tool>>
        +TargetTag : FName
        +ScanRadius : float
        +GetData() FRadarData
        +OnRadarDataChanged
        #ScanForTargets()
        #BeginPlay()
        #TickComponent()
    }
    class URadarComponent {
        <<einmalig angelegt, gehört dir>>
        eigene Logik
        Overrides
    }
    class BP_PlayerShip_Radar {
        <<Blueprint, optional>>
        Verhalten über Events
    }
    USceneComponent <|-- URadarComponentBase
    URadarComponentBase <|-- URadarComponent
    URadarComponent <|-- BP_PlayerShip_Radar
```

| Datei | Wer schreibt | Wann | Darf überschrieben werden |
|---|---|---|---|
| `Generated/RadarComponentBase.h/.cpp` | Tool | bei jedem Generieren | ja, mit Warnung, falls von Hand geändert (Hash weicht ab) |
| `RadarComponent.h/.cpp` | Tool einmalig, dann du | nur wenn die Datei fehlt | **nie** |
| `Generated/BCS_SharedTypes.h` | Tool | bei jedem Generieren, enthält Typen aller Klassen | ja |

Die Base ist immer `UCLASS(Abstract)`, damit im Editor nur die eigene Klasse auftaucht. Blueprints und Platzierung verwenden immer die eigene Klasse. Die eigene Klasse bekommt bei Components `ClassGroup=(<klassenGruppe des Presets>), Blueprintable, meta=(BlueprintSpawnableComponent)`.

Liest eine Klasse Werte einer anderen generierten Klasse, sucht sie nach deren **Base** (`FindComponentByClass<URadarComponentBase>()`). Das findet auch jede Unterklasse, und die Base liegt im selben Ordner `Generated/`, also ohne Include-Pfade über Ordnergrenzen.

### Regeln für den erzeugten Text

- **Nur ASCII.** Kommentare, Enum-Anzeigenamen und Strings sind englisch bzw. werden transliteriert. MSVC warnt sonst je nach Codepage (C4819), und Warnungen gelten in der Testmatrix als Fehler.
- **Tabs** zum Einrücken, Unreal-Klammerstil, keine doppelten Leerzeilen.
- **Includes:** eigener Header zuerst, dann sortiert und ohne Doppelte. Was der Code erkennbar braucht (`GetWorld()`, `GetTimerManager()`, `GetOwner()`), bindet der Generator selbst ein (Include What You Use).
- **Kein Tick ohne Grund:** Ohne Tick-Beiträge wird `bCanEverTick = false` gesetzt und `Tick` gar nicht erst deklariert.

## Dateilayout im Nutzerprojekt

```text
Source/SpaceGame/
├── Systems/                         gewählter Zielordner
│   ├── RadarComponent.h             gehört dir
│   ├── RadarComponent.cpp
│   ├── TurretComponent.h
│   ├── TurretComponent.cpp
│   └── Generated/                   gehört dem Tool
│       ├── BCS_SharedTypes.h
│       ├── RadarComponentBase.h
│       ├── RadarComponentBase.cpp
│       ├── TurretComponentBase.h
│       └── TurretComponentBase.cpp
SpaceGame.bcsproj                    Arbeitsstand des Tools, ins Repo einchecken
```

## Projektübersicht: was ist im Projekt veraltet

Beim Schreiben vermerkt die App in der `.bcsproj` unter `written`, mit welchem Stand jede Klasse ins Projekt kam: Tool-Version, Preset und Version, aktive Bausteine mit Version und Prüfsummen über Eingabe, Einstellungen und gelesene Quelle (`ClassStamp`, `packages/core/src/status.ts`). Die Projektübersicht in der App vergleicht das mit dem jetzigen Katalog und nennt die Gründe, zum Beispiel „Preset Turmsystem v4 → v5“ oder „Baustein Munition v1 → v2“. Das geht auch ohne Editor.

Kommt mit einer Preset-Version ein Standard-Baustein dazu, schaltet das Aktualisieren ihn nicht ein. Die Projektübersicht nennt ihn unter „Standard-Bausteine aus“ (`missingStandardFeatures`, `packages/core/src/rules.ts`).

Mit Verbindung fragt sie zusätzlich das Plugin per `generate.plan`, wie die Dateien wirklich auf der Platte liegen. Der Plan ändert nichts. Die Platte gewinnt: Abweichende Dateien heißen „veraltet“, fehlende „nicht im Projekt“, von Hand geänderte bleiben stehen.

Aktualisiert man eine Klasse, nimmt die App veraltete Klassen mit, die Werte von ihr lesen oder deren Werte sie liest (aus dem Graph), und weiter so. Ändert sich die gemeinsame Typen-Datei `BCS_SharedTypes.h`, kommen alle veralteten Klassen mit, die dort Typen haben. Sonst passen Struct und Code nicht mehr zusammen. Geschrieben wird erst nach Bestätigung, danach speichert die App die `.bcsproj` mit dem neuen Vermerk.

Damit keine Klasse aus der `.bcsproj` verschwindet:
- `bcs generate … --out <Projekt>/Source/<Modul>/<Ordner>` legt die `<Projekt>.bcsproj` neben der `.uproject` an oder ergänzt sie um die erzeugten Klassen, mit Vermerk. Andere Klassen in der Datei bleiben. Abschalten mit `--no-project-file`.
- Speichert die App nach dem Schreiben, führt sie ihren Stand mit der Datei im Projekt zusammen: Klassen, die nur in der Datei stehen, bleiben und kommen in die App. Nur „Speichern → Im Projekt“ überschreibt die Datei bewusst.
- Findet die App im Projekt eigene Klassen des Tools (Kopf `Created once by`), die im Arbeitsstand fehlen, warnt die Übersicht. „Klassen aus Datei übernehmen“ holt sie aus einer `.bcsproj`, ohne vorhandene zu ändern.

Beim Verbinden fragt die App einmal pro Sitzung, ob die Klassen aus der `.bcsproj` nur aufgelistet oder gleich aktualisiert werden sollen. Einen abweichenden Arbeitsstand in der App ersetzt sie nur nach dieser Frage.

## Aufbau einer generierten Base

Gekürztes Beispiel: Radar als Scene Component mit Zustand, Kontakte erfassen, Ziele finden.

```cpp
// Generated by UE BaseClass Studio 0.1.0 - preset radar v1 - input a3f9c1e2 - content 5b1d07e4
// Do not edit. Put your own logic into URadarComponent.
#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "BCS_SharedTypes.h"
#include "RadarComponentBase.generated.h"

UCLASS(Abstract, ClassGroup=(Ship))
class SPACEGAME_API URadarComponentBase : public USceneComponent
{
	GENERATED_BODY()

public:
	URadarComponentBase();

	// --- System
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="System")
	EShipSystemState State = EShipSystemState::Offline;

	UPROPERTY(BlueprintAssignable, Category="System")
	FOnSystemStateChanged OnStateChanged;

	// --- Targeting
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting")
	FName TargetTag = TEXT("Enemy");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Targeting", meta=(Units="cm"))
	float ScanRadius = 8000.f;

	// --- Output
	UPROPERTY(BlueprintAssignable, Category="Output")
	FOnRadarDataChanged OnRadarDataChanged;

	UFUNCTION(BlueprintPure, Category="Output")
	FRadarData GetData() const { return Data; }

	// … weitere Funktionen

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Output")
	FRadarData Data;

	void ScanForTargets();
	void PublishData();

	TArray<TWeakObjectPtr<AActor>> Targets;
	FTimerHandle ScanTimer;
};
```

## Determinismus und Hash

- Reihenfolge der Bausteine, Properties und Includes ist fest definiert, nicht von der Klick-Reihenfolge abhängig.
- Der Kopfkommentar trägt zwei kurze Hashes. `input` beschreibt die Eingabe (Klasse, Preset-Versionen, Parameter). `content` ist die Prüfsumme über den Rest der Datei. Stimmt sie nicht mehr mit dem Inhalt überein, wurde die Datei von Hand geändert.
- Snapshot-Tests in `tests/snapshots/` halten die erwartete Ausgabe fest. Jede Änderung an einem Baustein zeigt sich als Diff im PR.
- `input`: FNV-1a über das kanonische JSON der Eingabe (Tool-Version, Modul, Klasse, Preset- und Baustein-Versionen, aufgelöste Parameter, gewählte Quelle).
- `content`: FNV-1a über alles nach der ersten Zeile, als UTF-8 und mit LF als Zeilenende. So stört es nicht, wenn Git die Datei unter Windows mit CRLF auscheckt. Umsetzung in `packages/core/src/stamp.ts`, das Plugin rechnet genauso.

### Was beim Schreiben mit vorhandenen Dateien passiert (FR-G06, FR-E01)

```mermaid
flowchart TB
    F[Erzeugte Datei] --> E{Liegt am Ziel<br/>schon eine Datei?}
    E -- nein --> C([Neu anlegen])
    E -- ja --> O{Gehört die Datei<br/>dem Nutzer?}
    O -- ja --> S1([Bleibt: gehört dir])
    O -- nein --> G{Inhalt gleich?}
    G -- ja --> S2([Bleibt: schon aktuell])
    G -- nein --> H{Kopfkommentar vom Tool<br/>und Prüfsumme stimmt?}
    H -- ja --> W([Überschreiben])
    H -- "nein, Prüfsumme weicht ab" --> X{Überschreiben<br/>ausdrücklich erlaubt?}
    X -- ja --> W2([Überschreiben,<br/>mit Warnung])
    X -- nein --> S3([Bleibt: von Hand geändert])
    H -- "nein, kein Kopf vom Tool" --> S4([Bleibt: fremde Datei])
```

Die Regeln stehen als reine Funktion in `packages/core/src/plan.ts`. Kommandozeile, Mock-Plugin und App benutzen sie direkt, das Unreal-Plugin bildet sie in C++ nach. Fremde Dateien und eigene Klassen überschreibt das Tool nie, auch nicht auf Wunsch. Dafür gibt es das Ersetzen im nächsten Abschnitt: Es verschiebt die alte Klasse vorher weg, statt sie zu überschreiben.

## Vorhandene Klasse ersetzen

Eine Klasse, die im Projekt schon verwendet wird, etwa als Component in Blueprints, lässt sich durch eine generierte ersetzen, ohne die Blueprints neu aufzusetzen. Drei Fälle:

| Fall | Was der Nutzer tut | Was beim Schreiben passiert |
|---|---|---|
| Eigene, früher erzeugte Klasse neu generieren (anderes Preset, andere Funktionen) | nichts | Die Base wird überschrieben, die eigene Klasse bleibt. Der Workspace meldet sie mit `bcsOwned`, darum gilt der Name nicht als Konflikt. Liegt sie noch in einem anderen Zielordner, wandern die alten Dateien weg. |
| Eigene Klasse umbenennen oder Grundtyp wechseln (anderes Präfix) | Name oder Grundtyp ändern | Die App merkt sich die alte Klasse unter `replaces`. Alte Dateien samt Base wandern weg, ein Core Redirect lässt die Blueprints auf die neue Klasse zeigen. |
| Fremde Klasse (von Hand geschrieben) ablösen | im Schritt „Klasse“ unter „Ersetzt vorhandene Klasse“ auswählen | Header und `.cpp` der alten Klasse wandern weg. Heißt die neue anders, kommt ein Core Redirect dazu. |

Ablauf (`packages/core/src/replace.ts`, im Plugin `BcsFilePlan.cpp`):

1. **Sichern statt löschen.** Die Dateien der alten Klasse werden nach `Saved/BaseClassStudio/Replaced/<JJJJMMTT-hhmmss>/<alter Pfad>` verschoben. Zur `.cpp` sucht das Tool neben dem Header, unter `Private/` statt `Public/` und notfalls im ganzen Modul. Stammt die alte Klasse vom Tool, gehört ihre Base unter `Generated/` dazu, aber nur Dateien mit Kopf des Tools.
2. **Neue Dateien schreiben.** Eine neue Datei an genau der Stelle einer verschobenen wird neu angelegt.
3. **Core Redirect.** Unterscheidet sich der Klassenpfad (`/Script/<Modul>.<Name ohne Präfix>`), trägt das Tool in `Config/DefaultEngine.ini` ein:

   ```ini
   [CoreRedirects]
   +ClassRedirects=(OldName="/Script/SpaceGame.ShipMover",NewName="/Script/SpaceGame.ShipMovementComponent")
   ```

   Blueprints laden danach die neue Klasse. Werte von Properties mit gleichem Namen bleiben erhalten, andere fallen auf die Standardwerte zurück. Zeigte ein älterer Redirect auf die alte Klasse (A→B, jetzt B→C), wird er auf die neue umgebogen (A→C). Doppelte Einträge gibt es nicht.

Sicherungen:

- Das Tool verschiebt nur Dateien unter `Source/<Modul>/` und nur, wenn der Header die alte Klasse wirklich deklariert.
- Steht im Header außer der Klasse noch ein weiterer `UCLASS`, `USTRUCT`, `UENUM` oder `UINTERFACE`, verweigert der Plan das Ersetzen. Sonst verschwänden Typen, die andere Klassen brauchen.
- Danach ist immer ein voller Build mit geschlossenem Editor nötig, weil Header wegfallen und Redirects erst beim Start gelesen werden.
- Hängen Blueprint-Pins an Structs oder Events der alten Klasse, muss man sie im Blueprint neu verbinden. Struct-Redirects schreibt das Tool nicht.

Die Kommandozeile (`bcs generate --out`) schreibt nur in den Zielordner. Bei einer Ersetzung gibt sie aus, welche Dateien von Hand zu entfernen sind und welche Zeile in die `DefaultEngine.ini` gehört.

## Build-Testmatrix

„Alles ist kombinierbar“ hält nur, wenn es geprüft wird (NFR-01).

```mermaid
flowchart LR
    K[(Katalog)] --> E[Kombinationen aufzählen<br/>Grundtyp × Bausteine]
    E --> Red[Reduzieren:<br/>paarweise Abdeckung +<br/>alle Standard-Auswahlen +<br/>alles an]
    Red --> Gen[CLI: generieren]
    Gen --> P[tests/matrix<br/>UE-Projekt]
    P --> UBT[[UBT: Editor-Target bauen]]
    UBT --> Res{Fehler oder Warnung?}
    Res -- ja --> Fail[CI rot, Kombination im Log]
    Res -- nein --> Ok[CI grün]
```

Alle Kombinationen zu bauen wäre bei 30 Bausteinen unmöglich (2^30). Paarweise Abdeckung (jedes Paar von Bausteinen mindestens einmal gemeinsam an und getrennt) fängt die meisten Konflikte mit wenigen Dutzend Builds. Alle Klassen einer Runde kommen in ein Modul, damit es pro Runde nur einen Build gibt.

Die Matrix braucht eine Unreal-Installation und läuft deshalb auf einem eigenen Runner (selbst gehostet oder lokal per Skript), nicht auf den Standard-Runnern von GitHub.

Stand M1: `bcs matrix` erzeugt rund 300 Klassen (je Preset und Grundtyp die Standardauswahl, alles an, jeder Baustein allein und paarweise Kombinationen). In CI kompiliert `pnpm check:cpp` alle davon gegen Unreal-Stubs, lokal baut `pnpm build:matrix` sie mit echtem UE 5.8, unter Windows wie unter macOS. Warum zwei Stufen: [ADR 0005](adr/0005-zweistufige-pruefung.md).
