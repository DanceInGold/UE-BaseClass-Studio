# 🪟 Terminal-Inhalt

> Ein Inhalt für ein Fenster des [Terminals](../terminal/README.md). Pro Klasse genau ein Typ: Kontaktkarte, Lageanzeige, Live-Status, HELM, Kamerasicht, Steuerung mit der Maus, Werteliste, Anzeigen, Aufgaben, Tower oder Flugzeugliste.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `terminal_content` | User Widget (`Abstract`) | `TerminalMapContent` | `TerminalMap` | 🟡 | `UMG`, `Slate`, `SlateCore`, `InputCore` |

🟡 Anzeige lokal, was das Terminal mit einer Auswahl macht, wirkt nur mit Authority.

## Was es macht

| | Typ | Zeigt | Liest |
|---|---|---|---|
| 🗺️ | [**Kontaktkarte**](details/kontaktkarte.md) | runde, zoombare Karte mit Kontakten, Klick wählt. Dazu die [**Seekarte**](details/seekarte.md) mit Küsten, Echos und Zonen | `DetectedActors`, [Weltsystem](../world/README.md) |
| 🧭 | **Lageanzeige** | Position, Lage, Kurs, Fahrt, Ruder, Fahrstufe | Transformation, `RudderAngle`, `Throttle` |
| 🩺 | **Live-Status** | Zustand jeder Komponente | `bOnline`, `State`, `Heat`, `HealthRatio`, `bDead` |
| 🎛️ | [**HELM**](details/helm.md) | Steuerstand: Kompass, Krängung, Ruder, Fahrhebel, Drohne | Schiffsbewegung, Drohnenkamera |
| 📷 | [**Kamerasicht**](details/kamerasicht.md) | Kamerabild mit Markierung des gewählten Kontakts | jede Klasse mit `cam` |
| 🖱️ | [**Steuerung**](details/steuerung.md) | Kamerabild, aus dem man Kamera oder Turmsystem mit der Maus dreht, zoomt und auslöst | jede Klasse mit `mouse_control` |
| 📋 | [**Werteliste**](details/werteliste.md) | beliebige Ausgaben als Zeilen *Name Wert Einheit* | jede Ausgabe jeder Klasse |
| 🎚️ | [**Anzeigen**](details/anzeigen.md) | beliebige Ausgaben grafisch: Drehung eigener Symbole mit Nullwinkel, Balken, Text, Lampe | jede Ausgabe jeder Klasse |
| 🛫 | [**Tower**](details/tower.md) | Flüge planen: Startflughafen und -bahn der Hauptbasis, Zielbahn, Wartezeit, Warteschlange mit ^ v x, Run. Aufteilbar in Startbahn-Raster und Warteschlange | alle [Flughäfen](../airport/README.md), spawnt [Flugzeuge](../aircraft/README.md) |
| ✈️ | [**Flugzeugliste**](details/flugzeugliste.md) | alle aktiven Flugzeuge, Klick zeigt Statusdaten: Phase, Tempo, Höhe, Steigrate, Kurs, Start, Ziel, Entfernung | jedes [Flugzeug](../aircraft/README.md) im Level |
| 🎯 | [**Aufgaben**](details/aufgaben.md) | Aufgaben-Warteschlange: Eintrag übernehmen, Anzahl, bestätigen, Liste mit ^ v x, Run | Warteschlange des Terminals (`tm_queue`), Auswahl vom eigenen oder einem [anderen Terminal](details/aufgaben-auswahl-anderes-terminal.md) |

Jeder Inhalt gibt und nimmt Actors über **Kanäle**, auch von Bildschirm zu Bildschirm: [Datenaustausch](details/datenaustausch.md).

Funktioniert auch **ohne Terminal** (*Create Widget*, *Add to Viewport*), dann mit eigenem `TargetActor`, `RefreshInterval` und eigener Auswahl.

## So funktioniert es

