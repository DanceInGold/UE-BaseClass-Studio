# 04 Preset-System

Das ganze Tool baut auf Presets auf. Dieses Dokument beschreibt, woraus ein Preset besteht, wie Funktionen zusammengesetzt werden und wie das Dateiformat aussieht. Welche Presets es gibt, steht im [Preset-Katalog](presets/README.md).

## Begriffe

```mermaid
classDiagram
    direction TB
    class Katalog {
        presets : Preset[]
        bausteine : Baustein[]
    }
    class Preset {
        id : string
        label : string
        standardGrundtyp : Grundtyp
        funktionen : BausteinId[]
        standardAktiv : BausteinId[]
        empfohleneModule : BausteinId[]
        multiplayer : Netz
    }
    class Baustein {
        id : string
        label : string
        beschreibung : string
        gruppe : system | thema | allgemein
        grundtypen : Grundtyp[]
        benoetigt : BausteinId[]
        schliesstAus : BausteinId[]
        parameter : Parameter[]
        editor : flugprofil (optional)
        ausgaben : Ausgabe[]
        slots : Slots
        multiplayer : Netz
    }
    class Netz {
        status : ja | eingeschraenkt | nein | lokal
        hinweis : string
    }
    class Parameter {
        key : string
        typ : float | int | bool | string | tag | quelle | wert | enum | flugetappen
        standard
        min / max
    }
    class Ausgabe {
        typ : bool | int32 | float | FVector | Enum | TObjectPtr<A…> | TArray<F…> | …
        standard : Anfangswert in der Struct
        name : string
        label : Anzeigename (optional)
        einheit : string (optional)
        ausdruck : string
    }
    class Slots {
        includesH, includesCpp
        forward
        publicProperties, protectedProperties
        publicFunctions, protectedFunctions
        ctor, beginPlay, tick
        definitions
        replicated
        sharedTypes
    }
    class Grundtyp {
        <<enumeration>>
        Actor
        ActorComponent
        SceneComponent
        UserWidget
    }
    Katalog "1" o-- "*" Preset
    Katalog "1" o-- "*" Baustein
    Preset ..> Baustein : listet
    Baustein *-- Parameter
    Baustein *-- Ausgabe
    Baustein *-- Slots
    Baustein *-- Netz
    Preset *-- Netz
    Baustein ..> Grundtyp : erlaubt
```

- **Baustein** (in der Oberfläche „Funktion“): die kleinste Einheit. Bringt Code-Schnipsel für bestimmte Stellen der Klasse mit (Slots), dazu Regeln, Parameter und Ausgaben.
- **Preset**: eine thematische Zusammenstellung von Bausteinen mit einem vorgeschlagenen Grundtyp und Standardauswahl. Ein Preset enthält selbst keinen Code.
- **Gruppen**: `system` (Systembasis für alle Schiffssysteme), `thema` (gehört zu genau einem Preset), `allgemein` (in jedem Preset nutzbar).
- **Ausgabe**: ein Wert, den andere Klassen lesen können. Alle Ausgaben aktiver Bausteine bilden zusammen die Daten-Struct der Klasse (siehe [Schnittstellen](06-schnittstellen.md)). Optional mit `label` (Anzeigename, z. B. „Munition“) und `einheit` (`cm`, `cm/s`, `°`, `°/s`, `s`, `kW`, `kn`). Beides landet als `meta=(DisplayName, Units, BcsUnit)` am Feld, die Struct selbst ist mit `meta=(BcsData)` markiert. So bietet die [Werteliste](presets/terminal_content/details/werteliste.md) jede Ausgabe im Dropdown an. `Units` steht nur bei Einheiten, die Unreal kennt, `BcsUnit` immer.

## Multiplayer-Kennzeichnung

Jedes Preset und jeder Baustein trägt ein Feld `multiplayer` mit einem dieser Werte. Die App zeigt es als Symbol neben der Funktion (FR-P15).

