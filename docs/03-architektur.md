# 03 Architektur

## Überblick

Das System hat zwei Prozesse: die **Desktop-App** und das **Unreal-Editor-Plugin**. Die App enthält Oberfläche, Preset-Katalog und Generator. Das Plugin ist der einzige Teil, der in Unreal hineinsehen und dort etwas verändern kann. Beide sprechen über eine lokale WebSocket-Verbindung miteinander ([Protokoll](08-protokoll-app-plugin.md)).

```mermaid
flowchart TB
    User([Nutzer])

    subgraph AppProc["Desktop-App (eigener Prozess)"]
        UI[Oberfläche<br/>Schritte, Graph, Vorschau]
        Store[Projektzustand<br/>Klassen, Verbindungen]
        Core["@bcs/core<br/>Preset-Logik + Generator"]
        Client[Bridge-Client]
        UI <--> Store
        Store --> Core
        Core --> UI
        Store <--> Client
    end

    Presets[(Preset-Dateien<br/>JSON)]
    Presets --> Core

    subgraph Editor["Unreal Editor"]
        subgraph PluginBox["Plugin BaseClassStudio (Editor-Modul)"]
            Server[Bridge-Server<br/>WebSocket 127.0.0.1]
            Index[Workspace-Index]
            Actions[Aktions-Ausführer]
            Win[Editor-Fenster<br/>Status, App starten]
        end
        AR[(Asset Registry)]
        SDS[Subobject Data Subsystem]
        BP[(Blueprints, Level)]
        Server <--> Index
        Server <--> Actions
        Index --> AR
        Index --> BP
        Actions --> SDS
        Actions --> BP
    end

    Src[(Source/ des Projekts)]
    UBT[[UnrealBuildTool]]

    User --> UI
    User --> Win
    Client <-- "JSON-RPC über WebSocket" --> Server
    Actions -- "Dateien schreiben" --> Src
    AppProc -- "Build bei geschlossenem Editor" --> UBT
    UBT --> Src
```

## Komponenten und Verantwortung

| Komponente | Ort | Verantwortung | Kennt Unreal? |
|---|---|---|---|
| **Oberfläche** | App | Schritte für Klasse, Funktionen, Schnittstellen, Platzierung, Vorschau. Graph der Klassen. | Nein |
| **Projektzustand** | App | Alle Klassen eines Arbeitsstands, ihre aktiven Funktionen, Parameter und Verbindungen. Wird als `.bcsproj` gespeichert. | Nein |
| **@bcs/core** | App (Bibliothek) | Lädt und prüft Presets, wendet Regeln an, erzeugt Code. Reine Funktionen ohne Seiteneffekte. Auch als CLI nutzbar. | Nein |
| **Bridge-Client** | App | Verbindung zum Plugin, Wiederverbindung, Anfragen und Events. | Nein |
| **Bridge-Server** | Plugin | WebSocket-Server auf `127.0.0.1`, Token-Prüfung, verteilt Anfragen. | Ja |
| **Workspace-Index** | Plugin | Analysiert Blueprints, Widgets, Components, Tags, Level, C++-Properties. Hintergrund-Scan, Cache, Registry-Events. | Ja |
| **Aktions-Ausführer** | Plugin | Schreibt Dateien, hängt Components an, setzt Elternklassen, verwaltet ausstehende Aktionen über Neustarts hinweg. | Ja |
| **Editor-Fenster** | Plugin | Zeigt Verbindungsstatus, Token und Projekt, startet die App. | Ja |

Der wichtigste Schnitt: **Der Generator kennt Unreal nicht.** Er bekommt eine Beschreibung der Klasse und einen Schnappschuss des Workspace (als Daten) und gibt Dateien zurück. Dadurch lässt er sich ohne Engine testen, und die Build-Testmatrix kann ihn als CLI aufrufen.

## Warum der Build über die App läuft

Neue `UCLASS`-Typen brauchen einen vollständigen Build. Live Coding kann keine neuen reflektierten Typen zuverlässig hinzufügen. Der übliche Weg ist: Editor schließen, bauen, Editor wieder öffnen. Ein Plugin kann diesen Ablauf nicht selbst steuern, weil es mit dem Editor beendet wird. Die App läuft weiter und übernimmt deshalb diese Rolle:

```mermaid
stateDiagram-v2
    [*] --> Verbunden
    Verbunden --> DateienGeschrieben: generate.apply
    DateienGeschrieben --> AktionenVorgemerkt: ausstehende Aktionen in Saved/BaseClassStudio/pending.json
    AktionenVorgemerkt --> EditorBeendet: editor.requestRestart
    EditorBeendet --> Baut: App startet UBT
    Baut --> Fehler: Compiler-Fehler
    Fehler --> Verbunden: App zeigt Fehler pro Klasse, Editor startet mit altem Stand
    Baut --> EditorStartet: Build erfolgreich
    EditorStartet --> Verbunden2: Plugin verbindet sich neu
    Verbunden2 --> AktionenAusgeführt: Plugin liest pending.json, hängt Components an
    AktionenAusgeführt --> [*]
```

Gibt es nur Änderungen an bestehenden Klassen (keine neuen Typen, keine neuen Properties), reicht oft Live Coding. Das Plugin meldet, welcher Weg nötig ist.

## Hauptablauf: Klasse erstellen und einbauen

```mermaid
sequenceDiagram
    autonumber
    actor N as Nutzer
    participant A as App
    participant C as @bcs/core
    participant P as Plugin
    participant U as UnrealBuildTool

    N->>A: App öffnen
    A->>P: session.hello (Token)
    P-->>A: Projekt, Engine-Version, Module
    A->>P: workspace.getSnapshot
    P-->>A: Blueprints, Widgets, Tags, C++-Klassen
    N->>A: Preset „Radar“, Funktionen, Quelle, Ziel-Blueprint
    loop bei jeder Änderung
        A->>C: generate(klassen, snapshot)
        C-->>A: Dateien + Warnungen
        A-->>N: Vorschau
    end
    N->>A: Generieren
    A->>P: generate.plan(dateien, platzierung)
    P-->>A: Aktionsliste (neu, überschreiben, Blueprint ändern)
    A-->>N: Aktionen bestätigen?
    N->>A: Bestätigen
    A->>P: generate.apply(plan)
    P-->>A: Dateien geschrieben, Neustart nötig
    A->>P: editor.requestRestart
    P-->>A: Editor schließt
    A->>U: Build Projekt-Editor-Target
    U-->>A: Erfolg
    A->>A: Editor starten
    P->>A: session.hello (nach Neustart)
    P->>P: ausstehende Aktionen ausführen
    P-->>A: event actions.completed
    A-->>N: Fertig: URadarComponent hängt an BP_PlayerShip/RadarMast
```

## Repository-Struktur

Stand M1 sind `app/`, `packages/core`, `presets/`, `examples/` und `tests/` angelegt ([11 Entwicklung](11-entwicklung.md)). `packages/protocol`, `packages/mock-plugin` und `plugin/` folgen mit M2.

```text
UE-BaseClass-Studio/
├── app/                      Desktop-App (Tauri + TypeScript-Oberfläche)
├── packages/
│   ├── core/                 @bcs/core: Preset-Logik, Regeln, Generator, CLI
│   ├── protocol/             Protokoll-Schema (JSON Schema) → TS-Typen + C++-Structs
│   └── mock-plugin/          Mock-Server, der das Plugin für die App-Entwicklung spielt
├── presets/                  Mitgelieferte Preset-Dateien (*.preset.json) + Schema
├── plugin/
│   └── BaseClassStudio/      UE-Plugin (BaseClassStudio.uplugin, Source/…)
├── tests/
│   ├── snapshots/            Erwartete Generator-Ausgaben
│   └── matrix/               Minimales UE-Projekt für die Build-Testmatrix
├── prototype/preview/        Interaktive Preview aus der Konzeptphase
└── docs/                     Diese Dokumentation
```

## Plugin-Aufbau

