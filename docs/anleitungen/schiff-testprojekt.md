# Anleitung: Schiff-Testprojekt von Grund auf

Diese Anleitung baut in einem **neuen** Unreal-Projekt (UE 5.8) ein fahrbares Schiff, auf dem du als Spielfigur in der Ego-Perspektive herumläufst. Am Ende kannst du:

- an Deck laufen, während das Schiff fährt und sich in die Kurve legt,
- an der Brücke den Platz **HELM** übernehmen und das Schiff aus der Ego-Perspektive steuern,
- den Platz jederzeit wieder verlassen, auch bei voller Fahrt, ohne durch Boden oder Wände zu fallen,
- eine **Drohnenkamera** starten, die vom Schiff aufsteigt und nach hinten fliegt, dann im Orbit um das Schiff kreisen und zoomen oder frei in einem Bereich fliegen,
- jeden Teil des Schiffs über die **Lebenspunkte** beschädigen,
- jede Komponente an- und ausschalten.

Alle Tasten stehen in **Input Actions** und **Mapping Contexts**, die die Klassen selbst anlegen. Im Code ist keine Taste fest eingebaut.

Die Schritte sind auf Windows und macOS gleich. Wo sich etwas unterscheidet, steht es dabei.

## Überblick: Was du baust

| Klasse | Preset | Grundtyp | Aufgabe |
|---|---|---|---|
| `ShipMovementComponent` | Schiffsbewegung | Actor Component | Maschine, Ruder, Fahrt, Drehkreis, Krängung. Mit Wasserphysik oder ohne |
| `TerminalStationComponent` | Terminal-Platz (possessbar) | Scene Component | Ein Platz an einer Konsole. Seine Lage ist die feste Kameraposition. HELM ist so ein Platz |
| `DroneCameraComponent` | Drohnenkamera | Scene Component | Startet am eigenen Punkt, steigt auf, fliegt nach hinten. Orbit mit Zoom oder freier Flug |
| `CrewCharacter` | Spielfigur (Ego-Perspektive) | Character | Laufen, Umsehen, Springen, Sprinten, Interagieren. Steht ruhig auf dem fahrenden Deck |
| `ShipHealthComponent` | Lebenspunkte und Schaden | Actor Component | Erkennt die Meshes des Schiffs als Trefferzonen |

```mermaid
flowchart LR
    F[BP_CrewCharacter<br/>läuft auf dem Deck] -- E an der Konsole --> H[HELM<br/>TerminalStationComponent]
    H -- Eingaben --> M[ShipMovementComponent]
    M -- Kräfte oder Bewegung --> S[BP_Ship<br/>Rumpf und Aufbauten]
    B[BuoyancyComponent<br/>Water-Plugin] -- Auftrieb --> S
    D[DroneCameraComponent] -- V --> K[Drohnenkamera]
    L[ShipHealthComponent] -- Zonen --> S
```

Wer gerade die Tasten bekommt, regelt die **Priorität** der Mapping Contexts. Die höhere gewinnt:

| Priorität | Gruppe | Aktiv |
|---|---|---|
| 0 | Spielfigur (laufen, umsehen, E) und Drohne an/aus (V) | immer, solange du die Figur bist |
| 1 | Schiff (W/S, A/D, R, X) | während du an HELM sitzt |
| 3 | Platz (E verlassen, Maus umsehen, Alt Mauszeiger) | während du an HELM sitzt |
| 4 | Drohne (Maus, Mausrad, Tab) | während die Drohne fliegt |
| 5 | Drohne frei (WASD, Leertaste, Strg, Shift) | im freien Flug |
| 6 | Mauszeiger (Klick, Mausrad auf Bildschirme) | an HELM mit Alt eingeschaltet |

Darum kannst du an HELM sitzen, die Drohne starten und mit W/S weiter Fahrt machen, während die Maus die Drohne dreht. Im freien Flug gehört WASD der Drohne.

## 1. Neues Unreal-Projekt anlegen

1. Unreal 5.8 starten, **Games > Blank**, Projektart **C++**, Name **`ShipTest`**. Mit diesem Namen passen die Klassen ohne Anpassung. Bei einem anderen Namen trägst du in Schritt 3 deinen Modulnamen ein.
   - Windows: Visual Studio 2022 oder Rider muss installiert sein.
   - macOS: Xcode muss installiert sein, Rider geht auch.
2. Im Editor **Edit > Plugins**:
   - **Water** einschalten (bringt auch *Buoyancy* mit).
   - **Enhanced Input** ist in 5.8 schon an. Prüfen, dass es aktiv ist.