| Status | Symbol | Bedeutung |
|---|---|---|
| `ja` | 🟢 | Funktioniert mit dem Baustein „Replikation“ ohne weitere Arbeit: Logik läuft auf dem Server, Werte werden repliziert. |
| `eingeschraenkt` | 🟡 | Zustand wird repliziert, aber etwas fehlt noch, meist ein Server-RPC für Eingaben vom Client oder Vorhersage. Der Hinweis sagt, was. |
| `nein` | 🔴 | Nicht für Multiplayer gedacht. |
| `lokal` | ⚪ | Läuft nur auf dem eigenen Rechner und braucht kein Netzwerk (Widgets, Debug-Anzeige). Verträgt sich mit Multiplayer. |

Der Status eines Presets ist der schlechteste seiner **Standard**-Bausteine. Schaltet der Nutzer einen eingeschränkten Baustein dazu, zeigt die App das an der Klasse.

## Grundtypen

| Grundtyp | Basis | Präfix | Typisch für | Hat Transformation | Tick |
|---|---|---|---|---|---|
| Actor | `AActor` | `A` | eigenständige Objekte, Stationen | ja | `Tick` |
| Actor Component | `UActorComponent` | `U` | Logik ohne Position: Energie, Antrieb, Navigation | nein | `TickComponent` |
| Scene Component | `USceneComponent` | `U` | Logik mit Position: Radar-Mast, Geschütz | ja | `TickComponent` |
| Pawn | `APawn` | `A` | steuerbare Objekte | ja | `Tick` |
| Character | `ACharacter` | `A` | Spielfiguren mit Kapsel und Laufbewegung | ja | `Tick` |
| User Widget | `UUserWidget` | `U` | Anzeigen und HUD | nein | `NativeTick` |

Daraus folgen Regeln wie: „Auf Ziel ausrichten“ braucht eine Transformation, also nur Actor oder Scene Component. Die Systembasis ist für Widgets ausgeblendet. Pawn und Character verhalten sich im Generator wie Actor (`{{#if base.actor}}` ist wahr), dazu gibt es `base.pawn` und `base.character`.

### An/Aus-Schalter

Jede Component-Klasse (Actor Component, Scene Component) bekommt vom Generator einen Schalter, ohne dass ein Baustein etwas tun muss:

- `bStartEnabled` im Details-Panel, `SetComponentEnabled(bool)` und `IsComponentEnabled()` für Blueprints. Darunter liegt `Activate`/`Deactivate` von Unreal, also hört auch der Tick auf.
- Konsole `bcs.<Kurzname>.Enable <0|1|toggle> [ActorFilter]`.
- Bausteine fragen `IsBcsEnabled()` ab, bevor sie in Timern, Events oder Eingaben etwas tun. Bei Actors, Pawns und Characters ist das immer `true`.
- Wer beim Abschalten aufräumen muss (z. B. der Terminal-Platz setzt die Figur heraus), überschreibt `Deactivate`.

## Slots: wo Code landet

Jeder Baustein füllt nur die Slots, die er braucht. Der Generator sammelt alle Slots der aktiven Bausteine in einer festen Reihenfolge und setzt daraus die Dateien zusammen.

```mermaid
flowchart LR
    subgraph H["Header (.h)"]
        h1[includesH] --> h2[forward] --> h3[publicProperties] --> h4[publicFunctions] --> h5[protectedProperties] --> h6[protectedFunctions]
    end
    subgraph CPP["Quelle (.cpp)"]
        c1[includesCpp] --> c2[ctor] --> c3[beginPlay] --> c4[tick] --> c5[definitions]
    end
    subgraph SH["Gemeinsame Typen"]
        s1[sharedTypes]
    end
```

Die Reihenfolge der Bausteine ist fest: Systembasis, dann die Themen-Bausteine in der Reihenfolge von `funktionen` im Preset, dann allgemeine Bausteine nach ihrem Feld `reihenfolge`. So bleibt die Ausgabe deterministisch, egal in welcher Reihenfolge jemand die Funktionen anklickt.

