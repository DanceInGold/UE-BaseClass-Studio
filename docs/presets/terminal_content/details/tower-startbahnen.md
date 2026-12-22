# 🪟 Terminal-Inhalt · Tower: Startbahn-Raster und eigene Warteschlange

← [Tower](tower.md) · [Datenaustausch](datenaustausch.md)

Der [Tower](tower.md) lässt sich auf zwei Fenster aufteilen. Das **Raster** zeigt die Flughäfen der Hauptbasis untereinander, jede Startbahn ist ein Knopf. Ein Klick gibt die Bahn über den Kanal `StartRunway` an die **Warteschlange** im anderen Fenster, die daraus sofort einen Flug macht.

```text
┌─ Fenster links: AtcView = Runways ─────┐   ┌─ Fenster rechts: AtcView = Queue ───────┐
│ North                                  │   │ Start runway   North / 27  free in 3 s  │
│ ┌──────┐ ┌──────┐ ┌──────┐ ┌──────┐    │   │ Destination    [<] East / 09 [>]        │
│ │ 09   │ │ 27   │ │ 18   │ │ 36   │    │──▶│ Delay          [-] 10 s [+] [Add flight]│
│ │ free │ │queue │ │free  │ │ 12 s │    │   │                                          │
│ └──────┘ └──────┘ └──────┘ └──────┘    │   │ Running, next start in 4 s, 1 in the air │
│ ┌──────┐                               │   │ 1. 27 -> East / 09   +10 s  waiting      │
│ │ H1   │                               │   │                                          │
│ └──────┘                               │   │ [Stop] [Clear done]                      │
│ South                                  │   └──────────────────────────────────────────┘
│ ┌──────┐ ┌──────┐                      │
│ │ 04   │ │ 22   │                      │
│ └──────┘ └──────┘                      │
└────────────────────────────────────────┘
```

```mermaid
flowchart LR
    R["🛫 WBP_TowerRunways<br/>AtcView = Runways"] -- "StartRunway<br/>Flughafen-Actor + North/27" --> Q["🛫 WBP_TowerQueue<br/>AtcView = Queue"]
    Q -- "Flug mit Ziel und Delay" --> W[Warteschlange]
    W -- "in the queue" -.-> R

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class R,Q,W s
```

## Ansichten (`AtcView`, *Tower*)

| Ansicht | zeigt | Kanal `StartRunway` |
|---|---|---|
| *Selection and queue* `Full` (Standard) | alles in einem Fenster wie bisher | nimmt eine Bahn: wählt sie in *< >*, mit `bAddFlightOnRunway` sofort ein Flug |
| *Runway grid* `Runways` | Flughäfen der Hauptbasis untereinander, je ein Raster ihrer Startbahnen | gibt die zuletzt geklickte Bahn |
| *Queue only* `Queue` | Start (aus dem Raster), Ziel, Wartezeit, Warteschlange, *Run* | nimmt die Bahn, sofort ein Flug |

## Raster

| Einstellung | Standard | Wirkung |
|---|---|---|
| `RunwayColumns` | 4 | höchstens so viele Bahnen nebeneinander, dann die nächste Reihe. Reihen ergeben sich aus der Zahl der Bahnen |
| `AirportRunwayColumns` | leer | eigene Spaltenzahl pro Flughafen, Schlüssel wie in `AtcNames` (Mesh-Component oder Actor) |
| `RunwayButtonLines` | 3.2 | Höhe eines Knopfs in Schriftzeilen |
| `RunwayButtonWidth` | 0 | Breite eines Knopfs in Schriftgrößen. 0: die Knöpfe teilen sich die Fensterbreite |
| `RunwayButtonGap` | 0.4 | Abstand zwischen zwei Knöpfen |
| `RunwayButtonBevel` | 0.5 | abgeschrägte Ecken der Knöpfe, 0: eckig |
| `RunwayNameFontSize` | 0 | Schriftgröße des Bahnnamens in Pixeln. 0: `AtcFontSize`. Knöpfe, Abstände und Boxen bleiben gleich groß |
| `RunwayStateFontSize` | 0 | Schriftgröße des Zustands (*free*, *in the queue*), sonst wie oben. Steht unter dem Namen |
| `RunwayGroupColumns` | leer | größerer Abstand nach diesen Spalten (ab 1), z. B. `2`: vier Spalten als zwei Paare |
| `RunwayGroupRows` | leer | größerer Abstand nach diesen Reihen (ab 1) |
| `RunwayGroupGap` | 1.5 | dieser Abstand in Schriftgrößen |

Alles unter *Tower › Runways*, Längen in Schriftgrößen (`AtcFontSize`). Die beiden Schriftgrößen ändern nur den Text, nicht das Raster.

### Boxen und Reihenfolge

```text
┌ Fenster ─────────────────────────────────┐
│  ↕ AirportBoxMargin                      │
│  ╭ North ───────────────────────────╮    │
│  │ ↕ AirportBoxPadding              │    │
│  │ ╭────╮ ╭────╮   ╭────╮ ╭────╮    │    │
│  │ │ 09 │ │ 27 │   │ 18 │ │ 36 │    │    │
│  │ ╰────╯ ╰────╯   ╰────╯ ╰────╯    │    │
│  ╰──────────────────────────────────╯    │
│  ↕ AirportBoxSpacing                     │
│  ╭ South ──────────╮                     │
```

