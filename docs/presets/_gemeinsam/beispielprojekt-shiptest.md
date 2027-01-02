# 🧪 Beispielprojekt ShipTest

← [Alle Presets](../README.md)

Ein neues Unreal-Projekt (UE 5.8) mit einem fahrbaren Schiff, auf dem du in der Ego-Perspektive herumläufst. Diese Seite führt durch die gemeinsamen Schritte und verweist für jedes Preset auf dessen eigene Setup-Seite. Windows und macOS gehen gleich, Unterschiede stehen dabei.

## Was am Ende geht

| | |
|---|---|
| 🧍 | an Deck laufen, während das Schiff fährt und sich in die Kurve legt |
| 🪑 | an der Brücke den Platz **HELM** übernehmen und das Schiff steuern, jederzeit sicher wieder aussteigen |
| 🛸 | eine Drohne starten, die das Schiff umkreist oder frei fliegt |
| ❤️ | jeden Teil des Schiffs beschädigen und zerstören |
| 🖥️ | an der Konsole einen Bildschirm mit Steuerstand und Live-Status bedienen |

```mermaid
flowchart LR
    F[🧍 BP_CrewCharacter] -- E --> H[🪑 HELM]
    H -- Tasten --> M[🚢 ShipMovementComponent]
    M -- bewegt --> S[BP_Ship]
    D[🛸 DroneCameraComponent] -- V --> S
    L[❤️ ShipHealthComponent] -- Zonen --> S
    S --- T[🖥️ HelmScreen<br/>WBP_Terminal]
    M -. Werte .-> T
    L -. Werte .-> T

    classDef p fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef ship fill:#2563eb,stroke:#1e40af,color:#ffffff
    class F,H,M,D,L,T p
    class S ship
```

## Fahrplan

| # | Schritt | Seite |
|:-:|---|---|
| 1 | Projekt, Plugin, Klassen, Build | hier, unten |
| 2 | Input-Assets anlegen | hier, unten |
| 3 | `BP_Ship` mit Meshes | hier, unten |
| 4 | Schiffsbewegung einbauen, Level mit oder ohne Wasser | [🚢 Schiffsbewegung › Setup](../ship_movement/details/setup-shiptest.md) |
| 5 | Platz HELM an der Brücke | [🪑 Terminal-Platz › Setup](../terminal_station/details/setup-shiptest.md) |
| 6 | Drohnenkamera | [🛸 Drohnenkamera › Setup](../drone_camera/details/setup-shiptest.md) |
| 7 | Lebenspunkte | [❤️ Lebenspunkte › Setup](../health/details/setup-shiptest.md) |
| 8 | Spielfigur und GameMode, erster Test | [🧍 Spielfigur › Setup](../crew_character/details/setup-shiptest.md) |
| 9 | Bildschirm mit HELM und Live-Status | [🖥️ Terminal › Setup](../terminal/details/setup-shiptest.md) |

Die Schritte 4 bis 7 gehen in beliebiger Reihenfolge, 8 braucht 4 und 5.

## 1. Projekt, Plugin, Klassen, Build

### Projekt anlegen

1. Unreal 5.8 starten, **Games > Blank**, **C++**, Name **`ShipTest`**. Mit diesem Namen passen die Klassen ohne Anpassung.
   - Windows: Visual Studio 2022 oder Rider. macOS: Xcode oder Rider.
2. **Edit > Plugins:** **Water** an (bringt *Buoyancy* mit), **Enhanced Input** prüfen. Editor neu starten.
3. **Project Settings > Input:** *Default Player Input Class* = `EnhancedPlayerInput`, *Default Input Component Class* = `EnhancedInputComponent` (meist schon so).

### Plugin und App

Editor schließen. Im Repo:

```bash
git pull
pnpm install
pnpm build:packages
pnpm build:plugin --install "<Pfad>/ShipTest/ShipTest.uproject"
```

Liegt die Engine nicht am Standardort, `--engine "<Ordner der Engine>"` anhängen.

### Klassen erzeugen

| Weg | So geht's |
|---|---|
| **App** | `pnpm dev`, Editor öffnen, *Tools > BaseClass Studio* verbinden, Klassen aus der Tabelle anlegen, **In Projekt schreiben** |
| **Kommandozeile** | `pnpm bcs generate examples/shiptest/shiptest.bcsproj --out "<Pfad>/ShipTest/Source/ShipTest/BaseClassStudio"`. Legt auch `ShipTest.bcsproj` neben die `.uproject`. Anderer Projektname: vorher `"module"` in der `.bcsproj` ändern |