```mermaid
flowchart LR
    T[🖥️ Terminal] -- "Quellen (Source-Filter),<br/>Auswahl, Takt" --> C[Inhalt<br/>tc_core]
    C --> V{sichtbar?}
    V -- ja --> R[Werte per Name lesen<br/>und zeichnen]
    V -- nein --> P[pausiert,<br/>Zustand bleibt]
    R -- "Klick: SetTerminalSelection" --> T

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef core fill:#2563eb,stroke:#1e40af,color:#ffffff
    class T,V,R,P s
    class C core
```

Werte kommen per Name, erst aus der `Data`-Struct einer generierten Klasse, dann aus eigenen Properties einer Komponente. Textfelder und Bereiche im Layout sind `BindWidgetOptional`: Gibt es ein Element mit genau dem Namen, wird es befüllt, sonst zeichnet der Inhalt selbst.

## Kompatible Presets

```mermaid
flowchart LR
    me((🪟 Terminal-Inhalt))
    term[🖥️ Terminal] === me
    det[📡 Erfassungssystem] -- Kontakte --> me
    sm[🚢 Schiffsbewegung] -- "Kurs, Fahrt, Ruder" --> me
    dc[🛸 Drohnenkamera] -- DroneState --> me
    hp[❤️ Lebenspunkte] -- "HealthRatio, bDead" --> me
    tur[🗼 Turmsystem] -- "Kamera, Ammo, Heat" --> me
    cam[📷 Kamera] -- Kamerabild --> me
    term -- "Aufgaben<br/>(tm_queue)" --> me
    ap[🛬 Flughafen] -- Landebahnen --> me
    me -- "spawnt, Flugplan" --> ac[✈️ Flugzeug]
    ac -- Statusdaten --> me
    wo[🌍 Weltsystem] -- "Seekarte, Zonen" --> me
    any[jede Klasse] -. Ausgaben .-> me
    me <-. "Kanäle<br/>(Datenaustausch)" .-> scr[andere Bildschirme]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class term,det,sm,dc,hp,tur,ap,ac,cam,wo partner
    class any,scr optional
```

| Preset | Gelesen von | Einstellen |
|---|---|---|
| [🖥️ Terminal](../terminal/README.md) | allen, liefert Quellen und Auswahl, für *Aufgaben* die Warteschlange. *Aufgaben* liest die Auswahl wahlweise von einem anderen Terminal | `Windows` › `Contents`, `tm_queue`, `SelectionSourceTag` |
| [📡 Erfassungssystem](../detection/README.md) | Kontaktkarte, Kamerasicht (Markierung) | `ContactListField` |
| [🚢 Schiffsbewegung](../ship_movement/README.md) | HELM, Lageanzeige, Anzeigen (z. B. `Heel`, `Rudder`) | Feldnamen unter *Helm › Erweitert*, `Gauges` › `Value` |
| [🛸 Drohnenkamera](../drone_camera/README.md) | HELM | `DroneStateField` |
| [❤️ Lebenspunkte](../health/README.md) | HELM, Live-Status | `DamagedBelow` |
| [📷 Kamera](../camera/README.md) | Kamerasicht, auch an anderen Actors. Steuerung dreht und zoomt sie | Komponentenname als `Source`, `SourceActors`, `mouse_control` |
| [🪑 Terminal-Platz](../terminal_station/README.md) | Steuerung bekommt Maus und Klicks | `ts_control` |
| [🗼 Turmsystem](../turret/README.md) | Kamerasicht, Steuerung, Live-Status, Werteliste, Anzeigen | Baustein `cam`, `Source` |
| [🛬 Flughafen](../airport/README.md) | Tower: alle Bahnen, Start von der Hauptbasis, Cooldown pro Bahn | `bMainBase`, `RunwayCooldown` |
| [✈️ Flugzeug](../aircraft/README.md) | Tower spawnt es und übergibt den Flugplan, Flugzeugliste zeigt seine Statusdaten | `AircraftClass`, `AircraftName` am Flugzeug |
| [🌍 Weltsystem](../world/README.md) | Kontaktkarte: Seekarte mit Land, Echos und Zonen | Baustein `tc_chart`, sonst nichts |

