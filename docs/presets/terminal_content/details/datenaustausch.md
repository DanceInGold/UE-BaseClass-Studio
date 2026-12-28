# 🪟 Terminal-Inhalt · Datenaustausch zwischen Bildschirmen

← [Terminal-Inhalt](../README.md)

Baustein `tc_core`, gilt für **jeden** Inhalt. Jeder Inhalt gibt Actors an andere Bildschirme und nimmt Actors von ihnen, über benannte **Kanäle** wie `Selection` oder `Destination`. Schnittstelle `IBcsTerminalExchange`, für eigene Blueprint-Bildschirme `BcsScreenExchange`.

```mermaid
flowchart LR
    M[🗺️ Kontaktkarte<br/>Bildschirm B] -- "gibt Selection" --> X((Kanal))
    X -- "nimmt Destination" --> T[🛫 Tower<br/>Bildschirm A]
    T -- "gibt Destination,<br/>Aircraft" --> Y((Kanal))
    Y -- "nimmt Actor" --> W[📋 Werteliste<br/>Bildschirm C]
    BP[eigener Blueprint-<br/>Bildschirm] <-- "BcsScreenExchange" --> X

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class X,Y self
    class M,T,W partner
    class BP optional
```

## Kanäle

**Gibt:** andere Bildschirme lesen das. **Nimmt:** andere Bildschirme (oder `Exchange Inputs`) geben das hinein.

| Inhalt | Kanal | gibt | nimmt |
|---|---|---|---|
| alle | `Actor` | gezeigter Actor (Schiff des Terminals) | zeigt diesen Actor statt des Terminal-Actors, z. B. Werte eines Kontakts. *None*: zurück zum Terminal |
| alle | `Selection` | gewählter Kontakt des Terminals | wählt ihn für das ganze Terminal |
| alle | `HandedOver` | an die Turmsysteme übergebener Kontakt | – |
| 🗺️ Kontaktkarte, auch mit [Seekarte](seekarte.md) | `Contacts` | alle Kontakte auf der Karte | – |
| 🖱️ Steuerung | `Controlled` | Actor der Komponente, die gerade mit der Maus gesteuert wird | zeigt die Kameras dieses Actors, bereit zum Steuern ([mehr](steuerung.md)) |
| 🎯 Aufgaben | `Entry` | Eintrag der neuen Aufgabe, sonst die Auswahl | setzt den Eintrag wie *Take entry* |
| 🎯 Aufgaben | `Task` | Eintrag der laufenden, sonst der nächsten Aufgabe | – |
| 🎯 Aufgaben | `Tasks` | Einträge aller Aufgaben | – |
| 🛫 Tower | `Destination` | Ziel eines neuen Flugs. Ansicht *Runway grid*: nur ein übergebenes Ziel | wie `SetDestinationAirport` |
| 🛫 Tower | `StartAirport` | Flughafen der gewählten Startbahn | – |
| 🛫 Tower | `Aircraft` | alle Flugzeuge in der Luft | – |
| 🛫 Tower | `StartRunway` | nur Ansicht *Runway grid*: Flughafen-Actor der geklickten Bahn, Detail `Flughafen/Socket` | Ansichten *Queue only* und *Full*: Start des neuen Flugs, mit `bAddFlightOnRunway` sofort ein Flug ([mehr](tower-startbahnen.md)) |
| ✈️ Flugzeugliste | `Aircraft` | gewähltes Flugzeug | wählt es in der Liste |
| ✈️ Flugzeugliste | `AircraftList` | alle Flugzeuge der Liste | – |

Lageanzeige, Live-Status, HELM, Kamerasicht, Werteliste und Anzeigen haben die gemeinsamen Kanäle. Über `Actor` zeigen sie die Werte eines anderen Actors.

## Mehrere Bildschirme mit demselben Tag