| Slot | Landet in | Hinweis |
|---|---|---|
| `includesH` | Header, nach `CoreMinimal.h` und der Basisklasse | selten nötig, Forward-Deklarationen bevorzugen |
| `forward` | Header, `class X;` | |
| `publicProperties`, `publicFunctions` | Header, `public:` | |
| `protectedProperties`, `protectedFunctions` | Header, `protected:` | |
| `includesCpp` | Quelle, sortiert und ohne Doppelte | `Engine/World.h`, `TimerManager.h` und `GameFramework/Actor.h` ergänzt der Generator selbst, wenn der Code sie braucht |
| `ctor` | Konstruktor | Widgets haben keinen, dort wird der Slot ignoriert. Heißt nicht `constructor`, weil das in JavaScript jedes Objekt schon hat |
| `beginPlay` | `BeginPlay` bzw. `NativeConstruct` bei Widgets | |
| `tick` | `Tick`, `TickComponent` bzw. `NativeTick` | Zeilen mit `#` am Anfang werden nicht eingerückt |
| `endPlay` | `EndPlay` bzw. `NativeDestruct` bei Widgets | wird nur erzeugt, wenn ein Baustein etwas beiträgt. Klassen mit Eingaben geben hier ihre Mapping Contexts frei |
| `definitions` | Quelle, nach Konstruktor, BeginPlay und Tick | |
| `replicated` | Liste von Property-Namen | nur wirksam, wenn „Replikation“ aktiv ist: daraus entsteht `GetLifetimeReplicatedProps` |
| `interfaces` | Klassenkopf, `class … : public UUserWidget, public I…` | Schnittstellen, die die Klasse zusätzlich erfüllt, z. B. `IBcsTerminalContent`. Die Schnittstelle selbst kommt über `sharedTypes` |
| `sharedTypes` | gemeinsamer Header `BCS_SharedTypes.h` | Einträge mit `key`, `code` und optional `includes` (Header, die vor dem `.generated.h` eingebunden werden, z. B. `UObject/Interface.h`). Gleicher Schlüssel aus mehreren Klassen erscheint einmal |

Einträge, die nach dem Einsetzen der Platzhalter leer sind, fallen weg. So kann ein Baustein ganze Properties mit `{{#if}}` an Bedingungen knüpfen.

Gibt es keine Tick-Beiträge, wird Tick im Konstruktor abgeschaltet (`PrimaryActorTick.bCanEverTick = false` bzw. `PrimaryComponentTick`). Gibt es keine gemeinsamen Typen, wird der gemeinsame Header nicht eingebunden.

## Regeln

```mermaid
flowchart TD
    Start([Nutzer schaltet Baustein X ein]) --> G{Grundtyp erlaubt?}
    G -- nein --> Gesperrt[Gesperrt, Grund anzeigen]
    G -- ja --> A{Schließt X etwas Aktives aus?}
    A -- ja --> Konflikt[Konflikt anzeigen, nichts ändern]
    A -- nein --> B[Abhängigkeiten von X rekursiv einschalten]
    B --> P[Parameter mit Standardwerten belegen]
    P --> Q[Quellen- und Wert-Parameter aus Workspace vorschlagen]
    Q --> Ende([Vorschau neu erzeugen])

    Start2([Nutzer schaltet Baustein Y aus]) --> D[Alle Bausteine, die Y benötigen, rekursiv ausschalten]
    D --> Info[Anzeigen, was mit ausgeschaltet wurde]
    Info --> Ende

    Start3([Nutzer wechselt Grundtyp]) --> E[Nicht mehr erlaubte Bausteine ausschalten]
    E --> D
```

Regeln werden in `@bcs/core` geprüft, nicht in der Oberfläche. So gelten sie auch für die CLI und die Build-Testmatrix.

### Abhängigkeiten im aktuellen Katalog

