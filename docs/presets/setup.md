# Einrichtung und Verbindungen

Wie aus einem Preset eine fertige Klasse im Spiel wird und wie die Klassen miteinander reden. Zurück zur [Übersicht](README.md).

Schritt für Schritt mit einem ganzen Schiff: [Anleitung Schiff-Testprojekt](../anleitungen/schiff-testprojekt.md) und [Anleitung HELM-Terminal](../anleitungen/terminal-helm-test.md).

## Ablauf

| # | Schritt | Wo |
|---|---|---|
| 1 | Klasse anlegen: Name, Preset, Bausteine wählen | App (`pnpm dev`, im Editor *Tools > BaseClass Studio* verbinden) oder `pnpm bcs generate <projekt>.bcsproj` |
| 2 | **In Projekt schreiben** | App |
| 3 | Module in die `.Build.cs` eintragen (Tabelle unten) | IDE |
| 4 | Bauen, Konfiguration *Development Editor* | Visual Studio, Rider oder Xcode |
| 5 | Einmal die Input-Assets anlegen (nur Klassen mit Tasten) | Knopf *Create Input Assets* oder `bcs.<Kurzname>.CreateInput` |
| 6 | Komponente in einen Blueprint hängen bzw. Widget-Blueprint mit der Klasse als Elternklasse anlegen | Editor |
| 7 | Werte im Details-Panel einstellen | Editor |
| 8 | Im Spiel prüfen: `bcs.<Kurzname>.List`, `bcs.<Kurzname>.Debug 1` | Konsole (`^` bzw. `` ` ``) |

Der **Kurzname** ist der Klassenname ohne `Component`, `Widget`, `Actor`, `Content`, `Character` oder `Pawn`: aus `ShipMovementComponent` wird `ShipMovement`.

### Module in der `.Build.cs`

| Preset | Module |
|---|---|
| alle | `Core`, `CoreUObject`, `Engine` |
| mit Tasten (Schiffsbewegung, Terminal-Platz, Drohnenkamera, Spielfigur) | `InputCore`, `EnhancedInput`, `AssetRegistry` |
| Widgets (Terminal, Terminal-Inhalt, Anzeige) | `UMG`, `Slate`, `SlateCore`, `InputCore` |
| Turmsystem | `Niagara` |

Fehlt ein Modul, baut das Projekt nicht. Die Fehlermeldung steht im Ausgabefenster der IDE, nicht im Log des Editors.

## Verbindungen

Klassen halten keine festen Verweise aufeinander. Sie suchen sich am **selben Actor** und lesen Werte **per Name**. Fehlt eine Klasse, läuft der Rest trotzdem.

| Von | Nach | Was fließt | Wo einstellen |
|---|---|---|---|
| Erfassungssystem | Turmsystem | Kontaktliste, Auswahl | am Turm `DetectionSource`. Leer: Erfassungssystem unter dem Turm, sonst das erste am Actor. `bFollowDetectionSelection` folgt der Auswahl |
| Erfassungssystem | Terminal, Kontaktkarte | `DetectedActors` | `ContactListField` (Standard „DetectedActors“) |
| Terminal | Erfassungssystem | gewählter Kontakt | `bSyncDetection` (an) |
| Terminal | Turmsystem | Ziel per `SetAimTarget` | `bAutoHandOver` (an), `TurretFilter` für einzelne Türme. Der Turm nimmt nur Kontakte aus seiner Liste an |
| Terminal | Schiff | welches Schiff angezeigt wird | `TargetActor`, sonst `TargetActorTag`, sonst eigener Pawn. Am Bildschirm im Schiff: `SetTerminalActor(Self)` |
| Terminal | Inhalte | Komponenten des Schiffs | pro Inhalt `Source` als Namensfilter, z. B. `Front` |
| Schiffsbewegung, Drohnenkamera, Lebenspunkte | HELM | Kurs, Fahrt, Ruder, Krängung, Drohne, Zustand | nichts nötig. Andere Feldnamen unter *Helm › Erweitert* |
| alle Systeme | Live-Status | `bOnline`, `HealthRatio`, `Heat`, `bDead` | `DamagedBelow`, Feldnamen am Inhalt |
| Spielfigur | Terminal-Platz | Taste E | `InteractDistance` an der Figur, `InteractionRadius` am Platz |
| Terminal-Platz | Schiffsbewegung | Tasten, Steuerung | `ControlFilter` am Platz. Ziel muss `IBcsControllable` erfüllen |
| beliebige Klasse | Anzeige und alles mit *Werte lesen von …* | `Data`-Struct der Quelle | Quelle in der App wählen, im Editor `SourceActor` oder `SourceActorClass` |
| Systeme | Energie | Last | `RegisterLoad(Delta)` aufrufen, Höhe über `PowerDraw` am System |

### Beispiel: Schiff mit Brücke

```text
BP_Ship                     Actor-Tag "Ship"
 ├─ Hull, Deck, Bridge …    Static Meshes (Trefferzonen)
 │   └─ Console
 │       ├─ HELM            Terminal-Platz, ControlFilter "ShipMovement"
 │       └─ HelmScreen      Widget Component mit WBP_Terminal
 ├─ Mast
 │   └─ Detection           Erfassungssystem
 ├─ FrontTurret             Turmsystem (Teile als Kinder)
 ├─ DroneStart              Drohnenkamera
 ├─ ShipMovementComponent   Schiffsbewegung
 └─ ShipHealthComponent     Lebenspunkte
```

`WBP_Terminal` hat zum Beispiel zwei Fenster: links `WBP_Helm`, rechts `WBP_Status` und `WBP_Map` zum Umschalten. Die Spielfigur ist der Default Pawn im GameMode.

## Tasten

Wer die Tasten bekommt, regelt die Priorität der Mapping Contexts. Die höhere gewinnt.

| Priorität | Gruppe | Aktiv |
|---|---|---|
| 0 | Spielfigur (WASD, Maus, E) und Drohne an/aus (V) | solange du die Figur bist |
| 1 | Schiff (W/S, A/D, R, X) | am Terminal-Platz |
| 3 | Platz (E verlassen, Maus) | am Terminal-Platz |
| 4 | Drohne (Maus, Mausrad, Tab) | Drohne fliegt |
| 5 | Drohne frei (WASD, Leertaste, Strg, Shift) | freier Flug |

Tasten änderst du in den generierten Assets unter `Content/BaseClassStudio/Input/`. Vorhandene Assets werden nie überschrieben.

## Wenn etwas nicht klappt

| Problem | Prüfen |
|---|---|
| Terminal zeigt nichts | `bcs.Terminal.List`: Actor gefunden? Tag am Schiff, `TargetActorTag` gleich? |
| Turm reagiert nicht | `bcs.Turret.Targets`: ist der Kontakt in der Liste des Erfassungssystems? |
| Schiff reagiert am Platz nicht | `bcs.ShipMovement.Input` und `ControlFilter` am Platz |
| Keine Tasten | Input-Assets angelegt? `EnhancedInput` in der `.Build.cs`? |
| Projekt baut nicht | Module in der `.Build.cs` (Tabelle oben) |

Mehr pro Preset steht unter „Typische Fehler“ bzw. „Fehlersuche“ auf den Detailseiten und in den Anleitungen.
