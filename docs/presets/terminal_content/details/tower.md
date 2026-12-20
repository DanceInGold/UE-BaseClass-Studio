# 🪟 Terminal-Inhalt · Tower

← [Terminal-Inhalt](../README.md)

Baustein `tc_atc`. Tower-Terminal für den Flugverkehr: Flüge von der Hauptbasis planen und nacheinander starten. Aufgebaut wie [Aufgaben](aufgaben.md), die Warteschlange liegt aber im Inhalt selbst, das Terminal braucht keinen weiteren Baustein.

```text
┌──────────────────────────────────────────────────────────┐
│ Start airport   [<] SM_Airport_North [>]                 │
│ Start runway    [<] Runway_09 [>]                        │
│ Destination     [<] BP_Airport_East/Runway_27 [>]        │
│ Delay           [-] 10 s [+] [Add flight]                │
│                                                          │
│ Running, next start in 4 s, 1 in the air                 │
│ 1. Runway_09 -> BP_Airport_East/Runway_27  +0 s  cruise  │
│ 2. Runway_27 -> BP_Airport_West/Runway_01 +10 s  waiting │
│                                                          │
│ [Stop] [Clear done]                                      │
└──────────────────────────────────────────────────────────┘
```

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
        T->>F: AircraftClass auf der Startbahn spawnen
        T->>F: StartBcsFlight(Flugplan)
        F-->>T: Phase bis Landed
    end
```

## Knöpfe

| Knopf | Wirkung | Blueprint |
|---|---|---|
| *<* / *>* bei *Start airport* | anderer Flughafen der Hauptbasis | `ChangeStartAirport` |
| *<* / *>* bei *Start runway* | andere Bahn dieses Flughafens | `ChangeStartRunway` |
| *<* / *>* bei *Destination* | andere Zielbahn, alle Flughäfen | `ChangeDestination` |
| *-* / *+* | Wartezeit um `DelayStep` | `ChangeDraftDelay`, `SetDraftDelay` |
| *Add flight* | Flug ans Ende der Warteschlange | `AddFlight`, `AddFlightBetween` |
| *^* / *v* / *x* | Flug nach oben, unten, entfernen | `MoveFlightUp`, `MoveFlightDown`, `RemoveFlight` |
| *Run* / *Stop* | nacheinander starten, jeder Flug nach seiner Wartezeit / keine weiteren Starts | `RunFlights`, `StopFlights` |
| *Clear done* | gelandete und fehlgeschlagene Flüge entfernen | `ClearFinishedFlights` |

Die Wartezeit zählt ab dem vorherigen Start bzw. ab *Run*. `LaunchFlight(Index)` startet einen Flug sofort.

## Einrichten

| Schritt | Was |
|:-:|---|
| 1 | Klasse `TerminalTowerContent`: Preset Terminal-Inhalt, *Inhalt: Kontaktkarte* aus, *Inhalt: Tower (Flugverkehr)* an |
| 2 | Widget Blueprint `WBP_Tower` mit dieser Elternklasse, Layout leer |
| 3 | *Class Defaults*: `AircraftClass` = Blueprint deines Flugzeugs (Preset [Flugzeug](../../aircraft/README.md)) |
| 4 | in ein Fenster des [Terminals](../../terminal/README.md) (`Windows` › `Contents`) oder zum Testen allein per *Create Widget* und *Add to Viewport* |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| welches Flugzeug | `AircraftClass` | *Tower* |
| Wartezeit eines neuen Flugs, Schritt | `DefaultDelay` (10 s), `DelayStep` (5 s) | *Tower* |
| Flughäfen seltener suchen | `AirportScanInterval` (2 s) | *Tower* |
| eigene Knöpfe | `bDrawAtc` aus, Funktionen unter *Tower*, Layout optional `AtcListText` | *Tower* |
| Farben und Texte | `AtcTextColor`, `AtcFlyingColor`, `AtcDoneColor`, `AtcAddFlightText` … | *Tower › Colors*, *› Texts* |

## Konsole

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalTower.AddFlight [Sekunden]` | Flug mit der aktuellen Auswahl anlegen |
| `bcs.TerminalTower.Flights run\|stop\|clear\|launch\|scan\|next` | starten, anhalten, aufräumen, ersten Flug sofort, Flughäfen neu suchen, nächstes Ziel |
| `bcs.TerminalTower.List` | Flugzeugklasse, Bahnen, Auswahl, jeder Flug mit Zustand |

## Fehlersuche

| Statuszeile | Lösung |
|---|---|
| *No airport found* | [Flughafen](../../airport/README.md)-Component an den Basen, Bahn-Sockets prüfen (`bcs.Airport.List`) |
| *Set Aircraft Class* | `AircraftClass` in den *Class Defaults* setzen |
| *(no main base marked)* | `bMainBase` an der Hauptbasis einschalten |
| Flug *failed: Aircraft Class is no aircraft* | `AircraftClass` muss eine Klasse mit dem Preset Flugzeug sein |