| Einstellung | Standard | Wirkung |
|---|---|---|
| `AirportOrder` | leer | Flughäfen von oben nach unten, nach Name (Mesh-Component oder Actor wie in `AtcNames`) oder angezeigtem Namen. Nicht genannte folgen danach |
| `bAirportBoxes` | an | Box um jeden Flughafen mit seinen Bahnen |
| `AirportBoxMargin` | 0.5 | Abstand vom Fensterrand zur Box |
| `AirportBoxPadding` | 0.6 | Abstand von der Box zu Name und Knöpfen |
| `AirportBoxSpacing` | 0.6 | Abstand zwischen zwei Boxen |
| `AirportBoxBevel` | 0.8 | abgeschrägte Ecken der Box, 0: eckig |
| `AirportBoxColor` | grau-blau | Rahmen der Box, *Tower › Colors* |

Mit `RunwayButtonWidth` > 0 ist die Box so breit wie ihre Knöpfe, sonst so breit wie das Fenster. `bcs.TerminalTower.List` zeigt die Reihenfolge (*grid airports top to bottom*).

### Zustand

Zustand jeder Bahn unter ihrem Namen:

| Zustand | Farbe | Text (*Tower › Texts*) | Klickbar |
|---|---|---|:-:|
| frei | `AtcButtonColor` | `AtcRunwayFreeText` (*free*) | ✓ |
| Cooldown | `AtcDimColor` | `AtcCooldownFormat` (*free in {Seconds} s*) | ✓ |
| wartet in einer Warteschlange | `AtcFlyingColor` | `AtcRunwayQueuedText` (*in the queue*) | ✓, nimmt sie zurück |
| zuletzt geklickt | dicker Rahmen, bis der Flug startet | | ✓, nimmt sie zurück |

**Abwählen:** Ein zweiter Klick auf eine gewählte Bahn nimmt ihren wartenden Flug aus jeder Warteschlange. Flugzeuge in der Luft bleiben. Mit `bOneFlightPerRunway` aus fügt jeder Klick einen weiteren Flug hinzu, dann entfernt nur *x* in der Warteschlange.

**Nach dem Start** ist die Bahn sofort von selbst abgewählt, auf jedem Bildschirm und ohne Einstellung:

| Was noch wartet | Nach dem Start |
|---|---|
| derselbe Klick in einer zweiten Warteschlange ohne gemeinsamen Tag | der doppelte Flug wird entfernt |
| ein weiterer Flug von derselben Bahn | bleibt, wählt die Bahn aber erst wieder, wenn er in einer laufenden Warteschlange als nächster dran ist und der Cooldown vorbei ist |

