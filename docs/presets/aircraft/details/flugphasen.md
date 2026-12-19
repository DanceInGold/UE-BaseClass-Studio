# Flugphasen im Detail

[← Flugzeug](../README.md)

## Wann welche Phase beginnt

| Phase | Ziel der Phase | Wechsel, wenn … |
|---|---|---|
| `Takeoff` | auf der Startbahn beschleunigen (`Acceleration`) | `TakeoffSpeed` erreicht |
| `Climb` | mit `ClimbRate` steigen, bis `InitialClimbHeight` geradeaus, dann Richtung Ziel | Reiseflughöhe erreicht |
| `Cruise` | `CruiseSpeed` auf Reiseflughöhe Richtung Beginn des Endanflugs | Abstand reicht gerade für den Sinkflug mit `DescentAngle` |
| `Approach` | sinken auf den Beginn des Endanflugs, `ApproachSpeed` | dort angekommen (Wenderadius) |
| `Landing` | auf der Bahnachse mit `GlideSlope` sinken, `LandingSpeed` | Bahnanfang erreicht |
| `Rollout` | geradeaus bremsen (`BrakeDeceleration`) | steht |
| `Landed` / `Departed` | fertig, `OnFlightFinished` | nach `DestroyDelay` weg, wenn `bDestroyWhenDone` |

```mermaid
flowchart LR
    C[Reiseflughöhe] -- DescentAngle --> F((Beginn<br/>Endanflug))
    F -- "GlideSlope,<br/>FinalApproachDistance" --> R[Bahnanfang<br/>= Socket]
    R -- Rollout --> E[steht]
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
| neigt sich falsch herum in Kurven | `MaxBankAngle` negativ |