| Klasse | Preset | Bausteine |
|---|---|---|
| `ShipMovementComponent` | 🚢 Schiffsbewegung | Standard |
| `TerminalStationComponent` | 🪑 Terminal-Platz | Standard |
| `DroneCameraComponent` | 🛸 Drohnenkamera | Standard |
| `CrewCharacter` | 🧍 Spielfigur | Standard |
| `ShipHealthComponent` | ❤️ Lebenspunkte und Schaden | Standard |
| `TerminalWidget` | 🖥️ Terminal | Standard, *Kontakt an Turmsystem übergeben* darf aus |
| `TerminalHelmContent` | 🪟 Terminal-Inhalt | *Kontaktkarte* aus, *HELM* an |
| `TerminalStatusContent` | 🪟 Terminal-Inhalt | *Kontaktkarte* aus, *Live-Status* an |

### `.Build.cs`

`Source/ShipTest/ShipTest.Build.cs` am sichersten ganz ersetzen (anderer Projektname: `ShipTest` an beiden Stellen ersetzen):

```csharp
using UnrealBuildTool;

public class ShipTest : ModuleRules
{
    public ShipTest(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] {
            "Core", "CoreUObject", "Engine", "InputCore",
            "EnhancedInput", "AssetRegistry",
            "UMG", "Slate", "SlateCore"
        });
    }
}
```

### Bauen

| System | So |
|---|---|
| Windows | `ShipTest.sln` in Visual Studio oder Rider, *Development Editor*, *Build* |
| macOS | Rechtsklick auf `ShipTest.uproject` > *Generate Xcode Project*, Schema *ShipTestEditor*, *Build* |

> Build-Fehler stehen im Ausgabefenster der IDE oder in der `Log.txt` des Unreal Build Tool: `%LOCALAPPDATA%\UnrealBuildTool\Log.txt` (Windows), `~/Library/Application Support/Epic/UnrealBuildTool/Log.txt` (macOS). `Saved/Logs/ShipTest.log` enthält keine Build-Fehler.

## 2. Input-Assets anlegen (einmal)

Editor öffnen, Konsole mit `^` bzw. `` ` ``:

```text
bcs.ShipMovement.CreateInput
bcs.TerminalStation.CreateInput
bcs.DroneCamera.CreateInput
bcs.Crew.CreateInput
```

Oder Knopf **Create Input Assets** im Details-Panel jeder Klasse. Die Assets liegen dann unter `Content/BaseClassStudio/Input/<Klasse>/`. Ohne diesen Schritt laufen Ersatz-Assets mit denselben Tasten und einer Warnung im Log. Tasten und Prioritäten: [Einrichtung › Tasten](einrichtung.md#tasten).

## 3. `BP_Ship` mit Meshes

*Content Browser* > *Add* > *Blueprint Class* > **Actor**, Name `BP_Ship`. Für den ersten Test reichen Würfel. **+X ist vorn, +Z oben.**

```text
BP_Ship                       Actor-Tag "Ship" (Class Defaults › Actor › Tags)
 └─ Hull           Static Mesh, Wurzel   Würfel, Scale 150 × 18 × 8 → 150 m × 18 m × 8 m
     ├─ Deck       Static Mesh           flache Platte oben, begehbar
     ├─ Bridge     Static Mesh           Brückenhaus vorne auf dem Deck
     │   └─ Console  Static Mesh         Steuerpult in der Brücke
     ├─ Mast       Static Mesh
     └─ Funnel     Static Mesh
```

Meshes, auf denen die Spielfigur läuft oder an die sie stößt, brauchen den *Component Tag* `CrewCollision`: [Kollision](../crew_character/details/kollision.md).

- **Hull** zur Wurzel machen: auf die *DefaultSceneRoot* ziehen.
- Alle Meshes *Movable*, Collision *BlockAll*.
- Für einen echten Test des Aussteigens die Brücke als Raum bauen: vier dünne Wände, Tür-Lücke, Dach.

Weiter mit Schritt 4 im [Fahrplan](#fahrplan).

## Wenn etwas anders aussieht

Schick die Ausgabe dieser Befehle aus dem Output Log:

```text
bcs.ShipMovement.List
bcs.ShipMovement.Input
bcs.TerminalStation.List
bcs.DroneCamera.List
bcs.Crew.List
bcs.Terminal.Windows
bcs.Terminal.List
```