Gewählte Bahnen meldet der Tower an die [Flughafen-Komponente](../../airport/README.md). Die [Effekt-Komponente](../../effect/details/ausloeser.md#schon-vor-dem-start-selected) kann damit schon vor dem Start auslösen.

## Namen der Bahnen

| Weg | Einstellung (*Tower › Texts*) | Ergebnis |
|---|---|---|
| fester Präfix + Platz im Raster | `AtcRunwayNameFormat` = `RWY {Number}` | *RWY 1*, *RWY 2* … je Flughafen in Lesereihenfolge |
| Reihe und Spalte | `AtcRunwayNameFormat` = `{Row}-{Column}` | *1-1*, *1-2*, *2-1*. Hängt von `RunwayColumns` ab |
| jede Bahn einzeln | `AtcNames`, Schlüssel `Socket` oder `Flughafen/Socket` | eigener Name. `Flughafen/Socket` gewinnt auch gegen das Format |
| nichts | | Socket-Name |

Platzhalter: `{Number}`, `{Row}`, `{Column}`, `{Socket}`. Die Namen gelten auch in der Warteschlange und in den Listen. Blueprint: `GetRunwayGridNumber`.

## Warteschlange

| Einstellung | Standard | Wirkung |
|---|---|---|
| `bAddFlightOnRunway` | an | eine genommene Bahn wird sofort ein Flug, mit gewähltem Ziel und Wartezeit. Aus: nur Start des neuen Flugs, dann *Add flight* |
| `bRunwaysFromOwnTerminal` | an | liest `StartRunway` vom eigenen Terminal, wenn keine Zeile in `Exchange Inputs` den Kanal nimmt |
| `AtcPickRunwayText` | *click a runway on the tower* | Start, solange noch keine Bahn kam |

Auf einem anderen Bildschirm: Zeile in `Exchange Inputs` mit `Channel` = `StartRunway` und `SourceTag` oder `SourceName` des Raster-Bildschirms ([Datenaustausch](datenaustausch.md)).

## Mehrere Bildschirme

```mermaid
flowchart LR
    RA["🛫 Raster<br/>Terminal A"] -- StartRunway --> QA["🛫 Warteschlange A"]
    RB["🛫 Raster<br/>Terminal B"] -- StartRunway --> QB["🛫 Warteschlange B"]
    QA <-- "gleicher Tag: eine Warteschlange" --> QB

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class RA,RB,QA,QB s
```

| Aufbau | Was passiert |
|---|---|
| Raster und Warteschlange auf jedem Terminal, Widget Components mit gleichem Tag (z. B. `TowerScreen`) | jede Warteschlange zeigt dieselben Flüge. Die älteste führt sie und startet die Flugzeuge, die anderen geben ihre Knöpfe an sie weiter |
| eine Warteschlange, mehrere Raster mit demselben Tag | eine Zeile in `Exchange Inputs` mit diesem `SourceTag` liest **alle** Raster, jeder Klick zählt, egal in welcher Reihenfolge |
| zwei Warteschlangen **ohne** gemeinsamen Tag oder aus verschiedenen Widget Blueprints lesen dasselbe Raster | jede macht einen eigenen Flug. Sobald einer startet, verschwindet der andere |
| eine Bahn wird von mehreren abgeglichenen Warteschlangen gelesen | wird trotzdem nur einmal ein Flug, jeder Klick hat eine eigene Nummer |

Ziel und Wartezeit wählt jede Warteschlange selbst. Abgleich aus: `bSyncSameTag` (*Content › Exchange*), eigene Gruppe: `SyncTag`. Prüfen: `bcs.TerminalTower.List` zeigt *queue runs here* oder *shown from leader …* und die Zeile *sync*.

## Einrichten

| Schritt | Wo | Was |
|:-:|---|---|
| 1 | Content Browser | zwei Widget Blueprints mit der Tower-Klasse als Elternklasse: `WBP_TowerRunways`, `WBP_TowerQueue` |
| 2 | `WBP_TowerRunways` › *Class Defaults* › *Tower* | `AtcView` = *Runway grid*, `RunwayColumns` nach Wunsch |
| 3 | `WBP_TowerQueue` › *Class Defaults* › *Tower* | `AtcView` = *Queue only*, `AircraftClass` setzen |
| 4 | Terminal › `Windows` | je ein Fenster mit einem der beiden Blueprints |
| 5 | Play | Bahn im Raster anklicken, in der Warteschlange steht der Flug, im Raster *in the queue* |

## Blueprint

| Funktion | Wirkung |
|---|---|
| `ClickRunway(Runway)` | wie ein Klick im Raster: wählen, beim zweiten Mal abwählen |
| `PickRunway(Runway)`, `PickRunwayIndex(Index)` | Bahn wählen, nie abwählen |
| `DeselectRunway(Runway)` | Bahn abwählen, wartende Flüge entfernen |
| `GetPickedRunway` | zuletzt geklickte Bahn |
| `SetStartRunway(Runway)` | Start der Warteschlange setzen, mit `bAddFlightOnRunway` sofort ein Flug |
| `GetStartAirportRunways(Airport)`, `GetRunwayColumns(Airport)` | Bahnen und Spalten eines Flughafens, z. B. für ein eigenes Raster |
| `IsRunwayQueuedAnywhere(Runway)` | wartet ein Flug irgendeiner Warteschlange auf dieser Bahn |
| `FindRunway(Actor, Detail)`, `GetRunwayDetail(Runway)` | Bahn aus Actor und *Flughafen/Socket* und zurück |

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalTower.PickRunway <Index\|Socket\|Flughafen/Socket>` | Bahn im Raster wählen |
| `bcs.TerminalTower.DeselectRunway <Socket\|Flughafen/Socket\|all>` | Bahn abwählen |
| `bcs.TerminalTower.List` | Zeile *view*: Ansicht, geklickte Bahn mit Zähler, genommene Startbahn, Zahl der Knöpfe |
| `bcs.TerminalTower.Exchange` | Raster: `StartRunway=<Actor>[North/27 #3]`. Warteschlange: Zeile `input StartRunway`, *found* |

## Fehlersuche

| Zeichen | Ursache |
|---|---|
| Warteschlange zeigt *click a runway on the tower* nach dem Klick | Raster nicht im selben Terminal: Zeile in `Exchange Inputs` mit `SourceTag`/`SourceName` des Raster-Bildschirms |
| Bahn kommt an, aber kein Flug | kein Ziel gewählt, Start gleich Ziel oder Bahn schon in der Warteschlange (Log *not added*) |
| Raster leer, *No airport found* | Flughäfen fehlen oder keiner ist Hauptbasis (`bMainBase`) |
| Bahn bleibt nach dem Start gewählt | `bcs.Airport.List`: *SELECTED by …* nennt den Bildschirm. Log beim Start: *start from …, selection taken back from …*. Fehlt die Zeile und endet die Zeile der Bahn in `bcs.Airport.List` nicht mit *… starts*, läuft noch alter Code: neu generieren und bauen |
| zweiter Klick wählt nicht ab | `bOneFlightPerRunway` ist aus, oder Raster und Warteschlange sind verschiedene Klassen |