3. Editor neu starten, wenn er danach fragt.
4. **Edit > Project Settings > Input**: *Default Player Input Class* = `EnhancedPlayerInput`, *Default Input Component Class* = `EnhancedInputComponent`. Das ist im leeren Projekt meist schon so.

## 2. Plugin und App vorbereiten

1. Unreal-Editor schließen.
2. Im Repo-Ordner den aktuellen Stand holen und bauen:

   ```bash
   git pull
   pnpm install
   pnpm build:packages
   ```

3. Das BaseClass-Studio-Plugin ins neue Projekt legen (Pfad anpassen):

   ```bash
   pnpm build:plugin --install "<Pfad>/ShipTest/ShipTest.uproject"
   ```

   Liegt die Engine nicht am Standardort, hängst du `--engine "<Ordner der Engine>"` an.

## 3. Die fünf Klassen erzeugen

Es gibt zwei Wege. Beide ergeben dieselben Dateien.

### Weg A: in der App

1. `pnpm dev` starten, den Editor öffnen und unter **Tools > BaseClass Studio** verbinden.
2. Diese Klassen anlegen. Bei allen bleibt die **Standardauswahl** der Bausteine an:

   | Klassenname | Preset |
   |---|---|
   | `ShipMovementComponent` | Schiffsbewegung |
   | `TerminalStationComponent` | Terminal-Platz (possessbar) |
   | `DroneCameraComponent` | Drohnenkamera |
   | `CrewCharacter` | Spielfigur (Ego-Perspektive) |
   | `ShipHealthComponent` | Lebenspunkte und Schaden (zusätzlich *Schadensstufen*, *Zerstörung*, *Unreal-Schaden* an) |

3. **In Projekt schreiben**.

### Weg B: mit der Kommandozeile

Das Beispielprojekt `examples/shiptest/shiptest.bcsproj` enthält diese fünf Klassen und dazu die drei Terminal-Klassen aus der [Anleitung HELM-Terminal testen](terminal-helm-test.md). Die stören nicht, solange du sie nicht benutzt.

```bash
pnpm bcs generate examples/shiptest/shiptest.bcsproj --out "<Pfad>/ShipTest/Source/ShipTest/BaseClassStudio"
```

Heißt dein Projekt nicht `ShipTest`, vorher in der `.bcsproj` das Feld `"module"` auf deinen Modulnamen ändern.

Der Befehl legt außerdem `ShipTest.bcsproj` neben die `ShipTest.uproject` (oder ergänzt sie). Daraus kennt die App später alle Klassen im Projekt, zum Beispiel für die Projektübersicht.

### Module in der Build.cs

Öffne `Source/ShipTest/ShipTest.Build.cs`. Am sichersten ersetzt du den **ganzen Inhalt** durch diese Datei (bei anderem Projektnamen `ShipTest` an beiden Stellen ersetzen):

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

Die Datei ist C#: Ein fehlendes Komma, Anführungszeichen oder eine Klammer lässt das Unreal Build Tool abbrechen, bevor überhaupt C++ übersetzt wird. Die Meldung steht dann im Ausgabefenster der IDE oder in `%LOCALAPPDATA%\UnrealBuildTool\Log.txt` (Windows) bzw. `~/Library/Application Support/Epic/UnrealBuildTool/Log.txt` (macOS), nicht im Log des Editors.

`EnhancedInput` brauchen alle Klassen mit Tasten, `AssetRegistry` der Knopf, der die Input-Assets anlegt.

### Bauen

Editor geschlossen lassen und das Projekt bauen:

- **Windows:** `ShipTest.sln` in Visual Studio oder Rider öffnen, Konfiguration *Development Editor*, *Build*.
- **macOS:** Rechtsklick auf `ShipTest.uproject` > *Generate Xcode Project* (oder Rider), Schema *ShipTestEditor*, *Build*.

Danach den Editor öffnen.

> Schlägt der Build fehl, schick die Fehlermeldungen aus dem Ausgabefenster der IDE oder die `Log.txt` des Unreal Build Tool (Pfad oben). `Saved/Logs/ShipTest.log` ist das Log des Editors und enthält keine Build-Fehler.

## 4. Input-Assets anlegen (einmal)

Jede Klasse kennt ihre Standardtasten und legt daraus echte Assets an. Danach änderst du Tasten nur noch in den Assets.