```mermaid
flowchart LR
    finder[Ziele finden]
    e_contacts[Erfassung: Kontakte erfassen] --> finder
    e_list[Erfassung: Erfassungsliste und Auswahl] --> finder
    e_iff[Erfassung: Freund-Feind-Kennung] --> finder
    e_debug[Erfassung: Debug und Konsolenbefehle] --> e_list
    tu_fire[Turmsystem: Auslösen] --> tu_core[Turmsystem: Teile, Sockets und Ausrichtung]
    tu_ammo[Turmsystem: Munition und Nachladen] --> tu_fire
    tu_heat[Turmsystem: Überhitzung] --> tu_fire
    tu_shot[Turmsystem: Projektil und Trefferchance] --> tu_fire
    tu_zones[Turmsystem: Sperrzonen] --> tu_core
    tu_range[Turmsystem: Reichweite] --> tu_core
    tu_debug[Turmsystem: Debug und Konsolenbefehle] --> tu_core
    p_over[Energie: Überlast-Abschaltung] --> p_load[Energie: Verbraucher-Last]
    p_over --> p_out[Energie: Leistung]
    ui_bind[Anzeige: Gelesene Werte anzeigen] --> consume[Werte lesen von …]
    tm_aim[Terminal: Kontakt an Turmsystem übergeben] --> tm_core[Terminal: Grundgerüst mit Fenstern]
    tm_debug[Terminal: Debug und Konsolenbefehle] --> tm_core
    tc_map[Terminal-Inhalt: Kontaktkarte] --> tc_core[Terminal-Inhalt: Grundgerüst]
    tc_chart[Terminal-Inhalt: Seekarte] --> tc_map
    tc_nav[Terminal-Inhalt: Lageanzeige] --> tc_core
    tc_status[Terminal-Inhalt: Live-Status] --> tc_core
    tc_helm[Terminal-Inhalt: HELM] --> tc_core
    tc_camera[Terminal-Inhalt: Kamerasicht] --> tc_core
    tc_control[Terminal-Inhalt: Steuerung mit der Maus] --> tc_camera
    mouse_control[Maussteuerung aus der Kamerasicht] --> cam[Kamera für Terminal]
    ts_cursor[Terminal-Platz: Mauszeiger] --> ts_core[Terminal-Platz: Grundgerüst]
    ts_zoom[Terminal-Platz: Mausradzoom] --> ts_core
    ts_control[Terminal-Platz: Komponenten vom Bildschirm aus mit der Maus steuern] --> ts_cursor
    tc_values[Terminal-Inhalt: Werteliste] --> tc_core
    tc_gauges[Terminal-Inhalt: Anzeigen] --> tc_core
    tc_debug[Terminal-Inhalt: Debug und Konsolenbefehle] --> tc_core
    tc_atc[Terminal-Inhalt: Tower] --> tc_core
    tc_aircraft[Terminal-Inhalt: Flugzeugliste] --> tc_core
    ap_auto[Flughafen: Auto-Erkennung] --> ap_core[Flughafen: Landebahnen aus Sockets]
    ap_flights[Flughafen: Zufällige Flüge zur Hauptbasis] --> ap_core
    ap_landing[Flughafen: Auslöser bei Landung] --> ap_core
    ap_debug[Flughafen: Debug und Konsolenbefehle] --> ap_core
    fx_value[Effekte: Auslöser aus Werten] --> fx_core[Effekte: Gruppen, Sockets und Verzögerung]
    fx_runway[Effekte: Auslöser Landebahnen] --> fx_core
    fx_motion[Effekte: Klappen und bewegte Teile] --> fx_core
    fx_debug[Effekte: Debug und Konsolenbefehle] --> fx_core
    ac_debug[Flugzeug: Debug und Konsolenbefehle] --> ac_core[Flugzeug: Flugphasen]
    ac_crash[Flugzeug: Absturz] --> ac_core
    ws_coast[Weltsystem: Küsten bauen] --> ws_tiles[Weltsystem: Kartendaten laden]
    ws_tiles --> ws_core[Weltsystem: Koordinaten und Schiff]
    ws_wrap[Weltsystem: Umlauf bei 180 Grad] --> ws_core
    ws_ice[Weltsystem: Packeis] --> ws_core
    ws_ocean[Weltsystem: Ozean und Himmel mitnehmen] --> ws_core
    ws_zones[Weltsystem: Zonen] --> ws_core
    ws_debug[Weltsystem: Debug und Konsolenbefehle] --> ws_core
    sp_sea[Spawner: Sichere Orte auf See] --> sp_core[Spawner: Klassen, Anzahl und Entfernung]
    sp_zone[Spawner: Auslöser Zone] --> sp_core
    sp_remove[Spawner: Aufräumen] --> sp_core
    sp_debug[Spawner: Debug und Konsolenbefehle] --> sp_core
    mm_widget[Hauptmenü: Knöpfe und Texte] --> mm_core[Hauptmenü: Blick und Kamerafahrt]
    mm_save[Hauptmenü: Speichern und Laden] --> mm_core
    mm_harbor[Hauptmenü: im Hafen am Pier liegen] --> mm_core
    mm_debug[Hauptmenü: Debug und Konsolenbefehle] --> mm_core
    ai_land[Schiffs-KI: Nicht auf Grund laufen] --> ai_core[Schiffs-KI: Fahren, Zustände und Befehle]
    ai_traffic[Schiffs-KI: Anderen Schiffen ausweichen] --> ai_core
    ai_patrol[Schiffs-KI: Patrouille] --> ai_core
    ai_fight[Schiffs-KI: Ziel und Verhalten] --> ai_core
    ai_debug[Schiffs-KI: Debug und Konsolenbefehle] --> ai_core
    cd_debug[Schaden bei Berührung: Debug und Konsolenbefehle] --> cd_core[Schaden bei Berührung]
    si_debug[Sinken: Debug und Konsolenbefehle] --> si_core[Sinken: Auslöser, Varianten und Dauer]
```