## Bausteine

Pro Klasse **ein** Typ, die Typ-Bausteine schließen sich gegenseitig aus. Jeder Inhalt zeigt nur einstellbare Texte: alles mit Namen steht unter *<Kategorie> › Texts*. Für einen anderen Typ in der App *Kontaktkarte* aus- und den gewünschten einschalten.

| Baustein | | Was er bringt |
|---|:-:|---|
| **Inhalt-Grundgerüst** `tc_core` | ✓ | `Label`, `Brightness`, `IBcsTerminalContent`, `GetContentActor`, `GetContentSources`, `GetTerminalSelection`, `SetTerminalSelection`, `RequestWindowContent`, `SourceActors`, `SetSourceActors`, `GetSourceActorList`, `OnlyActorClasses`, `OnlyActors`, `SetOnlyActors`, `IsActorAllowed`, `GetOnlyActorList`, Events `OnContentRefreshed`, `OnContentShownChanged`. Datenaustausch: `IBcsTerminalExchange`, Kanäle `Actor`, `Selection`, `HandedOver`, `ExchangeInputs`, `ReceiveActor`, `GetOutputActor`, `ReadActorFrom`, `SendActorTo`, Event `OnActorReceived`, für Blueprint-Bildschirme `BcsScreenExchange` |
| **Inhalt: Kontaktkarte** `tc_map` | ✓ | Karte, Zoom, Klick wählt. Kanal `Contacts`. Layout optional `ContactMap`, `ContactListText`, `SelectedContactText` |
| **Seekarte in der Kontaktkarte** `tc_chart` | ✓ | Zusatz zu `tc_map`: Land, Küste, Packeis, Zonen, Echos, Messbereiche in Seemeilen, Ort am Mauszeiger. `SetChartVisible`, `SetEchoesVisible`, `SetChartRange`, `GetChartCursor`, `LocalToChart`, `HasChart`. Layout optional `ChartRangeLabel`, `ChartCursorLabel` |
| **Inhalt: Lageanzeige** `tc_nav` | | `GetNavState`. Layout optional `PositionText`, `HeadingText`, `AttitudeText`, `SpeedText`, `RudderText`, `ThrottleText` |
| **Inhalt: Live-Status** `tc_status` | | `DamagedBelow`, `GetSystemStatus`. Layout optional `StatusListText` |
| **Inhalt: HELM** `tc_helm` | | Steuerstand, Teile einzeln abschaltbar, eigene Bilder, `ToggleDrone`, `SwitchDroneMode` |
| **Inhalt: Kamerasicht** `tc_camera` | | Kamerabild, Mittelmarkierung, Zielmarkierung, Knöpfe zum Wechseln, Mausrad zoomt, `NextCamera`, `PreviousCamera`, `ZoomShownCamera` |
| **Inhalt: Steuerung mit der Maus** `tc_control` | | Kamerasicht plus Maussteuerung: Zeiger im Bild, Klick startet, `StartMouseControl`, `StopMouseControl`, `MoveMouseControl`, `PressMouseControl`, Events `OnScreenControlChanged`, `OnMouseControlRequested`. Kanal `Controlled`. Schaltet `tc_camera` mit ein. Layout optional `ControlInfoText` |
| **Inhalt: Werteliste** `tc_values` | | `Rows` mit Wert aus dem Dropdown, `GetValueLines`, `AddValueRow` |
| **Inhalt: Anzeigen** `tc_gauges` | | `Gauges`: pro Anzeige Wert, Quelle, Typ (*Rotation*, *Bar*, *Text*, *Lamp*), `ZeroAngle`, eigene `Symbols`. `GetGaugeStates`, `GetGaugeAngle`, `AddGauge`, `SetGaugeOverride`. Layout optional: Bereiche per `Area`, Widgets per `LayoutWidget` |
| **Inhalt: Aufgaben-Warteschlange** `tc_queue` | | Knöpfe *Take entry*, *-*, *+*, *Confirm*, *^*, *v*, *x*, *Run*, *Stop*, *Clear done*. `TakeSelectedEntry`, `ConfirmTask`, `MoveTaskUp`, `RemoveTask`, `RunQueue`, `GetQueueTasks`. Auswahl von einem anderen Terminal: `SelectionSourceTag`, `SelectionSourceName`, `SetSelectionSourceTerminal`. Kanäle `Entry`, `Task`, `Tasks`. Layout optional `QueueListText` |
| **Inhalt: Tower (Flugverkehr)** `tc_atc` | | Knöpfe *<*, *>*, *-*, *+*, *Add flight*, *^*, *v*, *x*, *Run*, *Stop*, *Clear done*. `AircraftClass`, `bOneFlightPerRunway`, `ChangeStartAirport`, `ChangeDestination`, `AddFlight`, `AddFlightTo`, `RunFlights`, `LaunchFlight`, `GetFlights`, Event `OnFlightLaunched`. Ziel als Actor: `SetDestinationAirport`, Schnittstelle `BcsDestinationSource`, `DestinationSourceTag`. Ansicht `AtcView` (Full, Runways, Queue), `RunwayColumns`, `PickRunway`, `DeselectRunway`, `SetStartRunway`. Kanäle `Destination`, `StartAirport`, `Aircraft`, `StartRunway`. Namen `AtcNames`. Layout optional `AtcListText` |
| **Inhalt: Flugzeugliste** `tc_aircraft` | | Liste und Status, Klick wählt, Mausrad scrollt. `bOnlyActive`, `bSelectOnTerminal`, `GetAircraftList`, `GetSelectedAircraftData`, `SelectAircraft`, `SelectNextAircraft`, `FindAircraft`, `GetAircraftStatusLines`, Events `OnAircraftListUpdated`, `OnAircraftSelected`. Kanäle `Aircraft`, `AircraftList`. Namen `AircraftPlaceNames`. Layout optional `AircraftListText`, `AircraftStatusText` |
| **Debug und Konsolenbefehle** `tc_debug` | ✓ | Statuszeile pro Inhalt, `Log<Kurzname>()` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Name im Reiter | `Label` | *Content* |
| Actor von einem anderen Bildschirm nehmen, z. B. Ziel aus der Auswahl einer Karte | `ExchangeInputs`: `Channel`, `SourceTag`, `SourceName`, `SourceChannel` | *Content › Exchange* |
| Werte eines anderen Actors zeigen | `ExchangeInputs` mit `Channel` = `Actor` | *Content › Exchange* |
| nur dieser Inhalt dunkler | `Brightness` | *Content* |
| nur eine Komponente zeigen (z. B. vorderer Turm) | `Source` im Fenster-Eintrag des Terminals | Terminal › *Windows* |
| auch Komponenten anderer Actors lesen, z. B. deren [Kameras](../camera/README.md) | `SourceActors` im Fenster-Eintrag, ohne Terminal am Inhalt: Actor-Namen oder Tags mit Komma | Terminal › *Windows*, *Content* |
| nur bestimmte Actors zeigen, z. B. einen von zwei Flugzeug-Blueprints | *Only These Actors* im Fenster-Eintrag, ohne Terminal am Inhalt: `OnlyActorClasses`, `OnlyActors` ([mehr](details/nur-diese-actors.md)) | Terminal › *Windows*, *Content* |
| Kartenmaßstab | `MapRange` (50000 cm), `MinMapRange`, `MaxMapRange`, `ZoomStep` (1,5) | *Map* |
| Karte Norden oben | `bHeadingUp` aus | *Map* |
| Seekarte: Messbereiche, Karte, Zonen, Farben | `ChartRanges`, `StartChartRange` (6 sm), `bShowChart`, `bShowZones` | *Map › Chart* |
| Seekarte: Echos, Rauschen, Strahl | `bShowEchoes`, `EchoNoise` (0,3), `bSweep`, `SweepTime` (2,5 s) | *Map › Echoes* |
| Kompassrose Norden oben | `bRoseHeadingUp` aus | *Helm* |
| HELM-Teile ausblenden | `bShowTape`, `bShowRose`, `bShowHeel`, `bShowRudder`, `bShowThrottle`, `bShowInfo` | *Helm › Parts* |
| eigene Symbole | `ShipImage`, `ContactImage` bzw. `HullImage`, `ShipImage`, `RoseImage` | *Map › Images*, *Helm › Images* |
| ab wann „beschädigt“ | `DamagedBelow` (0,5) | *Status* |
| Lageanzeige liest andere Werte | `RudderField`, `ThrottleField` | *Navigation* |
| Kamera-Overlay | `bShowCrosshair`, `bShowTargetMarker`, `bShowInfo`, `NextCameraKey` (C), `bShowCameraButtons`, `bWheelZoomsCamera` | *Camera View* |
| Zeiger und Start der Maussteuerung | `ControlCursorColor`, `ControlCursorSize` (3 %), `bClickStartsControl` (an) | *Mouse Control* |
| Zeilen der Werteliste | `Rows`, `Decimals` (1), `MissingText` („-“), `ValueFont` | *Values* |
| Symbol dreht mit einem Wert (Krängung, Ruder) | `Gauges` › `Type` *Rotation*, `ZeroAngle` (0°), `DegreesPerUnit` (1), `Symbols` | *Gauges* |
| Balken, Zahl, Lampe | `Gauges` › `Type`, `MinValue` (-45), `MaxValue` (45), `Threshold` (0,5) | *Gauges* |
| Anzahl einer neuen Aufgabe, Schritt von - und + | `DefaultActivations` (5), `ActivationStep` (1) | *Queue* |
| Flugzeug des Towers, Wartezeit eines neuen Flugs | `AircraftClass`, `DefaultDelay` (10 s), `DelayStep` (5 s) | *Tower* |
| gleiche Inhalte auf Bildschirmen mit gleichem Tag (Widget Component) abgleichen | `bSyncSameTag` (an), `SyncTag` ([mehr](details/datenaustausch.md#mehrere-bildschirme-mit-demselben-tag)) | *Content › Exchange* |
| Tower-Raster: Abstand zwischen Gruppen, Namen nach Platz | `RunwayGroupColumns`, `RunwayGroupRows`, `RunwayGroupGap` (1.5), `AtcRunwayNameFormat` |
| Tower-Raster: Box je Flughafen, Reihenfolge, Knopfgröße, Bevel, Schriftgrößen für Name und Zustand | `bAirportBoxes`, `AirportBoxMargin`, `AirportBoxPadding`, `AirportBoxSpacing`, `AirportOrder`, `RunwayButtonWidth`, `RunwayButtonGap`, `RunwayButtonBevel`, `RunwayNameFontSize`, `RunwayStateFontSize` | *Tower › Runways* | *Tower › Runways*, *Tower › Texts* |
| Tower: Startbahn-Raster und Warteschlange in zwei Fenstern | `AtcView`, `RunwayColumns` (4), `AirportRunwayColumns`, `bAddFlightOnRunway` (an) | *Tower*, *Tower › Runways* |
| Tower: jede Startbahn mehrmals in die Warteschlange | `bOneFlightPerRunway` (an) aus | *Tower* |
| Tower: Zielflughafen von einem anderen Bildschirm | `DestinationSourceTag`, `DestinationSourceName`, `DestinationField` (`DestinationAirport`) | *Tower › Destination* |
| Flugzeugliste: auch geparkte und gelandete Flugzeuge | `bOnlyActive` (an) aus | *Aircraft List* |
| Flugzeugliste: Breite, Suche nach neuen Flugzeugen | `ListShare` (0,45), `AircraftScanInterval` (0,5 s) | *Aircraft List* |
| Kamera oder Werte des gewählten Flugzeugs zeigen | `ExchangeInputs`: `Channel` = `Actor`, `SourceChannel` = `Aircraft` | anderer Inhalt, *Content › Exchange* |
| jedes angezeigte Wort ändern, z. B. *Start airport* | `FText`-Properties, Platzhalter wie `{Seconds}` | *Tower › Texts*, *Helm › Texts*, *Queue › Texts*, *Map › Texts*, *Navigation › Texts*, *Status › Texts*, *Camera › Texts*, *Mouse Control › Texts*, *Values › Texts*, *Gauges › Texts*, *Aircraft List › Texts* |
| Namen von Flughäfen und Bahnen im Tower | `AtcNames` | *Tower › Texts* |
| Aufgaben mit eigenen Knöpfen | `bDrawQueue` aus, Blueprint-Funktionen unter *Queue* | *Queue* |
| Aufgabenliste auf einem Bildschirm, Auswahl auf der Karte eines anderen | `SelectionSourceTag` oder `SelectionSourceName` (leer = eigenes Terminal), zur Laufzeit `SetSelectionSourceTerminal` | *Queue › Selection* |

## Konsole und Debug

`<Inhalt>` ist der Kurzname der Klasse: `TerminalMapContent` → `TerminalMap`.

| Befehl | Wirkung |
|---|---|
| `bcs.<Inhalt>.List [Filter]` | Zustand und Werte dieses Inhaltstyps |
| `bcs.<Inhalt>.Refresh [Filter]` | sofort neu lesen, auch unsichtbar |
| `bcs.<Inhalt>.Brightness <Wert>` | Helligkeit dieses Typs |
| `bcs.<Inhalt>.SourceActors [Namen\|clear] [Filter]` | welche anderen Actors gelesen werden, oder setzen |
| `bcs.<Inhalt>.OnlyActors [Namen\|clear] [Filter]` | auf welche Actors der Inhalt begrenzt ist, oder setzen |
| `bcs.<Inhalt>.Exchange [Filter]` | Kanäle mit ihren Actors, Zeilen von `ExchangeInputs` mit *found* oder *NOT found* |
| `bcs.<Inhalt>.Send <Kanal> <ActorName\|clear> [Filter]` | Actor auf einem Kanal geben, wie ein anderer Bildschirm |
| `bcs.TerminalMap.Zoom <in\|out\|Meter>` | Karten zoomen |
| `bcs.TerminalMap.Range [sm]`, `bcs.TerminalMap.Chart [0\|1]`, `bcs.TerminalMap.Echoes [0\|1]` | Seekarte: Messbereich, Karte, Echos |
| `bcs.TerminalHelm.Drone [toggle\|mode]` | Drohne starten, holen, Modus wechseln |
| `bcs.TerminalCamera.NextCamera` | nächste Kamera |
| `bcs.TerminalCamera.PreviousCamera` | vorige Kamera |
| `bcs.TerminalCamera.Zoom <in\|out>` | Zoomstärke der gezeigten Kamera |
| `bcs.TerminalControl.Control on\|off\|left\|right\|log` | gezeigte Komponente ohne Maus steuern, `Control move 20 5` bewegt den Zeiger um Grad |
| `bcs.TerminalValues.List` | jede Zeile mit Wert und Quelle oder `NOT FOUND in any source` |
| `bcs.TerminalTasks.Confirm [Anzahl]` | gewählten Eintrag als Aufgabe bestätigen, wie die Knöpfe |
| `bcs.TerminalTasks.Source [show\|own\|Name\|tag=Tag]` | woher die Auswahl kommt, eigenes Terminal oder anderes per Name oder Tag |
| `bcs.TerminalTower.AddFlight [Sekunden]` | Flug mit der aktuellen Auswahl in die Warteschlange |
| `bcs.TerminalTower.Flights <run\|stop\|clear\|launch\|scan\|next>` | Warteschlange starten, anhalten, aufräumen, ersten Flug sofort, Flughäfen suchen, nächstes Ziel |
| `bcs.TerminalTower.PickRunway <Index\|Socket\|Flughafen/Socket>` | Bahn im Startbahn-Raster wählen |
| `bcs.TerminalTower.DeselectRunway <Socket\|Flughafen/Socket\|all>` | Bahn wieder abwählen, wartende Flüge verlassen die Warteschlange |
| `bcs.TerminalTower.Destination <ActorName\|clear>` | Actor als Zielflughafen übergeben, *clear* zurück |
| `bcs.TerminalAircraft.Select <Nummer\|Name\|next\|previous\|clear>` | Flugzeug in der Liste wählen |
| `bcs.TerminalGauges.Set <Nr\|all> <Wert\|off>` | Testwert statt Quelle, z. B. Nullwinkel und Symbole prüfen ohne fahrendes Schiff |
| `bcs.<Inhalt>.Debug 1` | Statuszeile pro sichtbarem Inhalt, Karte mit Klickradius, HELM mit Kurs, Fahrt, Ruder, Krängung, Anzeigen mit Rahmen, Wert und Winkel |

Pro Instanz `bDrawDebug`, aus Blueprints `Log<Kurzname>()`. Nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Kontaktkarte](details/kontaktkarte.md) | Darstellung, Zoom, Wählen, eigene Optik |
| [Seekarte](details/seekarte.md) | Küsten, Echos und Zonen unter den Kontakten, Messbereiche |
| [HELM](details/helm.md) | Aufbau des Steuerstands, eigene Aufteilung, Feldnamen |
| [Kamerasicht](details/kamerasicht.md) | welche Kamera, Kosten, Overlay, Tasten |
| [Steuerung mit der Maus](details/steuerung.md) | Einrichtung, Verhalten, Datenaustausch, ohne Terminal-Platz |
| [Werteliste](details/werteliste.md) | Zeilen aus dem Dropdown, Anzeige nach Typ |
| [Anzeigen](details/anzeigen.md) | Drehung mit Nullwinkel und eigenen Symbolen, Balken, Text, Lampe, Beispiele Krängung und Ruder |
| [Aufgaben](details/aufgaben.md) | Knöpfe, Farben, Einrichtung im Fenster mit dem Live-Status |
| [Aufgaben: Auswahl von einem anderen Terminal](details/aufgaben-auswahl-anderes-terminal.md) | Aufgabenliste auf einem Bildschirm, Karte auf einem anderen |
| [Tower](details/tower.md) | Flüge planen und nacheinander starten, Cooldown, Texte, Einrichtung, Fehlersuche |
| [Tower: Startbahn-Raster und Warteschlange](details/tower-startbahnen.md) | Flughäfen als Raster ihrer Bahnen, Klick gibt die Bahn an die Warteschlange im anderen Fenster |
| [Tower: Zielflughafen übergeben](details/tower-zielflughafen.md) | Ziel als beliebiger Actor, auch von einem anderen Bildschirm |
| [Flugzeugliste](details/flugzeugliste.md) | aktive Flugzeuge, Statusdaten, Einrichtung, Kamera des gewählten Flugzeugs |
| [Nur bestimmte Actors](details/nur-diese-actors.md) | *Only These Actors*: Wirkung je Inhalt, Klassen oder Namen, Fehlersuche |
| [Datenaustausch](details/datenaustausch.md) | Actors zwischen Bildschirmen geben und nehmen: Kanäle jedes Inhalts, `ExchangeInputs`, eigene Blueprint-Bildschirme |
| [Eigene Bilder](details/eigene-bilder.md) | Symbole durch eigene Texturen ersetzen |
| [Setup im ShipTest](../terminal/details/setup-shiptest.md) | HELM und Live-Status am Bildschirm der Brücke |