1. Editor öffnen, Konsole mit `^` (deutsche Tastatur) bzw. `` ` `` öffnen.
2. Nacheinander eingeben:

   ```text
   bcs.ShipMovement.CreateInput
   bcs.TerminalStation.CreateInput
   bcs.DroneCamera.CreateInput
   bcs.Crew.CreateInput
   ```

   Alternativ gibt es in jedem Details-Panel der Klassen den Knopf **Create Input Assets** (Kategorie *Input*).
3. Im Content Browser liegt jetzt `Content/BaseClassStudio/Input/` mit je einem Ordner pro Klasse, z. B. `ShipMovement/IA_ShipMovement_Throttle` und `ShipMovement/IMC_ShipMovement_Ship`.

Vorhandene Assets werden nie überschrieben. Willst du die Standardtasten zurück, löschst du das Asset und legst es neu an. Fehlen die Assets im Spiel, nehmen die Klassen eingebaute Ersatz-Assets mit denselben Tasten und schreiben eine Warnung ins Output Log. Du kannst also auch ohne diesen Schritt testen.

## 5. Das Schiff bauen

### 5.1 Meshes

Für einen ersten Test reichen Würfel aus dem Editor. Wichtig ist die **Richtung: +X ist vorn, +Z oben**.

*Content Browser* > *Add* > *Blueprint Class* > **Actor**, Name `BP_Ship`. Darin:

```text
BP_Ship
 └─ Hull           (Static Mesh, Wurzel)       Würfel, Scale 150 × 18 × 8  → 150 m × 18 m × 8 m
     ├─ Deck       (Static Mesh)               flache Platte oben auf dem Rumpf, begehbar
     ├─ Bridge     (Static Mesh)               Würfel als Brückenhaus, vorne auf dem Deck
     │   └─ Console (Static Mesh)              kleiner Würfel als Steuerpult in der Brücke
     │       └─ HELM (TerminalStationComponent)
     ├─ Mast       (Static Mesh)
     ├─ Funnel     (Static Mesh)
     ├─ DroneStart (DroneCameraComponent)      hinten auf dem Deck
     ├─ ShipMovementComponent
     └─ ShipHealthComponent