Pfeil bedeutet „benötigt“.

## Eigener Editor für Parameter

`"editor": "flugprofil"` zeigt in der App statt einzelner Felder einen Graphen (bisher nur `ac_core`, siehe [Flugprofil](presets/aircraft/details/flugprofil.md)). Er bearbeitet den Parameter `stages` vom Typ `flugetappen`: Etappen und Tempo-Punkte als JSON-Text (`{ stages, speeds }`), die der Generator zu `FlightStages.Add(...)`- und `FlightSpeeds.Add(...)`-Zeilen im Konstruktor macht. Eine reine Etappenliste der alten Form liest er weiter. Parameter, die der Editor nicht kennt, erscheinen weiter als Felder.

## Eingaben (Input Actions)

Tasten stehen nie im Code. Ein Baustein beschreibt seine Eingaben als Daten, der Generator macht daraus Enhanced-Input-Code:

```json
"eingabeGruppen": [ { "name": "Ship", "prioritaet": 1, "beimStartAktiv": true } ],
"eingaben": [
  { "name": "Throttle", "label": "Fahrhebel", "typ": "axis1d", "gruppe": "Ship",
    "tasten": [ { "taste": "W" }, { "taste": "S", "negieren": "X" } ],
    "bindungen": [ { "ereignis": "Triggered", "funktion": "OnThrottleInput" },
                   { "ereignis": "Completed", "funktion": "OnThrottleInput" } ] }
]
```

| Feld | Bedeutung |
|---|---|
| `eingabeGruppen[].name` | eine Gruppe wird ein Mapping Context `IMC_<Kurzname>_<Gruppe>` |
| `prioritaet` | Priorität beim Hinzufügen. Höher gewinnt dieselbe Taste. Änderbar über `<Gruppe>InputPriority` |
| `beimStartAktiv` | Gruppe wird bei `PushInput` gleich aktiv. Sonst schaltet der Baustein sie mit `SetInputGroupActive` |
| `eingaben[].typ` | `bool`, `axis1d`, `axis2d` |
| `tasten[]` | Standardtasten mit Unreal-Namen (`W`, `Mouse2D`, `Gamepad_LeftX`). `negieren` (`X`, `Y`, `XY`) und `tauschen` (Y auf X, für W/S an einer 2D-Achse) werden zu Modifiern |
| `bindungen[]` | `ETriggerEvent` und Name der Funktion des Bausteins, die `const FInputActionValue&` bekommt |

Die Gruppe muss im eigenen Baustein oder in einem benötigten Baustein stehen. Namen von Eingaben und Gruppen müssen in einer Klasse eindeutig sein.

Was jede Klasse mit Eingaben bekommt:

- Pro Eingabe `TSoftObjectPtr<UInputAction> <Name>Action`, pro Gruppe `TSoftObjectPtr<UInputMappingContext> <Gruppe>InputContext`, mit Standardpfad `/Game/BaseClassStudio/Input/<Kurzname>/`.
- `PushInput(APlayerController*)` und `PopInput()`. Die Klasse legt ihren eigenen `UEnhancedInputComponent` auf den Controller, bindet dort ihre Funktionen und fügt die Mapping Contexts hinzu. `EndPlay` ruft `PopInput`.
- `SetInputGroupActive`, `IsInputGroupActive`, `GetInputPlayer`.
- Knopf **Create Input Assets** (`CallInEditor`) und `bcs.<Kurzname>.CreateInput`: legt die Assets mit den Standardtasten an und speichert sie. Vorhandene bleiben unverändert.
- Fehlen die Assets im Spiel, baut die Klasse Ersatz-Objekte mit denselben Tasten und warnt im Log.
- `LogInput()` und `bcs.<Kurzname>.Input [ActorFilter]`.

Für den Build braucht das Modul `EnhancedInput` und `AssetRegistry` in der `.Build.cs`.

## Dateiformat

Presets liegen als `presets/themes/<id>.preset.json`, Bausteine als `presets/bausteine/<id>.baustein.json`, die Schemas in `presets/schema/`. JSON, weil App (TypeScript) und Plugin (Unreal hat einen eingebauten JSON-Parser) es ohne Zusatzbibliothek lesen und weil sich ein JSON-Schema für Editor-Unterstützung und CI-Prüfung schreiben lässt. Entscheidung: [ADR 0002](adr/0002-presets-als-daten.md).

### Code-Schnipsel und Platzhalter

Schnipsel sind Text mit Platzhaltern in doppelten geschweiften Klammern. Es gibt nur `{{#if}}`, `{{else}}`, `{{#unless}}` und `{{#each}}`, bewusst keine Ausdrücke, Vergleiche oder Funktionen. Was komplexer ist, rechnet der Generator vorab aus und stellt es als Wert bereit (zum Beispiel `decide.expr`), oder es gehört in einen eigenen Baustein.

`{{#each}}` gibt es nur für Listen, deren Länge erst der Nutzer bestimmt, etwa die gelesenen Werte der Anzeige. Darin stehen `{{this}}`, `{{this.name}}`, `{{@index}}`, `{{@first}}` und `{{@last}}` bereit, äußere Platzhalter wie `{{Class}}` bleiben sichtbar.

Unbekannte Platzhalter sind ein Fehler, kein leerer Text. Tippfehler im Katalog fallen dadurch bei `pnpm validate:presets` bzw. in den Tests auf.

