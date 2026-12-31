# 🪟 Terminal-Inhalt · Tower

← [Terminal-Inhalt](../README.md)

Baustein `tc_atc`. Tower-Terminal für den Flugverkehr: Flüge von der Hauptbasis planen und nacheinander starten. Aufgebaut wie [Aufgaben](aufgaben.md), die Warteschlange liegt aber im Inhalt selbst, das Terminal braucht keinen weiteren Baustein.

```text
┌──────────────────────────────────────────────────────────┐
│ Start airport   [<] North [>]                            │
│ Start runway    [<] 27  free in 12 s [>]                 │
│ Destination     [<] East / 09 [>]                        │
│ Delay           [-] 10 s [+] [Add flight]                │
│                                                          │
│ Running, next start in 4 s, 1 in the air                 │
│ 1. 09 -> East / 27              +0 s  cruise             │
│ 2. 27 -> Outpost / best runway +10 s  free in 12 s       │
│                                                          │
│ [Stop] [Clear done]                                      │
└──────────────────────────────────────────────────────────┘
```

Alle Wörter auf dem Bildschirm und die Namen von Flughäfen und Bahnen sind einstellbar (*Tower › Texts*).

Auf zwei Fenster aufteilen: links ein Raster aller Startbahnen der Hauptbasis zum Anklicken, rechts die Warteschlange (`AtcView`, [Startbahn-Raster](tower-startbahnen.md)).

## Ablauf

```mermaid
sequenceDiagram
    participant U as Spieler
    participant T as Tower (tc_atc)
    participant A as Flughäfen (ap_core)
    participant F as Flugzeug (ac_core)
    T->>A: alle 2 s: Bahnen suchen
    U->>T: Start, Bahn, Ziel, Delay, Add flight
    U->>T: Run
    loop jeder wartende Flug
        T->>T: Delay abwarten
        T->>A: Bahn noch im Cooldown? dann warten
        T->>F: AircraftClass auf der Startbahn spawnen
        T->>F: StartBcsFlight(Flugplan)
        T->>A: Cooldown der Startbahn beginnt
        F-->>T: Phase bis Landed
    end
```

## Startbahnen: einmal pro Warteschlange, mit Cooldown

| Regel | Wirkung | Einstellen |
|---|---|---|
| eine Bahn nur einmal | *<* / *>* bei *Start runway* überspringt Bahnen, von denen schon ein wartender Flug startet. Sind alle belegt: *all runways in the queue*, *Add flight* aus | `bOneFlightPerRunway` (an), *Tower* |
| Cooldown | nach jedem Start ist die Bahn gesperrt. Der nächste Flug von ihr wartet, die Warteschlange bleibt in ihrer Reihenfolge. Anzeige *free in … s* | am [Flughafen](../../airport/README.md): `RunwayCooldown` (30 s), pro Bahn `RunwayCooldowns` |

Ein gestarteter Flug gibt seine Bahn für neue Flüge frei, ab dann zählt nur der Cooldown.

## Ziel: Liste oder übergebener Actor

| Quelle | Ziel | Mehr |
|---|---|---|
| Liste (Standard) | *<* / *>* über alle Landebahnen aller Flughäfen | `bDestinationList` (an) |
| übergebener Actor | beliebiger Actor. *<* / *>* wählt *best runway* oder eine seiner Bahnen. Ohne Flughafen-Component landet das Flugzeug am Actor | [Zielflughafen übergeben](tower-zielflughafen.md) |

## Knöpfe

| Knopf | Wirkung | Blueprint |
|---|---|---|
| *<* / *>* bei *Start airport* | anderer Flughafen der Hauptbasis | `ChangeStartAirport` |
| *<* / *>* bei *Start runway* | andere freie Bahn dieses Flughafens | `ChangeStartRunway`, `GetSelectableStartRunways` |
| *<* / *>* bei *Destination* | andere Zielbahn aller Flughäfen, bei übergebenem Ziel dessen Bahnen | `ChangeDestination` |
| *-* / *+* | Wartezeit um `DelayStep` | `ChangeDraftDelay`, `SetDraftDelay` |
| *Add flight* | Flug ans Ende der Warteschlange | `AddFlight`, `AddFlightBetween`, `AddFlightTo` |
| *^* / *v* / *x* | Flug nach oben, unten, entfernen | `MoveFlightUp`, `MoveFlightDown`, `RemoveFlight` |
| *Run* / *Stop* | nacheinander starten, jeder Flug nach seiner Wartezeit und dem Cooldown seiner Bahn / keine weiteren Starts | `RunFlights`, `StopFlights` |
| *Clear done* | gelandete und fehlgeschlagene Flüge entfernen | `ClearFinishedFlights` |