```

- **Hull** zur Wurzel machen: auf die *DefaultSceneRoot* ziehen.
- Alle Meshes auf *Movable*. Collision der Meshes: *BlockAll* (Standard für Würfel). Die Spielfigur muss auf `Deck` stehen und von den Brückenwänden aufgehalten werden.
- Baue die Brücke als Raum mit Wänden, wenn du das sichere Verlassen bei Fahrt richtig prüfen willst: vier dünne Würfel als Wände, eine Tür-Lücke, ein Dach.

### 5.2 Schiffsbewegung

*Add* > `ShipMovementComponent`. Die Standardwerte passen schon zu einem Schiff mit 150 m, 9500 t und 35 kn. Die wichtigsten Regler:

| Einstellung | Standard | Was sie tut |
|---|---|---|
| `MaxSpeedKnots` | 35 | Höchstfahrt in Knoten |
| `AccelerationTime` | 100 s | Zeit bis 90 % der Höchstfahrt bei voller Maschine |
| `EngineSpoolUpTime` | 20 s | Maschine von 0 auf 100 %. Wie schnell der Motor hochdreht |
| `EngineSpoolDownTime` | 10 s | Maschine von 100 auf 0 % |
| `CoastDrag` | 0,004 | Zusätzliches Auslaufen. Höher = Schiff wird schneller langsamer |
| `ReverseThrustRatio` | 0,2 | Rückwärtsschub als Anteil |
| `MaxRudderAngle` | 35° | Hartruder |
| `RudderRate` | 5 °/s | Wie schnell das Ruder dreht |
| `RudderInputMode` | Incremental | A/D verstellt das Ruder und es bleibt stehen. *Spring Back* geht beim Loslassen zurück |
| `TurningCircleDiameter` | 675 m | Drehkreis bei Hartruder (etwa 4,5 Schiffslängen) |
| `YawResponseTime` | 6 s | Wie träge der Bug auf das Ruder reagiert |
| `TurnSpeedLoss` | 0,8 | Fahrtverlust in der Kurve |
| `MaxHeelAngle` | 6° | Größte Krängung in der Kurve |
| `HeelDirection` | IntoTurn | In die Kurve legen. *OutOfTurn* legt nach außen, wie viele echte Verdränger |
| `HeelResponseTime` | 4 s | Wie schnell sich die Krängung aufbaut |
| `MoveMode` | Auto | Mit Physik, wenn der Rumpf simuliert, sonst kinematisch |
| `bStartEnabled` | an | An/Aus-Schalter |

### 5.3 HELM, der Platz an der Brücke

1. *Add* > `TerminalStationComponent`, unter `Console` hängen, in `HELM` umbenennen.
2. **Lage = Kameraposition.** Setz die Komponente dorthin, wo die Augen des Steuermanns sind, etwa 60 cm hinter dem Pult und 170 cm über dem Boden der Brücke. Der rote Pfeil (X) zeigt in Blickrichtung, also nach vorn aus dem Fenster.
3. Details-Panel:

   | Einstellung | Wert |
   |---|---|
   | `StationName` | `HELM` |
   | `bPossessable` | an. Aus heißt: Der Platz lässt sich nicht übernehmen |
   | `InteractionRadius` | 200. So nah musst du mit dem Blick an die Kameraposition |
   | `TransitionTime` | 0,8 s für die Kamerafahrt in den Platz |
   | `ControlFilter` | `ShipMovement`. Leer geht auch: dann bekommt jede steuerbare Komponente des Schiffs die Eingaben |
   | `ExitOffset` | (-80, 0, -70). Wo du beim Verlassen bevorzugt stehst, relativ zur Kamera |

Beim Verlassen nimmt der Platz zuerst die Stelle, an der du eingestiegen bist (sie fährt mit dem Schiff mit), dann `ExitOffset`, dann zwei Ringe um die Kamera. Jede Stelle braucht Boden darunter, Platz für die Kapsel und keine Wand zwischen Einstieg und Stelle.

### 5.4 Drohnenkamera

1. *Add* > `DroneCameraComponent`, in `DroneStart` umbenennen, hinten auf das Deck setzen, etwa 2 m über dem Deck. **Hier startet die Drohne.**
2. Details-Panel, für den Anfang die Standardwerte:

   | Einstellung | Standard | Bedeutung |
   |---|---|---|
   | `LaunchTime` | 3 s | Dauer des Startflugs nach oben und hinten |
   | `OrbitPivotOffset` | (0, 0, 1000) | Mittelpunkt des Orbits relativ zum Schiff |
   | `OrbitDistance` | 12000 | 120 m Abstand im Orbit |
   | `MinDistance` / `MaxDistance` | 3000 / 40000 | Zoomgrenzen |
   | `bFollowShipYaw` | an | Der Orbit dreht mit dem Schiff mit |
   | `FreeAreaCenter` | (0, 0, 4000) | Mitte des freien Bereichs relativ zum Schiff |
   | `FreeAreaExtent` | (20000, 10000, 6000) | halbe Größe des Bereichs: 400 × 200 × 120 m |
   | `FreeSpeed` | 3000 | 30 m/s im freien Flug, Shift ×3 |
   | `ActivationRange` | 50000 | V funktioniert, solange du höchstens 500 m vom Schiff weg bist |

### 5.5 Lebenspunkte

1. *Add* > `ShipHealthComponent`.
2. Komponente wählen, **Create Zones From Meshes** klicken. Für jedes Static Mesh (`Hull`, `Deck`, `Bridge`, `Console`, `Mast`, `Funnel`) entsteht eine Zone.
3. Für `Hull` `bCritical` anhaken: Wird der Rumpf zerstört, ist das Schiff tot.

### 5.6 Kompilieren und speichern

## 6. Wasser oder ohne Wasser

Fang **ohne Wasser** an. So siehst du zuerst, ob Steuerung, Platz und Kamera stimmen, und nimmst dann die Wasserphysik dazu.

### 6.1 Ohne Wasser (kinematisch)

1. Neues Level: *File > New Level > Basic*.
2. Den Boden (*Floor*) auf **Scale 2000 × 2000 × 1** ziehen (20 km), damit das Schiff Platz hat.
3. `BP_Ship` ins Level ziehen, knapp über den Boden (der Rumpf darf den Boden nicht berühren, Z etwa 450).
4. Am Rumpf **Simulate Physics aus**. Mit `MoveMode` *Auto* fährt das Schiff dann kinematisch auf der Höhe, auf der es steht. Neigung in der Kurve gibt es trotzdem.

### 6.2 Mit Wasser (Water-Plugin und BuoyancyComponent)

1. Ins Level eine **Water Body Ocean** (oder *Water Body Lake*) aus *Place Actors > Water* ziehen und groß genug machen.
2. Im `BP_Ship` am Rumpf `Hull`:
   - **Simulate Physics an**.
   - *Linear Damping* 0,1, *Angular Damping* 0,5 für den Anfang.
3. *Add* > **Buoyancy** (die BuoyancyComponent des Water-Plugins). Darin:
   - **Pontoons** anlegen: 6 bis 10 Stück entlang des Rumpfs, links und rechts, jeweils an der Wasserlinie. *Radius* für den Anfang 400 bis 600. Sinkt das Schiff, Radius oder Anzahl erhöhen. Liegt es zu hoch, verringern.
   - **Apply Drag Forces In Water aus**. Fahrt, Auslaufen und Seitenwiderstand rechnet die `ShipMovementComponent`. Mit beiden zugleich wird das Schiff zu langsam und reagiert matschig.
4. `ShipMovementComponent`: `MoveMode` *Auto* oder *Physics*. Die Komponente gibt dem Rumpf Beschleunigungen, unabhängig von seiner Masse. Auftrieb, Stampfen und Rollen in den Wellen macht weiter das Water-Plugin.
5. `bApplyMassToBody` bleibt aus. Schalte es nur ein, wenn deine Pontoons auf 9500 t abgestimmt sind: dann setzt die Komponente die Masse des Rumpfs auf `MassTons`.

> Die Pontoon-Werte sind Startwerte zum Ausprobieren. Wie gut ein Rumpf schwimmt, hängt von deiner Form ab. Mit `bcs.ShipMovement.Debug 1` siehst du, ob die Komponente im Modus *Physics* läuft.

### 6.3 Schiff wippt zu stark: Wasserlage beruhigen

*Linear Damping* am Rumpf bremst jede Bewegung, also auch die Fahrt. Darum hat die `ShipMovementComponent` den Baustein **Wasserlage beruhigen** (`sm_stabilize`, Standard an). Er dämpft nur die **senkrechte Geschwindigkeit** und die Drehung um **Längs- und Querachse** (Rollen, Stampfen). Vortrieb, Seitenwiderstand und Kurs bleiben unberührt. Er wirkt nur mit Physik.

| Einstellung (Kategorie *Ship › Water*) | Standard | Wirkung |
|---|---|---|
| `bStabilizeInWater` | an | An/Aus |
| `HeaveDamping` | 1,0 | Dämpfung Auf und Ab pro Sekunde. 1 nimmt pro Sekunde etwa zwei Drittel der senkrechten Geschwindigkeit weg, 3 ist sehr ruhig |
| `MaxHeaveSpeed` | 100 cm/s | Darüber wird die senkrechte Geschwindigkeit schnell abgebaut. Gegen starkes Springen. 0 = keine Grenze |
| `RollDamping` | 0,8 | Dämpfung Rollen. Die Krängung in der Kurve bleibt, sie baut sich nur etwas langsamer auf |
| `PitchDamping` | 1,5 | Dämpfung Stampfen (Bug auf und ab) |

So stellst du es ein, ohne das Spiel zu beenden:

```text
bcs.ShipMovement.Stabilize 0              zum Vergleich aus
bcs.ShipMovement.Stabilize 1              wieder an
bcs.ShipMovement.Damping                  aktuelle Werte ins Output Log
bcs.ShipMovement.Damping 2 1 2.5          Auf/Ab 2, Rollen 1, Stampfen 2,5
bcs.ShipMovement.Damping 2 1 2.5 60       dazu höchstens 60 cm/s senkrecht
bcs.ShipMovement.List                     zeigt senkrechte Geschwindigkeit, Roll- und Stampfrate
```

Gefallen dir Werte, trägst du sie im `BP_Ship` an der `ShipMovementComponent` ein. Konsolenwerte gelten nur bis zum Ende des Spiels.

Damit es gar nicht erst stark wippt, hilft auch:

- Am Rumpf *Linear Damping* zurück auf 0,1 und *Angular Damping* auf 0,5 bis 1. Die Dämpfung macht jetzt die Komponente.
- Mehr und **kleinere Pontoons** statt weniger großer. Wenige große Pontoons tauchen ruckartig ein und aus und schaukeln das Schiff auf.
- Die Pontoons nicht unter, sondern **auf Höhe der Wasserlinie** setzen. Liegen sie tief, drückt der Auftrieb das Schiff hoch und es springt.

> Ob die Werte für deinen Rumpf passen, lässt sich nur im Spiel sehen. Fang mit den Standardwerten an und erhöhe `HeaveDamping` und `PitchDamping` in Schritten von 0,5.

## 7. Spielfigur und GameMode

1. *Add* > *Blueprint Class* > Elternklasse **CrewCharacter**, Name `BP_CrewCharacter`. Keine Änderung nötig. Die Kamera sitzt schon auf Augenhöhe.
2. *Add* > *Blueprint Class* > **Game Mode Base**, Name `BP_ShipGameMode`, *Default Pawn Class* = `BP_CrewCharacter`.
3. **World Settings** des Levels: *GameMode Override* = `BP_ShipGameMode`.
4. Einen **Player Start** auf das Deck stellen, etwa 1 m über dem Boden.

Die Figur steht auf dem fahrenden Deck ruhig, dreht mit dem Schiff mit und die Kamera neigt sich auf Wunsch mit (`bCameraFollowsDeckTilt`, Stärke `DeckTiltFactor`).

## 8. Testen

*Play* (*Selected Viewport*). Konsole jederzeit mit `^` bzw. `` ` ``.