| Platzhalter | Bedeutung | Beispiel |
|---|---|---|
| `{{Class}}` | voller Klassenname der Base | `UDetectionComponentBase` |
| `{{Short}}` | Kurzname ohne Präfix und Suffix | `Detection` |
| `{{Api}}` | Export-Makro des Moduls | `SPACEGAME_API` |
| `{{Location}}` | Position je nach Grundtyp | `GetComponentLocation()` oder `GetActorLocation()` |
| `{{Owner}}` | Besitzer-Actor je nach Grundtyp | `GetOwner()` oder `this` |
| `{{HasAuthority}}` | Authority-Prüfung je nach Grundtyp | `GetOwner()->HasAuthority()` |
| `{{UserClass}}` | eigene Klasse des Nutzers | `UDetectionComponent` |
| `{{Forward}}` | Blickrichtung je nach Grundtyp | `GetForwardVector()` |
| `{{ModeEnum}}` | Enum der Entscheidung | `EDetectionMode` |
| `{{DataStruct}}` | Daten-Struct der Klasse | `FDetectionData` |
| `{{param.key}}` | Wert eines Parameters dieses Bausteins, fertig formatiert | `5000.f`, `120`, `true`, `Enemy` |
| `{{params.finder.radius}}` | Parameter eines anderen aktiven Bausteins | `8000.f` |
| `{{#if has.sys_state}}…{{/if}}` | nur wenn Baustein aktiv | |
| `{{#if base.scene}}…{{/if}}` | nur bei Grundtyp (`actor`, `actorComponent`, `scene`, `widget`, `transform`) | |
| `{{#if provides}}` | Klasse hat Ausgaben, also eine Daten-Struct | |
| `{{#if flag.finder.useClass}}` | Bool-Parameter eines aktiven Bausteins als echter Wahrheitswert (`{{param.x}}` ist Text und deshalb immer „wahr“) | |
| `{{#if flag.rotate.targetFrom.input}}` | Enum-Parameter: je Option ein Wahrheitswert | |
| `{{OwnerName}}`, `{{ItemOwnerName}}` | Name des Besitzer-Actors als `FString`, im Klassenkörper bzw. in einer Lambda über `Item` (Konsolenbefehle) | `GetOwner()->GetName()` |
| `{{aim.expr}}` | Ziel für „Auf Ziel ausrichten“: eigene Zielsuche oder gelesenes Ziel | `GetBestTarget()`, `LastShipDetectionData.SelectedTarget.Get()` |
| `{{src.type}}`, `{{src.var}}`, `{{src.short}}`, `{{src.include}}`, `{{src.event}}`, `{{src.dataStruct}}` | gewählte Quelle von „Werte lesen von …“ | `UShipDetectionComponentBase`, `ShipDetectionSource` |
| `{{#if src.valid}}`, `{{#if src.generated}}`, `{{#if src.polled}}`, `{{#if src.isActor}}`, `{{#if findByTag}}` | Art der Quelle und wie sie gefunden wird | |
| `{{#each fields}}` | gelesene Werte mit `name`, `type`, `expr`, `init`, `textExpr` | |
| `{{decide.expr}}`, `{{decide.label}}` | Ausdruck und Name des Werts für die Entscheidung | `static_cast<float>(LastShipDetectionData.HostileCount)` |
| `{{#each repProps}}` | alle replizierten Properties der Klasse | `State`, `Ammo`, `Data` |

Parameter werden nach Typ formatiert: `float` als `5000.f` oder `0.5f`, `int` als ganze Zahl, `bool` als `true`/`false`. Texte und Tags werden auf ASCII ohne Anführungszeichen gebracht (`Pirat "böse"` wird zu `Piratboese`), damit der erzeugte Code immer kompiliert und keine Kodierungsprobleme mit MSVC bekommt.

### Beispiel: Baustein „Turmsystem: Munition und Nachladen“ (gekürzt)

```json
{
  "$schema": "../schema/baustein.schema.json",
  "schemaVersion": 1,
  "version": 1,
  "id": "tu_ammo",
  "label": "Munition und Nachladen",
  "beschreibung": "Vorrat pro Magazin, Nachladen mit Dauer, von Hand oder automatisch, wenn leer.",
  "gruppe": "thema",
  "grundtypen": ["SceneComponent"],
  "benoetigt": ["tu_core", "tu_fire"],
  "schliesstAus": [],
  "multiplayer": { "status": "lokal", "hinweis": "Vorrat und Nachladen werden nicht repliziert." },
  "parameter": [
    { "key": "maxAmmo", "label": "Magazin", "typ": "int", "standard": 30, "min": 1 },
    { "key": "reloadTime", "label": "Nachladedauer", "typ": "float", "standard": 3, "min": 0, "einheit": "s" }
  ],
  "ausgaben": [
    { "typ": "int32", "name": "Ammo", "label": "Munition", "ausdruck": "Ammo" },
    { "typ": "float", "name": "AmmoRatio", "label": "Munition Anteil", "ausdruck": "MaxAmmo > 0 ? static_cast<float>(Ammo) / MaxAmmo : 0.f" }
  ],
  "slots": {
    "publicProperties": [
      "UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=\"Turret|Ammo\", meta=(ClampMin=\"1\"))\nint32 MaxAmmo = {{param.maxAmmo}};",
      "UPROPERTY(EditAnywhere, BlueprintReadWrite, Category=\"Turret|Ammo\", meta=(ClampMin=\"0\"))\nint32 Ammo = {{param.maxAmmo}};"
    ],
    "publicFunctions": [
      "UFUNCTION(BlueprintCallable, Category=\"Turret|Ammo\")\nvoid ConsumeAmmo(int32 Count);"
    ],
    "definitions": [
      "void {{Class}}::ConsumeAmmo(int32 Count)\n{\n\tAmmo = FMath::Max(0, Ammo - Count);\n\tif (Ammo == 0 && bAutoReload)\n\t{\n\t\tReload();\n\t}\n}"
    ]
  }
}
```

