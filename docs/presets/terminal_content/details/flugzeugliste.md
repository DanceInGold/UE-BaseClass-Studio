# 🪟 Terminal-Inhalt · Flugzeugliste

← [Terminal-Inhalt](../README.md)

Baustein `tc_aircraft`. Listet alle aktiven [Flugzeuge](../../aircraft/README.md) im Level, egal ob der [Tower](tower.md), ein Blueprint oder *Route* sie gestartet hat. Ein Klick wählt eins und zeigt seine Statusdaten live.

```text
┌──────────────────────────────┬───────────────────────────┐
│ Active aircraft: 3           │ Flight 2                  │
│ ┌──────────────────────────┐ │                           │
│ │ Flight 1        approach │ │ Phase        cruise       │
│ │ North/09 -> East/27      │ │ Stage        Cruise       │
│ └──────────────────────────┘ │ Speed        540 km/h     │
│ ╔══════════════════════════╗ │ Altitude     1,200 m      │
│ ║ Flight 2          cruise ║ │ Climb rate   0.0 m/s      │
│ ║ North/27 -> East/09      ║ │ Heading      84 deg       │
│ ╚══════════════════════════╝ │ Start        North/27     │
│ ┌──────────────────────────┐ │ Destination  East/09      │
│ │ Cargo 3          takeoff │ │ Distance     8.4 km       │
│ │ South/01 -> East/27      │ │ Go-arounds   0 / 2        │
│ └──────────────────────────┘ │                           │
└──────────────────────────────┴───────────────────────────┘
```

In einem schmalen Fenster steht der Status unter der Liste. Passt die Liste nicht, scrollt sie mit dem Mausrad oder mit *^* und *v*.

## Ablauf

```mermaid
flowchart LR
    F[✈️ Flugzeuge<br/>IBcsAircraft] -- "Status bei jedem<br/>Auffrischen" --> L[Flugzeugliste<br/>tc_aircraft]
    U[Klick, Konsole,<br/>Blueprint] --> L
    M[🗺️ Kontaktkarte<br/>im selben Terminal] -- "gewähltes Flugzeug" --> L
    L -- "Kanal Aircraft" --> K[📷 Kamerasicht, 🎚️ Anzeigen,<br/>📋 Werteliste]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class L self
    class F,M,K partner
    class U optional
```

| Regel | Wirkung |
|---|---|
| aktiv | vom Startlauf bis zum Ende des Ausrollens. Mit `bOnlyActive` aus stehen auch geparkte und gelandete Flugzeuge in der Liste |
| gewähltes Flugzeug | bleibt nach der Landung in der Liste, bis es entfernt wird. Danach steht dort *Select an aircraft* |
| Reihenfolge | nach Flugnummer, damit keine Zeile unter der Maus wegspringt |
| Flugnummer | gibt sich das Flugzeug beim ersten Start: eins mehr als die höchste im Level |

## Einrichten

| Schritt | Wo | Was |
|:-:|---|---|
| 1 | App | Klasse `TerminalAircraftContent`, Preset *Terminal-Inhalt*: *Kontaktkarte* aus, *Flugzeugliste* an. Oder im Terminal-Schnellstart *Flugzeugliste mit Status* ankreuzen |
| 2 | App | vorhandene Klassen `Aircraft`, `AirportComponent` und Tower **neu schreiben**, erst dann melden die Flugzeuge alle Werte |
| 3 | Content Browser | Widget Blueprint `WBP_AircraftList` mit der Klasse als Elternklasse, Layout leer lassen |
| 4 | Terminal › `Windows` | `WBP_AircraftList` als Inhalt eines Fensters |
| 5 | Play | Flug starten, Zeile anklicken |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| auch geparkte und gelandete Flugzeuge | `bOnlyActive` (an) aus | *Aircraft List* |
| nur bestimmte Flugzeug-Blueprints | *Only These Actors (Classes)* im Fenster-Eintrag ([mehr](nur-diese-actors.md)) | Terminal › *Windows* |
| neue Flugzeuge schneller finden | `AircraftScanInterval` (0,5 s) | *Aircraft List* |
| breitere Liste | `ListShare` (0,45) | *Aircraft List* |
| Auswahl auch für das ganze Terminal | `bSelectOnTerminal` (aus) an. Das Terminal gibt sie dann wie einen Kontakt weiter, auch ans [Turmsystem](../../terminal/details/kontakt-uebergabe.md) | *Aircraft List* |
| Klick auf der Karte nicht übernehmen | `bFollowTerminalSelection` (an) aus | *Aircraft List* |
| Name eines Flugzeugs, z. B. *Cargo* | `AircraftName` am Flugzeug | Flugzeug, *Aircraft* |
| Aufbau des Namens | `AircraftNameFormat` (`{Name} {Number}`), auch `{Start}`, `{Destination}` | *Aircraft List › Texts* |
| Namen von Flughäfen, Bahnen, Etappen | `AircraftPlaceNames`, Schlüssel wie `North`, `North/27`, `Cruise` | *Aircraft List › Texts* |
| Knoten und Fuß | `AircraftSpeedFormat` = `{Knots} kn`, `AircraftAltitudeFormat` = `{Feet} ft` | *Aircraft List › Texts* |
| eine Statuszeile ausblenden | ihre Überschrift leeren, z. B. `AircraftGoAroundsText` | *Aircraft List › Texts* |
| eigene Optik | `bDrawAircraftList` aus, dann `AircraftListText` und `AircraftStatusText` im Layout oder die Blueprint-Funktionen | *Aircraft List* |