### 8.1 Tasten

| Taste | Wo | Wirkung |
|---|---|---|
| W A S D | Figur | laufen |
| Maus | Figur | umsehen |
| Leertaste | Figur | springen |
| Shift | Figur | sprinten |
| E | Figur | Platz übernehmen, wenn du auf die Konsole schaust |
| E | an HELM | Platz verlassen |
| Alt (links) | an HELM | Mauszeiger an oder aus. Mit Zeiger steht die Kamera, Klick und Mausrad gehen an Bildschirme |
| Maus | an HELM | umsehen (70° zur Seite, 45° hoch und runter) |
| W / S | an HELM | Fahrhebel vor / zurück |
| D / A | an HELM | Ruder steuerbord / backbord |
| R | an HELM | Ruder mittschiffs |
| X | an HELM | Alle Maschinen stopp |
| V | überall | Drohne starten oder zurückholen |
| Maus / Mausrad | Drohne | um das Schiff drehen / zoomen |
| Tab | Drohne | Orbit oder freier Flug |
| W A S D, Leertaste, Strg, Shift | Drohne frei | fliegen, hoch, runter, schneller |

Gamepad-Belegungen liegen in denselben Assets.

### 8.2 Ablauf

| Schritt | Erwartung |
|---|---|
| 1. Über das Deck laufen | Die Figur steht stabil, kein Rutschen |
| 2. Zur Brücke gehen und auf die Konsole schauen | Hinweis *[Interact] HELM* oben links auf dem Bildschirm |
| 3. **E** drücken | Kamera fährt in 0,8 s weich in die HELM-Position, die Figur verschwindet |
| 4. **W** halten | Fahrhebel steigt, die Maschine folgt in ~20 s, das Schiff nimmt langsam Fahrt auf |
| 5. **D** antippen | Ruder geht mit 5 °/s nach steuerbord, der Bug folgt träge, das Schiff legt sich in die Kurve, die Kamera dreht und neigt sich mit |
| 6. **E** bei voller Fahrt | Kamera fährt zurück, die Figur steht hinter dem Pult auf dem Boden der Brücke, nicht in der Wand und nicht darunter |
| 7. Herumlaufen bei Fahrt und Kurve | Die Figur fährt mit, kein Ruckeln |
| 8. **V** | Drohne startet am `DroneStart`, steigt auf und fliegt nach hinten, dann Orbit |
| 9. Maus und Mausrad | Drehen um das Schiff, weich zoomen |
| 10. **Tab** | Freier Flug ohne Sprung. WASD, Leertaste, Strg. An der Grenze des Bereichs hält die Drohne an |
| 11. **Tab**, dann **V** | Zurück in den Orbit, dann zurück in die Figur |
| 12. An HELM sitzen und **V** | Drohne fliegt, W/S steuert weiter das Schiff |
| 13. **X** an HELM | Maschine stoppt, das Schiff läuft langsam aus |