### Beispiel: Preset „Turmsystem“

```json
{
  "$schema": "../schema/preset.schema.json",
  "id": "turret",
  "label": "Turmsystem",
  "version": 4,
  "standardGrundtyp": "SceneComponent",
  "funktionen": ["tu_core", "tu_fire", "tu_ammo", "tu_heat", "tu_zones", "tu_range", "tu_debug"],
  "standardAktiv": ["sys_state", "sys_power", "tu_core", "tu_fire", "tu_ammo", "tu_zones", "tu_range", "tu_debug"],
  "empfohleneModule": [],
  "multiplayer": { "status": "eingeschraenkt", "hinweis": "Zustand wird repliziert. Feuern vom Client braucht einen Server-RPC, den es noch nicht als Baustein gibt." }
}
```

### Veraltete Parameter

Kennt ein Baustein nach einer neuen Version einen gespeicherten Parameter nicht mehr, meldet die App ihn als ignoriert. Er wirkt nicht auf den Code. Im Schritt *Funktionen* entfernt der Button **Veraltete Parameter entfernen** solche Werte, alle anderen bleiben (`removeUnknownParams` in `rules.ts`).

### Versionierung

- Jede Preset-Datei hat eine `version`. Eine `.bcsproj`-Datei merkt sich, mit welcher Version eine Klasse erzeugt wurde.
- Ändert sich ein Baustein so, dass vorhandener Nutzer-Code brechen kann (Property umbenannt, Funktion entfernt), steigt die Hauptversion. Das Tool zeigt beim Neu-Generieren einen Hinweis mit Diff.
- Das Schema selbst ist versioniert (`schemaVersion`), damit alte Preset-Dateien erkannt werden.

### Was die Prüfung abfängt

`pnpm validate:presets` (und beim Laden in der App) prüft jede Datei gegen das Schema und den Katalog als Ganzes:

- Verweise in `benoetigt`, `schliesstAus`, `funktionen`, `standardAktiv` zeigen auf vorhandene Bausteine.
- Keine zyklischen Abhängigkeiten.
- Ein Baustein erlaubt keinen Grundtyp, den seine Abhängigkeit nicht erlaubt.
- Standard-Bausteine eines Presets passen zu seinem Grundtyp und ihre Abhängigkeiten sind ebenfalls Standard.
- Alle Templates lassen sich parsen (offene Blöcke, unbekannte Tags).
- `Units` und `ForceUnits` in `meta` nennen nur Einheiten, die ein echter Build mit UE 5.8 schon angenommen hat (`cm`, `cm/s`, `deg`, `deg/s`, `s`). Unreal bricht bei einer unbekannten Einheit schon im Header-Tool ab. Alles andere, zum Beispiel kW, gehört in den `ToolTip`. Die Liste steht in `packages/core/src/uht.ts`.

## Wo Presets herkommen

```mermaid
flowchart LR
    Builtin[(Mitgeliefert<br/>presets/)] --> Merge[Katalog]
    Projekt[(Projekt-eigen<br/>Config/BaseClassStudio/Presets)] --> Merge
    Nutzer[(Nutzer-global<br/>App-Datenordner)] --> Merge
    Merge --> Check{Schema und Regeln gültig?}
    Check -- ja --> Use[In der App verfügbar]
    Check -- nein --> Warn[Fehler mit Datei und Zeile]
```

Bei gleicher ID gewinnt Projekt vor Nutzer vor mitgeliefert. So kann ein Team einen Baustein für sein Projekt anpassen, ohne das Tool zu forken.

Stand M1: Die CLI nimmt mehrere Ordner (`--presets a --presets b`, spätere gewinnen). Die App lädt zusätzliche Dateien über „Presets hinzufügen“. Projekt- und Nutzer-Ordner liest ab M2 die Desktop-Hülle automatisch.
