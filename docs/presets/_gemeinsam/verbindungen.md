# 🔗 Verbindungen

← [Alle Presets](../README.md)

Klassen halten keine festen Verweise aufeinander. Sie suchen sich am **selben Actor** und lesen Werte **per Name** aus der `Data`-Struct. Fehlt eine Klasse, läuft der Rest trotzdem.

## Wer redet mit wem

```mermaid
flowchart LR
    crew[🧍 Spielfigur] -- "E (IBcsInteractable)" --> st[🪑 Terminal-Platz]
    st -- "Tasten (IBcsControllable)" --> sm[🚢 Schiffsbewegung]
    det[📡 Erfassungssystem] -- DetectedActors --> tur[🗼 Turmsystem]
    det -- DetectedActors --> term[🖥️ Terminal]
    term -- SelectTarget --> det
    term -- SetAimTarget --> tur
    term --> cont[🪟 Inhalte]
    sm -- Kurs, Fahrt, Ruder --> cont
    dc[🛸 Drohnenkamera] -- DroneState --> cont
    hp[❤️ Lebenspunkte] -- HealthRatio, bDead --> cont
    tur -- "Kamerabild (cam)" --> cont
    hp -- bDead --> sink[🌊 Sinken] -- schaltet ab --> sm
    wo[🌍 Weltsystem] -- "Karte, Zonen" --> cont
    any[beliebige Klasse] -. Data .-> disp[📟 Anzeige]
    sys[Systeme] -. RegisterLoad .-> pow[⚡ Energie]

    classDef p fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef o fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class crew,st,sm,det,tur,term,cont,dc,hp,sink,disp,pow,wo p
    class any,sys o
```

## Was fließt und wo man es einstellt