| Regel | Wirkung |
|---|---|
| eine Zeile in `Exchange Inputs` findet mehrere Bildschirme | alle zählen. Der Bildschirm, der sich zuletzt geändert hat, gewinnt |
| Inhalte desselben Blueprints, deren Widget Components einen gemeinsamen Tag haben | bilden eine Gruppe und gleichen sich ab. Actor-Tags zählen nicht, sonst wäre z. B. jeder Bildschirm mit `Ship` in einer Gruppe. Was abgeglichen wird, bestimmt der Inhaltstyp, z. B. die [Tower-Warteschlange](tower-startbahnen.md#mehrere-bildschirme) |

| Einstellung (*Content › Exchange*) | Standard | |
|---|---|---|
| `bSyncSameTag` | an | Abgleich mit gleichem Tag an der Widget Component |
| `SyncTag` | leer | eigene Gruppe statt der Tags des Bildschirms |

Was abgeglichen wird:

| Inhalt | abgeglichen | warum nicht mehr |
|---|---|---|
| alle | gewählter Kontakt (`Selection`): eine Wahl auf einem Terminal zeigt ihn auf den anderen Terminals der Gruppe | dort richtet er kein Turmsystem aus und wählt nichts im Erfassungssystem, auch mit `bAutoHandOver` und `bSyncDetection`. Das tun nur Wahlen auf dem Terminal selbst |
| 🛫 Tower | eine gemeinsame Warteschlange, der älteste Inhalt startet die Flugzeuge | Ziel und Wartezeit wählt jeder Bildschirm selbst |
| 🎯 Aufgaben | eine gemeinsame Aufgabenliste: die des Terminals mit dem ältesten Inhalt | Eintrag und Anzahl der neuen Aufgabe bleiben pro Bildschirm |
| ✈️ Flugzeugliste | gewähltes Flugzeug | Bildlauf bleibt pro Bildschirm |
| 🗺️ Kontaktkarte | Auswahl (siehe alle) | Zoom und Ausschnitt bleiben pro Bildschirm, sonst kann man nicht auf einem nah und auf dem anderen weit schauen |
| 📷 Kamerasicht, 🖱️ Steuerung | – | jeder Bildschirm zeigt seine eigene Kamera, zwei gleiche Bilder bringen nichts |
| 🧭 Lage, 📊 Status, HELM, Werte, Anzeigen | – | zeigen nur den Zustand des Actors, der ist ohnehin für alle gleich |
| 🛫 Tower-Raster | – | die zuletzt geklickte Bahn bleibt pro Raster, sonst zählte ein Klick doppelt. *in the queue* sehen alle |

Blueprint: `GetSyncPartners`, `GetSyncLeader` (der älteste Inhalt der Gruppe), `GetSyncKeys`. Prüfen: `bcs.<Inhalt>.Exchange` zeigt die Zeile *sync* und bei mehreren Bildschirmen *found N screens*.

## Detail und Zähler

Ein Kanal gibt immer Actors. Manche Inhalte sagen zusätzlich, welcher **Teil** des Actors gemeint ist, und zählen jedes neue Geben mit.

| | Wozu | Beispiel |
|---|---|---|
| Detail (`FName`) | Teil des Actors, z. B. eine Bahn | `StartRunway` = Flughafen-Actor, Detail `North/27` |
| Zähler | dieselbe Bahn zweimal geklickt zählt zweimal | `#3` in `bcs.<Inhalt>.Exchange` |

`Exchange Inputs` lesen beides mit und nehmen neu, wenn sich Actor, Detail oder Zähler ändern. Blueprint: `GetOutputDetail(Channel)`, `ReceiveActorDetail(Channel, Actor, Detail)`, `GetLastReceivedDetail()`. C++: `GetExchangeDetail`, `GetExchangeSerial`, `ReceiveExchangeDetail` an `IBcsTerminalExchange`, Inhalte ohne Detail brauchen nichts davon.

## Einrichten: ohne Blueprint (*Content › Exchange*)

`Exchange Inputs` am Inhalt, der etwas **nimmt**. Pro Zeile ein Kanal.

| Feld | Standard | Bedeutung |
|---|---|---|
| `Channel` | `Selection` | eigener Kanal, der den Actor nimmt |
| `SourceTag` | leer | anderer Bildschirm: Tag am Actor oder an der Widget Component |
| `SourceName` | leer | anderer Bildschirm: Text im Namen von Widget, Widget Component oder Actor. Beide leer: eigenes Terminal |
| `SourceChannel` | leer | Kanal, der dort gelesen wird. Leer: wie `Channel` |

Gelesen wird bei jedem Auffrischen, solange der Inhalt sichtbar ist. Weitergegeben wird nur bei Änderung. Fehlt der Bildschirm, sucht der Inhalt höchstens einmal pro Sekunde neu.

**Beispiel: Ziel des Towers per Klick auf die Karte eines anderen Bildschirms**

| Schritt | Wo | Was |
|:-:|---|---|
| 1 | Level, Actor des Karten-Bildschirms | *Actor › Tags* › `MapScreen` |
| 2 | `WBP_Tower` › *Class Defaults* › *Content › Exchange* › `Exchange Inputs` › `+` | `Channel` = `Destination`, `SourceTag` = `MapScreen`, `SourceChannel` = `Selection` |
| 3 | Play, auf der Karte klicken | *Destination* im Tower zeigt den Kontakt |

Weitere Beispiele:

| Ich will … | `Channel` | `SourceTag` | `SourceChannel` |
|---|---|---|---|
| Werteliste zeigt den Kontakt, der auf der Karte gewählt ist | `Actor` | Karten-Bildschirm | `Selection` |
| Kamerasicht zeigt die Kamera des Flugzeugs, das in der [Flugzeugliste](flugzeugliste.md) gewählt ist | `Actor` | Bildschirm mit der Liste | `Aircraft` |
| zwei Terminals mit derselben Auswahl | `Selection` | anderes Terminal | leer |
| Kamerasicht zeigt das Schiff, das der Tower als Ziel hat | `Actor` | Tower-Bildschirm | `Destination` |
| Aufgaben übernehmen den Eintrag eines anderen Aufgaben-Bildschirms | `Entry` | anderer Bildschirm | leer |

## Einrichten: aus Blueprints (*Content › Exchange*)

| Funktion | Wirkung |
|---|---|
| `GetOutputActor(Channel)`, `GetOutputActors(Channel)` | was dieser Inhalt gibt |
| `ReceiveActor(Channel, Actor)` | diesem Inhalt etwas geben. *True*, wenn er den Kanal nimmt |
| `FindExchangeScreen(Tag, Name)` | anderen Bildschirm suchen, beide leer: eigenes Terminal |
| `ReadActorFrom(Screen, Channel)` | lesen, was ein anderer Bildschirm gibt |
| `SendActorTo(Screen, Channel, Actor)` | einem anderen Bildschirm etwas geben, gibt zurück, wie viele es genommen haben |
| `AddExchangeInput(…)` | Zeile in `Exchange Inputs` zur Laufzeit |
| `GetOutputChannels`, `GetInputChannels` | Kanäle dieses Inhalts |
| Event `OnActorReceived(Channel, Actor)` | bei jedem genommenen Actor, auch für eigene Kanäle eines Blueprints |

## Eigener Blueprint-Bildschirm

Ein eigenes Widget nimmt am Austausch teil, ohne generierte Klasse.

| Weg | Gibt | Nimmt |
|:-:|---|---|
| 1 | *Class Settings › Interfaces › Add* `BcsScreenExchange`, Funktion `Get Bcs Exchange Actor` | Funktion `Receive Bcs Exchange Actor`, *True* zurückgeben |
| 2 | Actor-Variable oder Liste von Actors, die wie der Kanal heißt, z. B. `Destination` | Funktion `Receive<Kanal>` mit Actor-Parameter, z. B. `ReceiveDestination` |
| 3 | Funktion ohne Parameter, die wie der Kanal heißt und einen Actor zurückgibt | Actor-Variable, die wie der Kanal heißt |

Gesucht wird im Bildschirm selbst und in allen Widgets darin, also auch im Inhalt jedes Fensters.

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.<Inhalt>.Exchange [Filter]` | Kanäle mit ihren Actors, jede Zeile von `Exchange Inputs` mit *found* oder *NOT found* |
| `bcs.<Inhalt>.Send <Kanal> <ActorName\|clear> [Filter]` | Actor auf einem Kanal geben, wie ein anderer Bildschirm |
| `bcs.<Inhalt>.List` | dasselbe als Teil des Zustands |
| `bcs.<Inhalt>.Debug 1` | Statuszeile mit `took <Kanal>=<Actor>` |

Aus Blueprints: `Log<Kurzname>()`.

## Fehlersuche

| Meldung in `Exchange` | Ursache |
|---|---|
| `screen NOT found` | Tag sitzt nicht am Actor oder an der Widget Component, Name falsch, oder der Bildschirm ist noch nicht gespawnt (sucht weiter) |
| `found …, but it gives no channel …` | Kanal gibt es dort nicht, Schreibweise prüfen. Liste mit `bcs.<Inhalt>.Exchange` am anderen Inhalt |
| `not read yet (content hidden?)` | Inhalt war noch nicht sichtbar, nur sichtbare Inhalte lesen |
| `Send` meldet *does not take the channel* | Inhalt nimmt den Kanal nicht, nur `OnActorReceived` feuert |

## Für neue Inhalte

Jeder neue Inhaltstyp bekommt eigene Kanäle, wenn er etwas Eigenes zeigt oder wählt: `Add<Typ>Channels`, `Get<Typ>Exchange`, bei Eingängen `Receive<Typ>Exchange`, eingehängt in `tc_core`. `pnpm test` prüft das (`scripts/test/terminal-exchange.test.mjs`).
