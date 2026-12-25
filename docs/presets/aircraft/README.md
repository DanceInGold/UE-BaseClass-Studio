# ✈️ Flugzeug

> Flugzeug, das sichtbar von einem Flughafen zum anderen fliegt: Start, Steigflug, Reiseflug, Anflug, Landung.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `aircraft` | Actor | `Aircraft` | `Aircraft` | 🟡 | – |

🟡 Der Flug läuft auf dem Server, Clients sehen die replizierte Position. Phase und Flugplan werden nicht repliziert.

## Was es macht

- **Etappen frei definieren:** Standard ist Startlauf, Anfangssteigflug, Steigflug, Reiseflug, Sinkflug, Endanflug, Ausrollen. Eigene Etappen fügst du an jeder Stelle ein.
- **Pro Etappe einstellbar:** Länge, Höhe am Ende, Glättung der Flugbahn, Kurven-Pin für einen Bogen, Lenkung (Länge 0 = senkrecht) (*Geradeaus*, *Zum Ziel*, *Bahnachse*), Boden ja/nein.
- **Tempo-Punkte:** frei auf der Strecke gesetzt, unabhängig von den Etappengrenzen.
- **Treu zum Graphen:** Das Flugzeug fliegt die Flugbahn aus den Höhenpunkten ab, die Nase zeigt entlang der Bahn, auch senkrecht. Wie rund die Bahn an jedem Punkt biegt, stellst du pro Etappe ein.
- **Flugprofil als Graph:** alles in der App einstellen, die Werte werden die Standardwerte von `FlightStages` und `FlightSpeeds`.
- **Gerade aufsetzen:** liest vor dem Anflug die Ziellandebahn neu ein und lenkt auf die verlängerte Bahnachse ein. Zu weit daneben: Durchstarten.
- **Ziel generisch:** Der Zielflughafen ist ein beliebiger Actor. Mit [Flughafen](../airport/README.md)-Component landet es auf einer Bahn, sonst am Actor.
- **Warenimport und -export:** startet auf Wunsch in der Luft oder fliegt weg, ohne zu landen.
- **Abstürzen:** Ist eine kritische Zone der [Lebenspunkte](../health/README.md) zerstört, geht die Flugbahn aus und es fällt mit seinem Schwung herunter ([mehr](details/absturz.md)).
- **Drei Wege zu starten:** [Tower-Terminal](../terminal_content/details/tower.md), Blueprint (`FlyFromTo`, `StartFlight`) oder *Route* im Details-Panel mit `bStartOnBeginPlay`.

## So funktioniert es

```mermaid
flowchart LR
    subgraph vor[vor dem Reiseflug: ab Start gezählt]
        S[Takeoff<br/>Boden] --> I[InitialClimb<br/>Geradeaus] --> C[Climb<br/>Zum Ziel]
    end
    R[Cruise<br/>Rest der Strecke]
    subgraph nach[nach dem Reiseflug: bis zum Ziel gezählt]
        D[Descent<br/>Zum Ziel] --> F[FinalApproach<br/>Bahnachse] --> O[Rollout<br/>Boden]
    end
    C --> R --> D
```

Etappen vor dem Reiseflug laufen ab dem Start, Etappen danach liegen fest vor dem Ziel. Der Reiseflug füllt die Strecke dazwischen. Details in [Flugprofil](details/flugprofil.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((✈️ Flugzeug))
    ap[🛬 Flughafen] -- Landebahnen --> me
    tw[🪟 Terminal-Inhalt<br/>Tower] -- "spawnt,<br/>Flugplan" --> me
    me -- Statusdaten --> li[🪟 Terminal-Inhalt<br/>Flugzeugliste]
    me -- "Phase, Landebahn" --> fx[✨ Effekt-Komponente]
    hp[❤️ Lebenspunkte] -- "bDead: Absturz" --> me
    me -. "Speed, Altitude, Phase" .-> any[Werteliste, Anzeigen]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class ap,tw,li,fx,hp partner
    class any optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🛬 Flughafen](../airport/README.md) | Start- und Zielbahnen über `IBcsAirport` am Actor. Meldet dort seinen Start: Cooldown beginnt, die Bahn ist nicht mehr gewählt | `StartAirport`, `DestinationAirport` |