Die Wartezeit zählt ab dem vorherigen Start bzw. ab *Run*. `LaunchFlight(Index)` startet einen Flug sofort, aber nicht während des Cooldowns seiner Bahn.

## Einrichten

| Schritt | Was |
|:-:|---|
| 1 | Klasse `TerminalTowerContent`: Preset Terminal-Inhalt, *Inhalt: Kontaktkarte* aus, *Inhalt: Tower (Flugverkehr)* an |
| 2 | Widget Blueprint `WBP_Tower` mit dieser Elternklasse, Layout leer |
| 3 | *Class Defaults*: `AircraftClass` = Blueprint deines Flugzeugs (Preset [Flugzeug](../../aircraft/README.md)) |
| 4 | in ein Fenster des [Terminals](../../terminal/README.md) (`Windows` › `Contents`) oder zum Testen allein per *Create Widget* und *Add to Viewport* |
| 5 | optional: Cooldown an den Flughäfen, Ziel von einem anderen Bildschirm ([Zielflughafen übergeben](tower-zielflughafen.md)), eigene Texte und Namen |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| welches Flugzeug | `AircraftClass` | *Tower* |
| Raster der Startbahnen und Warteschlange in zwei Fenstern | `AtcView` *Runway grid* / *Queue only*, `RunwayColumns`, `AirportRunwayColumns`, `bAddFlightOnRunway` ([mehr](tower-startbahnen.md)) | *Tower*, *Tower › Runways* |
| Wartezeit eines neuen Flugs, Schritt | `DefaultDelay` (10 s), `DelayStep` (5 s) | *Tower* |
| eine Bahn mehrmals in die Warteschlange | `bOneFlightPerRunway` aus | *Tower* |
| Pause einer Bahn nach dem Start | `RunwayCooldown` (30 s), `RunwayCooldowns` | Flughafen › *Airport › Cooldown* |
| Ziel von einem anderen Bildschirm | `DestinationSourceTag`, `DestinationSourceName`, `DestinationField` (`DestinationAirport`), `bDestinationFromSelection` (an: gewählter Kontakt der Quelle) | *Tower › Destination* |
| nur übergebene Ziele, keine Liste | `bDestinationList` aus | *Tower › Destination* |
| Flughäfen seltener suchen | `AirportScanInterval` (2 s) | *Tower* |
| eigene Knöpfe | `bDrawAtc` aus, Funktionen unter *Tower*, Layout optional `AtcListText` | *Tower* |
| Farben | `AtcTextColor`, `AtcFlyingColor`, `AtcDoneColor`, `AtcButtonColor`, `AtcDimColor` | *Tower › Colors* |
| andere Wörter | siehe [Texte](#texte) | *Tower › Texts* |
| Namen statt Mesh- und Socket-Namen | `AtcNames`, z. B. `SM_Airport_North` = *North*, `Runway_09` = *09* | *Tower › Texts* |

## Texte

Jeder Text unter *Tower › Texts*, Standard englisch. `{Seconds}`, `{Count}` und `{Name}` werden ersetzt.

| Was | Properties (Standard) |
|---|---|
| Überschriften | `AtcStartAirportText` (*Start airport*), `AtcStartRunwayText` (*Start runway*), `AtcDestinationText` (*Destination*), `AtcDelayText` (*Delay*) |
| Knöpfe | `AtcAddFlightText`, `AtcRunText`, `AtcStopText`, `AtcClearDoneText` |
| Auswahl | `AtcNoneText` (*-*), `AtcBestRunwayText` (*best runway*), `AtcVerticalText` (*(vertical)*), `AtcAllRunwaysQueuedText`, `AtcNoPassedDestinationText`, `AtcSecondsFormat` (*{Seconds} s*) |
| Statuszeile | `AtcRunningFormat`, `AtcRunwayBlockedFormat`, `AtcStoppedFormat`, `AtcNoAirportText`, `AtcNoAircraftClassText`, `AtcNoMainBaseText`, `AtcMoreFormat` |
| Raster | `AtcRunwayFreeText` (*free*), `AtcRunwayQueuedText` (*in the queue*), `AtcPickRunwayText` (*click a runway on the tower*) |
| Flüge | `AtcWaitingText`, `AtcCooldownFormat` (*free in {Seconds} s*), `AtcPhaseTexts` (eine Zeile pro Phase), `AtcNoAircraftClassNote`, `AtcSpawnFailedNote`, `AtcNoAircraftNote`, `AtcPlanRefusedNote` |
| Bahnen nach Platz im Raster | `AtcRunwayNameFormat`, z. B. `RWY {Number}`, Platzhalter `{Number}`, `{Row}`, `{Column}`, `{Socket}` ([mehr](tower-startbahnen.md#namen-der-bahnen)) |
| Namen | `AtcNames`: Schlüssel Flughafen, Socket, `Flughafen/Socket`, Actor-Name oder Actor-Tag. Fehlt er, steht der Name selbst da |

Aus Blueprints: `GetAtcName`, `GetRunwayText`, `GetActorText`, `GetPhaseText`, `GetFlightStateText`.

## Konsole

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalTower.AddFlight [Sekunden]` | Flug mit der aktuellen Auswahl anlegen |
| `bcs.TerminalTower.Flights run\|stop\|clear\|launch\|scan\|next` | starten, anhalten, aufräumen, ersten Flug sofort, Flughäfen neu suchen, nächstes Ziel |
| `bcs.TerminalTower.Destination <ActorName\|clear>` | Actor als Ziel übergeben wie `SetDestinationAirport`, *clear* zurück zu Quelle oder Liste |
| `bcs.TerminalTower.PickRunway <Index\|Socket\|Flughafen/Socket>` | Bahn im Startbahn-Raster wählen |
| `bcs.TerminalTower.DeselectRunway <Socket\|Flughafen/Socket\|all>` | Bahn wieder abwählen, wartende Flüge verlassen die Warteschlange |
| `bcs.TerminalTower.List` | Flugzeugklasse, Bahnen mit Cooldown, Zielquelle, Auswahl, jeder Flug mit Zustand |
| `bcs.Airport.Free` | Cooldown aller Bahnen beenden |

## Fehlersuche

| Statuszeile | Lösung |
|---|---|
| *No airport found* | [Flughafen](../../airport/README.md)-Component an den Basen, Bahn-Sockets prüfen (`bcs.Airport.List`) |
| *Set Aircraft Class* | `AircraftClass` in den *Class Defaults* setzen |
| *(no main base marked)* | `bMainBase` an der Hauptbasis einschalten |
| *waiting for …, free in … s* | Cooldown der Bahn läuft, `RunwayCooldown` am Flughafen kürzer oder `bcs.Airport.Free` |
| *all runways in the queue* | jede Bahn des Flughafens wartet schon, anderen Flughafen wählen oder `bOneFlightPerRunway` aus |
| im Editor geht es, im gepackten Spiel fehlt das Ziel oder die Reihenfolge der Bahnen ist anders | mehrere Bildschirme passen zu `DestinationSourceTag` oder `DestinationSourceName`. Behoben ab `tc_atc` v16, `tc_core` v19 und `ap_core` v10, Tower- und Flughafen-Klasse neu erzeugen |
| Ziel bleibt bei der Liste | Quelle nicht gefunden oder liefert nichts: `bcs.TerminalTower.List` zeigt Quelle und übergebenen Actor |
| Flug *failed: Aircraft Class is no aircraft* | `AircraftClass` muss eine Klasse mit dem Preset Flugzeug sein |