### 8.3 Konsolenbefehle

`[Filter]` ist optional und schränkt auf Actors ein, deren Name den Text enthält, z. B. `Ship`. Bei den Terminal-Plätzen passt der Filter auch auf den Namen des Platzes, z. B. `HELM`.

**Schiffsbewegung**

| Befehl | Wirkung |
|---|---|
| `bcs.ShipMovement.Debug 1` | Anzeige über dem Schiff: Fahrt in kn, Fahrhebel befohlen und Maschine, Ruder, Krängung, Kurs, Modus. Pfeil für die Fahrt, Ruderlinie am Heck, aktueller Drehkreis |
| `bcs.ShipMovement.List` | Alle Werte ins Output Log |
| `bcs.ShipMovement.Throttle 1` | volle Fahrt voraus befehlen (−1 bis 1) |
| `bcs.ShipMovement.Rudder 20` | Ruder auf 20° steuerbord (negativ backbord) |
| `bcs.ShipMovement.Speed 20` | setzt die Fahrt sofort auf 20 kn, zum Testen von Kurven |
| `bcs.ShipMovement.Stop` | Alle Maschinen stopp, Ruder mittschiffs |
| `bcs.ShipMovement.Control` | gibt dir die Schiffstasten direkt, ohne HELM |
| `bcs.ShipMovement.Input` | welche Input-Gruppen aktiv sind und ob Ersatz-Assets laufen |