| [🪟 Terminal-Inhalt](../terminal_content/README.md) *Tower* | spawnt das Flugzeug auf der Startbahn und übergibt den Flugplan über `IBcsAircraft` | `AircraftClass` im Tower |
| [🪟 Terminal-Inhalt](../terminal_content/README.md) [*Flugzeugliste*](../terminal_content/details/flugzeugliste.md) | listet jedes aktive Flugzeug und liest seine Statusdaten über `IBcsAircraft` | `AircraftName` |
| [✨ Effekt-Komponente](../effect/README.md) | Flugphase und Bahn lösen Effekte und Klappen am Flughafen aus | nichts am Flugzeug, `Triggers` an der Komponente |
| [❤️ Lebenspunkte](../health/README.md) | Component am Flugzeug. Meldet es `bDead`, stürzt das Flugzeug ab | `bCritical` an der Zone, `DestroyOwnerAfter` auf −1 lassen |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Flugzeug: Flugphasen** `ac_core` | ✓ | Graph *Flugprofil* in der App, `FlightRoot`, Schalter, `FlightStages`, `FlightSpeeds`, *Turn*, *Vertical*, *Landing*, *Route*, `GetCurrentStageName`, Event `OnFlightStageChanged`, `StartFlight`, `FlyFromTo`, `StartConfiguredFlight`, `AbortFlight`, `GetFlightPhase`, `GetFlightStatus`, `AircraftName`, `FlightNumber`, `PickRunway`, Events `OnFlightPhaseChanged`, `OnFlightFinished`, Ausgaben `Speed`, `Altitude`, `Phase`. Mit einem [Weltsystem](../world/README.md) wandern gemerkte Orte am Weltrand mit (`IBcsWorldShift`) |
| **Flugzeug: Absturz** `ac_crash` | ✓ | `bCrashOnDeath`, Kategorie *Crash*, `ImpactEffects`, `WaterImpactEffects`, `StartCrash`, Events `OnCrashStarted`, `OnCrashImpact`, Ausgabe `bCrashing`, Phasen `Crashing` und `Crashed` |
| **Flugzeug: Debug und Konsolenbefehle** `ac_debug` | ✓ | Phase, Steuerpunkt und Anflug im Viewport, Zustand oben links im Viewport (`bPrintStateOnScreen`), `LogAircraft()`, `GetFlightStateText()`, Befehle unten, CVar `bcs.Aircraft.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Name auf Bildschirmen, z. B. *Cargo* | `AircraftName` (leer), die Flugnummer hängt die Liste an | *Aircraft* |
| direkt zum Ziel-Actor statt auf die Bahn | `bAlignToRunway` aus | *Aircraft › Switches* |
| anders ausgerichtet starten | `StartHeading`: entlang der Bahn (Standard), zum Ziel oder waagrechte Richtung der Socket-Achse X, −X, Y, −Y. Nur der Kurs beim Spawn, die Neigung kommt vom Graphen | App oder *Aircraft › Switches* |
| waagrecht bleiben statt die Nase entlang der Flugbahn (Helikopter) | `bPitchWithFlightPath` aus | App oder *Aircraft › Switches* |
| in der Luft starten (Warenimport) | `bNeedsStartAirport` aus | *Aircraft › Switches* |
| wegfliegen ohne Landung (Warenexport) | `bNeedsDestination` aus, `ExitDistance` (2000000 cm) | *Aircraft › Switches*, *› Route* |
| Etappen, Höhen und Tempo auf einen Blick | Graph *Flugprofil* in der App, Schritt *Funktionen* | App |
| Etappe einfügen, löschen, verschieben | **+** im Graphen oder in der Tabelle, ✕, ↑ ↓ | App |
| Länge und Höhe einer Etappe | Pin bzw. Punkt ziehen oder Zahl eintippen | App, Feintuning in `FlightStages` *Aircraft › Profile* |
| Flugbahn an einem Punkt runder oder kantiger | Spalte *Glättung* (100 %, 0 % = Knick im Punkt) | App, `Smoothness` in `FlightStages` |
| ganze Etappe als Bogen statt gerade | [Kurven-Pin](details/flugprofil.md#kurven-pin): Doppelklick in die Höhe, rote Raute ziehen | App, `bCurve`, `CurveAt`, `CurveHeight` in `FlightStages` |
| wann welches Tempo erreicht ist | grüne Tempo-Punkte frei ziehen, ins Tempo-Feld klicken für einen neuen | App, Feintuning in `FlightSpeeds` *Aircraft › Profile* |
| Etappe fliegt geradeaus, zum Ziel oder auf die Bahn | Spalte *Lenkung* | App |
| höher oder schneller reisen | Etappe *Cruise*: Höhe (120000 cm über der höheren Bahn), Tempo-Punkte am Ende von *Climb* und *Cruise* (15000 cm/s) | App |
| engere Kurven | `TurnRate` (20 °/s, 0 = sofort), Schräglage `MaxBankAngle` (30°) | *Aircraft › Turn* |
| Kurven weicher einleiten | `TurnAcceleration` (8 °/s², 0 = sofort) | *Aircraft › Turn* |
| senkrecht landen (Helikopterplatz als Ziel) | `VerticalHeight` (3000 cm), `VerticalRate` (500 cm/s), `VerticalAcceleration` (200 cm/s²) | *Aircraft › Vertical* |
| Flugzeug steht zu tief auf der Bahn | `GroundOffset` (0 cm) | *Aircraft › Landing* |
| Durchstarten | `TouchdownTolerance` (3000 cm), `MaxGoArounds` (2) | *Aircraft › Landing* |
| nach kritischem Treffer weiterfliegen | `bCrashOnDeath` aus (an) | App oder *Aircraft › Crash* |
| Absturz: Fall, Drehung, Wasser, Wrack, Effekte | siehe [Absturz](details/absturz.md#einstellungen) | *Aircraft › Crash* |
| ohne Tower testen | `StartAirport`, `DestinationAirport`, `bStartOnBeginPlay` an | *Aircraft › Route* |
| nach der Landung stehen lassen | `bDestroyWhenDone` aus | *Aircraft › Route* |
| Zustand (*Aircraft › State*) live im Viewport sehen | `bPrintStateOnScreen` an (aus) oder `bcs.Aircraft.Screen 1` | App oder *Debug* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Aircraft.List [Filter]` | Flugnummer, Phase, Geschwindigkeit, Höhe, Profilposition, Länge des Reiseflugs, Schalter, Start, Ziel, Steuerpunkt |
| `bcs.Aircraft.Fly <Ziel\|none> [Filter]` | startet von `StartAirport` zum ersten Actor mit dem Text im Namen, `none` = ohne Ziel |
| `bcs.Aircraft.Abort [Filter]` | hält das Flugzeug an |
| `bcs.Aircraft.Crash [Filter]` | lässt es sofort abstürzen, auch ohne Schaden |
| `bcs.Aircraft.Debug 1` | Etappe, Phase und Werte über dem Flugzeug, gelbe Linie zum Steuerpunkt, oranger Beginn des Endanflugs, Bahnachse cyan |
| `bcs.Aircraft.Screen <0\|1> [Filter]` | schreibt die Werte aus *Aircraft › State* laufend oben links in den Viewport: Etappe (*Stage*, Nummer und Name aus dem Profil), Phase (*Phase*, grober Flugzustand), Tempo, Steigrate, Höhe, Flugplan, Landebahn, Durchstarts |

Pro Instanz `bDrawDebug` und `bPrintStateOnScreen`, aus Blueprints `LogAircraft()` und `GetFlightStateText()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Flugprofil im Graphen](details/flugprofil.md) | Etappen, Tempo-Punkte, wie das Flugzeug den Kurven folgt, Standardwerte übernehmen |
| [Flugphasen im Detail](details/flugphasen.md) | wann welche Phase beginnt, Durchstarten, Flugplan aus Blueprints, Fehlersuche |
| [Absturz](details/absturz.md) | mit Lebenspunkten verbinden, Einstellungen, Fehlersuche |
| [Basen und Landebahnen einrichten](../airport/details/einrichtung.md) | Sockets, Namen, Achse |
| [Tower-Terminal](../terminal_content/details/tower.md) | Flüge planen und nacheinander starten |
| [Flugzeugliste](../terminal_content/details/flugzeugliste.md) | aktive Flugzeuge und ihre Statusdaten am Terminal |

<details>
<summary>💡 Ideen für später</summary>

- Warteschleife, wenn die Zielbahn belegt ist
- Phase und Flugplan replizieren

</details>