| Von | Nach | Was fließt | Einstellen |
|---|---|---|---|
| Erfassungssystem | Turmsystem | Kontaktliste, Auswahl | am Turm `DetectionSource`. Leer: Erfassungssystem unter dem Turm, sonst alle am Actor. `bFollowDetectionSelection` folgt der Auswahl |
| Erfassungssystem | Terminal, Kontaktkarte | `DetectedActors` | `ContactListField` (Standard „DetectedActors“) |
| Terminal | Erfassungssystem | gewählter Kontakt | `bSyncDetection` (an) |
| Terminal | Turmsystem | Ziel per `SetAimTarget` | `bAutoHandOver` (an), `TurretFilter`. Der Turm nimmt nur Kontakte aus seiner Liste |
| Terminal | Schiff | welches Schiff angezeigt wird | `TargetActor`, sonst `TargetActorTag` (eigener Pawn mit dem Tag zuerst), sonst eigener Pawn. Bildschirm im Schiff: `SetTerminalActor(Self)` |
| Terminal | Inhalte | Komponenten des Schiffs | pro Inhalt `Source` als Namensfilter, z. B. `Front`. Leer: die erste passende Komponente in der Reihenfolge des Blueprints, im Editor und im gepackten Spiel dieselbe |
| Schiffsbewegung, Drohnenkamera, Lebenspunkte | HELM | Kurs, Fahrt, Ruder, Krängung, Drohne, Zustand | nichts nötig. Andere Feldnamen unter *Helm › Erweitert* |
| alle Systeme | Live-Status | `bOnline`, `HealthRatio`, `Heat`, `bDead` | `DamagedBelow`, Feldnamen am Inhalt |
| jede Klasse mit Ausgaben | Werteliste | jede Ausgabe, z. B. `Ammo`, `Heat` | `Rows` am Inhalt, Wert aus dem Dropdown |
| Klasse mit *Kamera für Terminal* | Kamerasicht | Kamerabild | `Source` im Fenster-Eintrag, `NextCameraKey` |
| Spielfigur | Terminal-Platz | Taste E | `InteractDistance` an der Figur, `InteractionRadius` am Platz |
| Terminal-Platz | Schiffsbewegung | Tasten, Steuerung | `ControlFilter` am Platz. Ziel muss `IBcsControllable` erfüllen |
| beliebige Klasse | Anzeige und alles mit *Werte lesen von …* | `Data`-Struct der Quelle | Quelle in der App, im Editor `SourceActor` oder `SourceActorClass` |
| Terminal-Inhalt oder eigener Bildschirm | jeder Terminal-Inhalt | Actors über Kanäle, z. B. `Selection`, `Destination`, `Actor` | `ExchangeInputs` am nehmenden Inhalt ([Datenaustausch](../terminal_content/details/datenaustausch.md)) |
| beliebiger Bildschirm | Tower-Terminal | Zielflughafen als Actor | `DestinationSourceTag` am Tower, Quelle mit Schnittstelle `BcsDestinationSource` oder Variable `DestinationAirport` |
| Flugzeug | Flugzeugliste | Phase, Tempo, Höhe, Start, Ziel, Entfernung | nichts nötig, findet jedes Flugzeug im Level ([mehr](../terminal_content/details/flugzeugliste.md)) |
| Weltsystem | Kontaktkarte | Küsten, Packeis, Zonen | nichts nötig, ein Weltsystem im Level reicht ([Seekarte](../terminal_content/details/seekarte.md)) |
| Weltsystem | Spawner | Zonen, freies Wasser, Schiff des Spielers | nichts nötig, `ZoneSides` und `ZoneIds` am [Spawner](../spawner/README.md) |
| Weltsystem | Schiffs-KI | Küsten, Zonen, Schiff des Spielers als Ziel | nichts nötig, `TargetSource` an der [Schiffs-KI](../ship_ai/README.md) |
| Schiffsbewegung, Lebenspunkte, lebendige Welt | Hauptmenü | Zustand als Text über `GetSaveState` und `RestoreSaveState` | nichts nötig, eigene Klassen mit denselben zwei Funktionen speichern mit ([mehr](../main_menu/details/speichern.md)) |
| Hauptmenü | Lebenspunkte | Tag `BcsProtected` am Schiff: kein Schaden, solange das Menü offen ist | `bProtectShipInMenu` am [Hauptmenü](../main_menu/README.md) |
| Lebendige Welt | Hauptmenü | Kai der nächsten Hafenstadt über `FindBerth` | nichts nötig, eigene Liegeplätze: Tag `BcsBerth` ([mehr](../main_menu/details/hafen.md)) |
| Schiffs-KI | Schiffsbewegung | Maschine und Ruder über `IBcsShipControl` | beide am selben Actor |
| Schiffs-KI | Turmsystem | `TargetActor`, `bTargetInSight`: Ziel eines Gegners | `bUsedByAI` am Turm ([mehr](../turret/details/ki.md)) |
| Turmsystem | Lebenspunkte | Schaden pro Treffer als Unreal-Punktschaden | `HitDamage`, sonst `AIHitDamage` am Turm. Am Gegner `bUsedByAI` am Turm, `bBelongsToAI` an den Lebenspunkten |
| Lebenspunkte | Flugzeug | `bDead`: [Absturz](../aircraft/details/absturz.md) | `bCritical` an der Zone, beide am selben Actor |
| Flugzeug | Flughafen | Landung über `IBcsAirport` | nichts nötig |
| Flughafen | jede erzeugte Klasse | Funktion bei einer Landung, z. B. `RepairAll` | `LandingActions` am Flughafen ([mehr](../airport/details/landung.md)) |
| Weltsystem | Flughafen | Schiff des Spielers für zufällige Flüge | nichts nötig, `FlightClass` an der [Nebenbasis](../airport/details/zufaellige-fluege.md) |
| Lebenspunkte | Schiffs-KI | `HealthRatio`, `bDead`: Flucht und Ende | `HealthField`, `DeadField` |
| Erfassungssystem | Schiffs-KI | `SelectedTarget` als Ziel | `TargetSource`, `SelectedField` |
| Lebenspunkte | Erfassungssystem | `bDead`: wird [nicht mehr erfasst](../detection/details/ausgabe-und-auswahl.md#zerstörte-actors) | `bIgnoreDestroyed`, `DestroyedField` |
| Lebenspunkte | Spawner | `bDead`: zählt nicht mehr als lebend | `DeadValue` |
| Schaden bei Berührung | Lebenspunkte | getroffenes Teil und Basisschaden über `IBcsContactDamageReceiver` | `TargetTags` an der [Komponente](../contact_damage/README.md) |
| Lebenspunkte | Sinken | `bDead`: startet das Sinken, Reparatur beendet es | nichts nötig, `bCritical` an der Zone |
| Sinken | Schiffsbewegung, Buoyancy | schaltet sie beim Sinken ab | nichts nötig, weitere in `SwitchOff` am [Sinken](../sinking/README.md) |
| Weltsystem | dein Blueprint | Zone betreten oder verlassen | Events `OnZoneEntered`, `OnZoneLeft` ([Zonen](../world/details/zonen.md)) |
| jede Klasse mit Ausgaben | Effekt-Komponente | ein Wert mit Bedingung | `Triggers`, `Type` *Value* ([mehr](../effect/details/ausloeser.md)) |
| Flugzeug, Flughafen | Effekt-Komponente | Flugphase mit Landebahn, Cooldown und Auswahl der Bahn | `Triggers`, `Type` *Runway*, dazu `Runways` je Gruppe |
| Systeme | Energie | Last | `RegisterLoad(Delta)`, Höhe über `PowerDraw` am System |

## Beispiel: Schiff mit Brücke

```text
BP_Ship                     Actor-Tag "Ship"
 ├─ Hull, Deck, Bridge …    Static Meshes (Trefferzonen)
 │   └─ Console
 │       ├─ HELM            Terminal-Platz, ControlFilter "ShipMovement"
 │       └─ HelmScreen      Widget Component mit WBP_Terminal
 ├─ Mast
 │   └─ Detection           Erfassungssystem
 ├─ FrontTurret             Turmsystem (Teile als Kinder, SOCKET_Camera an der Wiege)
 ├─ DroneStart              Drohnenkamera
 ├─ ShipMovementComponent   Schiffsbewegung
 ├─ ShipHealthComponent     Lebenspunkte
 └─ SinkingComponent        Sinken
```

`WBP_Terminal` hat zum Beispiel zwei Fenster: links `WBP_Helm`, rechts `WBP_Status`, `WBP_Map` und `WBP_Camera` zum Umschalten. Die Spielfigur ist der Default Pawn im GameMode.

## Gemeinsame Schnittstellen

Stehen in `BCS_SharedTypes.h`, damit sich Klassen finden, ohne sich zu kennen.

| Schnittstelle | Erfüllt von | Funktionen |
|---|---|---|
| `IBcsInteractable` | Terminal-Platz | `CanBcsInteract`, `BcsInteract`, `GetBcsInteractText` |
| `IBcsControllable` | Schiffsbewegung | `BeginBcsControl`, `EndBcsControl`, `IsBcsControlled` |
| `IBcsShipControl` | Schiffsbewegung | `GetBcsShipMotion`, `OrderBcsShip`, `IsBcsShipSteeredByPlayer`, damit eine KI fahren kann |
| `IBcsTerminalHost` | Terminal | Auswahl, Quellen, Fensterwechsel für die Inhalte |
| `IBcsTerminalContent` | Terminal-Inhalt | Auffrischen, sichtbar, Tasten |
| `IBcsTerminalExchange` | jeder Terminal-Inhalt | Actors pro Kanal geben und nehmen ([Datenaustausch](../terminal_content/details/datenaustausch.md)) |
| `BcsScreenExchange` | eigener Bildschirm in Blueprint | `GetBcsExchangeActor`, `ReceiveBcsExchangeActor` |
| `IBcsCameraSource` | jede Klasse mit *Kamera für Terminal* | Kamerabild für die Kamerasicht |
| `IBcsWorldService` | Weltsystem | Breite und Länge, kürzester Weg, Kacheln, Zonen, Packeis, freies Wasser (`CheckBcsSeaPlace`, `CheckBcsSeaWay`), Schiff |
| `IBcsWorldShift` | Flugzeug, Drohnenkamera, Navigation | `OnBcsWorldShifted`: gemerkte Orte wandern am [Weltrand](../world/details/umlauf.md) mit |
| `IBcsContactDamageReceiver` | Lebenspunkte | `FindBcsContactZone`, `ReceiveBcsContactDamage`: [Schaden bei Berührung](../contact_damage/README.md) |
| `IBcsAirport` | Flughafen | Landebahnen, Hauptbasis, Cooldown pro Bahn (`StartBcsRunwayCooldown`, `GetBcsRunwayCooldownLeft`), Landung (`NotifyBcsLanding`) |
| `IBcsAircraft` | Flugzeug | `StartBcsFlight`, `GetBcsFlightPhase`, `GetBcsFlightStatus` |
| `BcsDestinationSource` | beliebiges Widget oder Actor, auch in Blueprint | `GetBcsDestinationAirport`: Zielflughafen für das Tower-Terminal ([mehr](../terminal_content/details/tower-zielflughafen.md)) |
