# Flugphasen im Detail

[← Flugzeug](../README.md)

## Wann welche Phase beginnt

Die Phase ergibt sich aus der Etappe, in der das Flugzeug gerade ist (`GetCurrentStageName`).

| Phase | Etappe |
|---|---|
| `Takeoff` | Boden-Etappen am Anfang |
| `Climb` | Etappen in der Luft vor dem Reiseflug |
| `Cruise` | der Reiseflug |
| `Approach` | Etappen nach dem Reiseflug bis zur ersten mit *Bahnachse* |
| `Landing` | ab der ersten Etappe mit *Bahnachse* bis zum Aufsetzen |
| `Rollout` | Boden-Etappen am Ende |
| `Landed` / `Departed` | fertig, `OnFlightFinished`, nach `DestroyDelay` weg, wenn `bDestroyWhenDone` |

Steig- und Sinkrate begrenzen `ClimbRate` und `DescentRate`, Tempowechsel in der Luft `AirAcceleration` (*Aircraft › Limits*).

```mermaid
flowchart LR
    C[Reiseflug] -- "Etappen mit<br/>Zum Ziel" --> F((Anflugpunkt))
    F -- "Etappen mit<br/>Bahnachse" --> R[Bahnanfang<br/>= Socket]
    R -- Boden-Etappen --> E[fertig]
```

**Vor dem Anflug** liest das Flugzeug den Socket der Zielbahn neu ein. Hat sich die Basis verändert, fliegt es die neue Lage an.

**Durchstarten:** Liegt das Flugzeug am Bahnanfang mehr als `TouchdownTolerance` neben der Mitte, fliegt es zurück zum Anflugpunkt und beginnt die *Bahnachse*-Etappen neu. Nach `MaxGoArounds` landet es trotzdem.

## Flug aus Blueprints starten

| Funktion | Wann |
|---|---|
| `FlyFromTo(FromAirport, FromRunway, ToAirport, ToRunway)` | einfachster Weg. Runway `None` = erste Bahn am Start, beste am Ziel. `FromAirport` leer = Start in der Luft |
| `StartConfiguredFlight()` | nimmt die Werte unter *Route* |
| `StartFlight(Plan)` | mit fertigem `FBcsFlightPlan`, z. B. vom Tower |
| `AbortFlight()` | anhalten |

`StartFlight` gibt `false` zurück, wenn der Plan nicht zu den Schaltern passt. Der Grund steht als Warnung im Log.

## Fehlersuche

| Problem | Prüfen |
|---|---|
| Flugzeug bewegt sich nicht | `bcs.Aircraft.List`: Phase `idle`? Dann wurde nichts gestartet oder `StartFlight` lehnte ab (Warnung im Log) |
| Mesh bleibt stehen, Werte ändern sich | Mesh liegt nicht unter `FlightRoot` |
| fliegt seitwärts | Mesh im Blueprint so drehen, dass die Nase entlang X zeigt |
| setzt quer auf | `RunwayAxis` am Flughafen prüfen, `bcs.Airport.Debug 1` |
| kreist vor der Bahn | *Bahnachse*-Etappe länger ziehen oder `TurnRate` höher: Sie muss länger sein als der Wenderadius (Tempo / `TurnRate`) |
| erreicht Höhe oder Tempo nicht | Etappe im Graphen länger ziehen oder `ClimbRate`, `DescentRate`, `AirAcceleration` erhöhen |
| neigt sich falsch herum in Kurven | `MaxBankAngle` negativ |