**Terminal-Platz**

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalStation.Debug 1` | Kameraposition mit Blickfeld, Reichweite der Interaktion und die Kapsel, wo du beim Verlassen landen würdest (grün gefunden, rot Notlösung) |
| `bcs.TerminalStation.List` | alle Plätze, frei oder belegt, an oder aus |
| `bcs.TerminalStation.Enter HELM` | Platz HELM übernehmen, egal wo du stehst |
| `bcs.TerminalStation.Leave` | Platz verlassen |
| `bcs.TerminalStation.Cursor` | Mauszeiger an HELM an oder aus (`on`, `off`, `toggle`) |
| `bcs.TerminalStation.ExitTest HELM` | schreibt ins Output Log, wo du beim Verlassen stehen würdest. Mit `bcs.TerminalStation.Debug 1` siehst du die Kapsel dazu |

**Drohnenkamera**

| Befehl | Wirkung |
|---|---|
| `bcs.DroneCamera.Debug 1` | Startpunkt, Orbit-Mittelpunkt, Orbit-Kreis und der freie Bereich als Kasten |
| `bcs.DroneCamera.Toggle` | Drohne starten oder zurückholen |
| `bcs.DroneCamera.Mode` | Orbit oder frei |
| `bcs.DroneCamera.Zoom 20000` | Abstand im Orbit setzen |
| `bcs.DroneCamera.List` | Zustand, Abstand, Winkel |

**Spielfigur**

| Befehl | Wirkung |
|---|---|
| `bcs.Crew.Debug 1` | Blickstrahl, Untergrund und dessen Geschwindigkeit, Zustand der Eingaben |
| `bcs.Crew.List` | dasselbe ins Output Log |
| `bcs.Crew.Interact` | E drücken per Konsole |

**Lebenspunkte**

| Befehl | Wirkung |
|---|---|
| `bcs.ShipHealth.Debug 1` | Name, Leben, Panzerung und Stufe über jedem Mesh |
| `bcs.ShipHealth.List` | alle Zonen ins Output Log |
| `bcs.ShipHealth.Damage Mast 200` | 200 Schaden auf den Mast |
| `bcs.ShipHealth.Kill Bridge` | zerstört die Brücke |

### 8.4 An- und Ausschalter

Jede Komponente hat im Details-Panel `bStartEnabled` und im Blueprint *Set Component Enabled* und *Is Component Enabled*. In der Konsole:

```text
bcs.ShipMovement.Enable 0        keine Steuerung mehr: mit Wasser treibt das Schiff, kinematisch bleibt es stehen
bcs.ShipMovement.Enable 1
bcs.TerminalStation.Enable toggle HELM
bcs.DroneCamera.Enable 0
bcs.ShipHealth.Enable 0          Schaden wird ignoriert
```

Wird HELM abgeschaltet, während du dort sitzt, wirst du sicher herausgesetzt. Wird die Drohne abgeschaltet, kehrt die Kamera zur Figur zurück.

## 9. Fahrgefühl einstellen

| Wunsch | Regler |
|---|---|
| Motor soll schneller hochdrehen | `EngineSpoolUpTime` kleiner |
| Schiff soll schneller Fahrt aufnehmen | `AccelerationTime` kleiner |
| Schiff soll schneller langsamer werden | `CoastDrag` größer, `EngineSpoolDownTime` kleiner |
| Ruder soll schneller drehen | `RudderRate` größer |
| Engere Kurven | `TurningCircleDiameter` kleiner |
| Bug reagiert direkter | `YawResponseTime` kleiner |
| Stärkere Neigung in der Kurve | `MaxHeelAngle` größer |
| Nach außen legen statt nach innen | `HeelDirection` = *OutOfTurn* |
| Neigung baut sich langsamer auf | `HeelResponseTime` größer |
| Kamera der Figur soll nicht mitkippen | an `BP_CrewCharacter` `bCameraFollowsDeckTilt` aus oder `DeckTiltFactor` kleiner |

Zum Vergleich mit einer echten Fregatte dieser Größe: Hartruder bei 30 kn ergibt einen Drehkreis von rund 4 bis 5 Schiffslängen und eine Krängung von 4 bis 8°.

## 10. Tasten ändern

Tasten änderst du nur in den Assets unter `Content/BaseClassStudio/Input/`:

1. Mapping Context öffnen, z. B. `ShipMovement/IMC_ShipMovement_Ship`.
2. Bei der Action eine Taste ändern oder hinzufügen. Für eine Achse in Gegenrichtung (z. B. S für rückwärts) den Modifier *Negate* setzen.
3. Speichern. Kein Neubau nötig.

Eigene Assets an anderer Stelle trägst du in den Details der Komponente unter *Input* ein (z. B. `ThrottleAction`, `ShipInputContext`). Die Priorität jeder Gruppe steht daneben (z. B. `ShipInputPriority`).

## 11. Fehlersuche

| Problem | Ursache und Abhilfe |
|---|---|
| Keine Taste tut etwas, Warnung *input assets … are missing* | Nur ein Hinweis: Ersatz-Assets laufen. Mit Schritt 4 die echten anlegen |
| Figur läuft nicht, `bcs.Crew.Input` zeigt keine Gruppe | GameMode nicht gesetzt, oder Enhanced Input nicht als Standard (Schritt 1.4) |
| Kein Hinweis *[Interact] HELM* an der Konsole | Du schaust nicht nah genug an die Kameraposition: `bcs.TerminalStation.Debug 1` zeigt die Kugel. `InteractionRadius` größer oder die Komponente näher an das Pult. Oder `bPossessable` aus bzw. der Platz ist abgeschaltet |
| An HELM bewegt sich das Schiff nicht | `ControlFilter` passt nicht zum Namen der `ShipMovementComponent`. Leer lassen oder den Namen eintragen. `bcs.ShipMovement.List` zeigt, ob die Komponente gesteuert wird |
| Schiff fährt seitwärts oder rückwärts | Rumpf zeigt nicht nach +X. Meshes im Blueprint um 90° drehen, nicht den Actor im Level |
| Warnung *Move Mode is Physics, but the root component does not simulate physics* | `MoveMode` auf *Physics*, aber der Rumpf simuliert nicht. *Simulate Physics* am Rumpf an, oder `MoveMode` *Auto* |
| Mit Wasser: Schiff kommt kaum auf Fahrt | *Apply Drag Forces In Water* an der Buoyancy ausschalten, *Linear Damping* am Rumpf verkleinern |
| Mit Wasser: Schiff sinkt | Pontoons zu klein, siehe 6.2 |
| Mit Wasser: Schiff wippt oder springt | *Wasserlage beruhigen*, siehe 6.3. Nicht *Linear Damping* erhöhen, das bremst auch die Fahrt |
| Figur schubst das Schiff weg, wenn sie gegen eine Ecke läuft | Mit dem aktuellen Stand behoben: Die Figur übt keine Kräfte auf Physik-Objekte aus. Wer das doch will, schaltet an `BP_CrewCharacter` `bPushPhysicsObjects` ein |
| Figur rutscht über das Deck | Deck zu schräg oder das Deck ist kein Teil des Schiffs-Blueprints. `bcs.Crew.Debug 1` zeigt den Untergrund |
| Beim Verlassen von HELM steht die Figur woanders als erwartet | `bcs.TerminalStation.ExitTest HELM` und `bcs.TerminalStation.Debug 1` zeigen, wo die Figur landen würde. `ExitOffset` auf eine freie Stelle hinter dem Pult setzen |
| V startet die Drohne nicht | Du bist weiter als `ActivationRange` vom Schiff weg, oder die Drohne ist abgeschaltet. `bcs.DroneCamera.List` |
| Drohne fliegt durch das Schiff | Im Orbit hält sie `MinHeightAboveShip` über dem Schiff, Kollision prüft sie nicht. `MinDistance` größer stellen |
| Build-Fehler zu `EnhancedInput` oder `FAssetRegistryModule` | Module in der Build.cs fehlen (Schritt 3) |

Wenn etwas anders aussieht als hier beschrieben, schick die Ausgabe von `bcs.ShipMovement.List`, `bcs.TerminalStation.List`, `bcs.DroneCamera.List`, `bcs.Crew.List` und `bcs.ShipMovement.Input` aus dem Output Log.