Platzhalter: Tempo `{Kmh}`, `{MetersPerSecond}`, `{Knots}`. Längen `{Meters}`, `{Kilometers}`, `{Feet}`.

## Daten an andere Bildschirme

| Kanal | gibt | nimmt |
|---|---|---|
| `Aircraft` | gewähltes Flugzeug | wählt es |
| `AircraftList` | alle Flugzeuge der Liste | – |

**Beispiel: Kamera des gewählten Flugzeugs.** Am Flugzeug sitzt eine [Kamera](../../camera/README.md), die Kamerasicht bekommt diese Zeile in `Exchange Inputs` ([Datenaustausch](datenaustausch.md)):

| `Channel` | `SourceTag` | `SourceChannel` |
|---|---|---|
| `Actor` | leer im selben Terminal, sonst Tag des Bildschirms mit der Liste | `Aircraft` |

Dieselbe Zeile lässt Werteliste und Anzeigen die Ausgaben `Speed`, `Altitude` und `Phase` des gewählten Flugzeugs zeigen. Im selben Terminal gibt auch ein Tower den Kanal `Aircraft`, dann den Bildschirm der Liste über `SourceTag` trennen.

Derselbe Blueprint auf mehreren Bildschirmen mit gleichem Tag zeigt überall dieselbe Auswahl (`bSyncSameTag`).

## Blueprint

| Funktion | Wirkung |
|---|---|
| `GetAircraftList` | alle Einträge: Actor, Name, `Status`, gewählt |
| `GetSelectedAircraft`, `GetSelectedAircraftData` | gewähltes Flugzeug, mit allen Statusdaten |
| `SelectAircraft(Actor)`, `SelectNextAircraft(Step)`, `ClearAircraftSelection` | wählen, z. B. für eigene Knöpfe |
| `FindAircraft(Text)`, `ScrollAircraftList(Rows)`, `ScanAircraft` | suchen, scrollen, sofort neu suchen |
| `GetAircraftStatusLines(Aircraft)` | Überschriften und Werte wie auf dem Bildschirm |
| Events `OnAircraftListUpdated`, `OnAircraftSelected` | bei jedem Auffrischen, bei neuer Auswahl |

Am Flugzeug selbst liefert `GetFlightStatus` dieselben Daten.

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalAircraft.List` | jedes Flugzeug mit allen Werten, das gewählte mit `>` |
| `bcs.TerminalAircraft.Select <Nummer\|Name\|next\|previous\|clear>` | wählen wie mit einem Klick |
| `bcs.TerminalAircraft.Exchange` | `Aircraft` und `AircraftList` mit ihren Actors |
| `bcs.TerminalAircraft.Debug 1` | Statuszeile: Zahl in der Liste und im Level, Auswahl |

## Fehlersuche

| Zeichen | Ursache |
|---|---|
| *No active aircraft*, obwohl eins dasteht | es fliegt nicht. `bcs.Aircraft.List` zeigt die Phase, `bOnlyActive` aus zeigt es trotzdem |
| Start und Ziel sind *-*, Name ist der Actor-Name | Flugzeugklasse ist älter als die Liste (`class reports only its phase` im Log): neu schreiben und bauen |
| Liste auf einem Client leer | Phase und Flugplan werden nicht repliziert, vollständig nur im Einzelspieler und auf dem Listen-Server |
| ein bestimmtes Flugzeug fehlt | *Only These Actors* lässt es weg. `bcs.TerminalAircraft.OnlyActors` zeigt die Grenze, `clear` hebt sie auf |
| Klick reagiert nicht | am Terminal-Platz erst mit *Alt* den [Mauszeiger](../../terminal_station/details/mauszeiger.md) holen |