```mermaid
classDiagram
    direction LR
    class FBaseClassStudioEditorModule {
        +StartupModule()
        +ShutdownModule()
        -RegisterMenus()
        -OpenWindow()
    }
    class UBcsBridgeSubsystem {
        <<UEditorSubsystem>>
        -Port : int32
        -Token : FString
        +Start()
        +Stop()
        -HandleRequest(Method, Params) FJsonObject
        +BroadcastEvent(Name, Payload)
    }
    class UBcsWorkspaceIndex {
        <<UEditorSubsystem>>
        +GetSnapshot(Filter) FBcsWorkspaceSnapshot
        +GetBlueprintComponents(Path) TArray
        +GetActorTags(Level) TArray
        -OnAssetAdded()
        -OnAssetRemoved()
        -Cache : FBcsIndexCache
    }
    class UBcsActionExecutor {
        <<UEditorSubsystem>>
        +Plan(Request) FBcsPlan
        +Apply(Plan) FBcsApplyResult
        +RunPending()
        -WriteFiles()
        -AttachComponent(BP, Class, Parent)
        -ReparentWidget(WBP, Class)
    }
    class FBcsPendingActions {
        +Load()
        +Save()
        +Items : TArray
    }
    FBaseClassStudioEditorModule --> UBcsBridgeSubsystem
    UBcsBridgeSubsystem --> UBcsWorkspaceIndex
    UBcsBridgeSubsystem --> UBcsActionExecutor
    UBcsActionExecutor --> FBcsPendingActions
```

Benutzte Unreal-Schnittstellen (vor Umsetzung in einem Spike zu bestätigen):

| Zweck | Unreal-API |
|---|---|
| Assets auflisten ohne Laden | `IAssetRegistry` (`GetAssetsByClass`, Tags wie `ParentClass`, `NativeParentClass`) |
| Component-Baum eines Blueprints lesen und ändern | `USubobjectDataSubsystem` |
| Elternklasse eines Widget-Blueprints setzen | `FBlueprintEditorUtils::ReparentBlueprint` + Kompilieren |
| C++-Klassen und Properties | Reflection: `TObjectIterator<UClass>`, `TFieldIterator<FProperty>`, Flags `CPF_BlueprintVisible` |
| Level ohne Laden lesen (World Partition) | Actor-Deskriptoren über `UWorldPartition` bzw. Registry-Tags der External Actors |
| WebSocket-Server | Modul `WebSocketNetworking`, wie vom Remote-Control-Plugin genutzt ([ADR 0007](adr/0007-websocket-server-des-plugins.md)) |
| Undo | `FScopedTransaction` |

## App-Aufbau

```mermaid
flowchart LR
    subgraph UI["Oberfläche"]
        S1[1 Klasse] --> S2[2 Funktionen] --> S3[3 Schnittstellen] --> S4[4 Platzierung] --> S5[5 Code] --> S6[6 Schreiben]
        G[Klassen-Graph]
    end
    subgraph State["Zustand"]
        PJ[Projekt .bcsproj]
        WS[Workspace-Schnappschuss]
        CN[Verbindung]
    end
    subgraph Core["@bcs/core"]
        L[Preset-Lader + Schema-Prüfung]
        R[Regel-Engine]
        GN[Generator]
    end
    UI <--> PJ
    S3 --> WS
    S4 --> WS
    PJ --> R --> GN --> S5
    L --> R
    CN <--> WS
```

Die Schritte lösen das Problem der Preview, die alles auf einer Seite gezeigt hat. Der Graph bleibt als eigene Ansicht.

## Entwicklung ohne Unreal

```mermaid
flowchart LR
    A[App] <-- "gleiches Protokoll" --> M[mock-plugin<br/>Node-Prozess]
    M --> F[(Beispiel-Workspace<br/>JSON)]
    A <-- "gleiches Protokoll" --> P[Echtes Plugin<br/>im Editor]
```

Der Mock spricht dasselbe Protokoll wie das Plugin und liefert einen Beispiel-Workspace (Schiff, Gegner, Station). So lässt sich die Oberfläche komplett ohne Unreal entwickeln und in CI testen. Umgekehrt lässt sich das Plugin mit einem einfachen Test-Client ohne App prüfen.
