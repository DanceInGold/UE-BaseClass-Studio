# Flugphasen im Detail

[← Flugzeug](../README.md)

## Wann welche Phase beginnt

| Phase | Ziel der Phase | Wechsel, wenn … |
|---|---|---|
| `Takeoff` | auf der Bahn gleichmäßig beschleunigen | `TakeoffRoll` gefahren, `TakeoffSpeed` erreicht |
| `InitialClimb` | geradeaus im Kurs beim Abheben auf `InitialClimbHeight`, Tempo bis `ClimbSpeed` | `InitialClimbDistance` geflogen |
| `Climb` | auf `CruiseAltitude` steigen, Richtung Ziel drehen, Tempo bis `CruiseSpeed` | `ClimbDistance` geflogen, bei kurzer Strecke gleich `Approach` |
| `Cruise` | `CruiseSpeed` auf Reiseflughöhe | `DescentDistance` vor dem Beginn des Endanflugs |
| `Approach` | Sinkflug auf `FinalApproachHeight`, Tempo bis `ApproachSpeed` | Beginn des Endanflugs erreicht |
| `Landing` | auf der Bahnachse sinken, Tempo bis `LandingSpeed` | Bahnanfang erreicht |
| `Rollout` | geradeaus gleichmäßig bremsen | `RolloutDistance` gefahren, steht |
| `Landed` / `Departed` | fertig, `OnFlightFinished` | nach `DestroyDelay` weg, wenn `bDestroyWhenDone` |

Steig- und Sinkrate begrenzen `ClimbRate` und `DescentRate`, Tempowechsel in der Luft `AirAcceleration` (*Aircraft › Limits*).

```mermaid
flowchart LR
    C[Reiseflughöhe] -- DescentDistance --> F((Beginn Endanflug<br/>FinalApproachHeight))
    F -- FinalApproachDistance --> R[Bahnanfang<br/>= Socket]
    R -- RolloutDistance --> E[steht]
```

**Vor dem Anflug** liest das Flugzeug den Socket der Zielbahn neu ein. Hat sich die Basis verändert, fliegt es die neue Lage an.

**Durchstarten:** Liegt das Flugzeug am Bahnanfang mehr als `TouchdownTolerance` neben der Mitte, fliegt es zurück zum Beginn des Endanflugs. Nach `MaxGoArounds` landet es trotzdem.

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
| kreist vor der Bahn | `FinalApproachDistance` größer oder `TurnRate` höher: Der Endanflug muss länger sein als der Wenderadius (`ApproachSpeed` / `TurnRate`) |
| erreicht Höhe oder Tempo nicht | Etappe im Graphen länger ziehen oder `ClimbRate`, `DescentRate`, `AirAcceleration` erhöhen |
| neigt sich falsch herum in Kurven | `MaxBankAngle` negativ |
