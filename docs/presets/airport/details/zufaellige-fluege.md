# 🛬 Flughafen · Zufällige Flüge

← [Flughafen](../README.md)

Baustein **Zufällige Flüge zur Hauptbasis** `ap_flights`. In Klassen, die du schon hast, einmal in der App unter *Funktionen* anklicken.

## Was passiert

```mermaid
flowchart LR
    S{"Schiff zwischen<br/>Min und Max?"} -- nein --> N[keine Starts]
    S -- "ja, beim ersten Mal<br/>nach 10 s" --> A["zufällige Anzahl<br/>1 bis 1"]
    A --> B["freie Bahn der<br/>Nebenbasis"]
    B --> F[🚁 fliegt zur nächsten<br/>Hauptbasis und landet]
    F --> P["zufällige Pause<br/>60 bis 180 s"] --> S

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class S,N,P,A,B s
    class F go
```

## Einrichten

1. An der **Hauptbasis** muss am `AirportComponent` `bMainBase` an sein.
2. An der **Nebenbasis** bleibt `bMainBase` aus. Dort unter *Airport › Random Flights* `FlightClass` auf den Blueprint des Helikopters setzen, zum Beispiel denselben wie im Tower.
3. Entfernungen, Pause und Anzahl nach Geschmack.

## Einstellungen

| Einstellung | Standard | Wirkung |
|---|---|---|
| `FlightClass` | leer | was startet, ein Blueprint aus dem Preset [Flugzeug](../../aircraft/README.md). Leer = keine Flüge |
| `bRandomFlights` | an | Schalter, auch im Spiel |
| `FlightShipDistanceMin`, `FlightShipDistanceMax` | 0 cm, 1000000 cm (10 km) | nur wenn das Schiff zwischen beiden ist, starten Flüge. Gemessen ab der Landebahn. Was schon fliegt, fliegt weiter |
| `FirstFlightDelay` | 10 s | so lange, nachdem das Schiff zum ersten Mal nah genug ist, startet der erste Flug |
| `FlightIntervalMin`, `FlightIntervalMax` | 60 s, 180 s | Pause bis zum nächsten Start, jedes Mal neu gewürfelt. Sie läuft weiter, wenn das Schiff kurz zu weit weg ist |
| `FlightCountMin`, `FlightCountMax` | 1, 1 | wie viele nacheinander starten |
| `FlightGap` | 8 s | Abstand innerhalb einer Gruppe. Auf derselben Bahn gilt ihr `RunwayCooldown` (30 s) |
| `MaxRandomFlights` | 3 | höchstens so viele zugleich in der Luft, 0 = unbegrenzt |

## Welche Bahn

| Schritt | Regel |
|---|---|
| Start | zufällig unter den Bahnen, die nicht im Cooldown sind |
| Ziel | die nächste Hauptbasis. Senkrechte Plätze fliegen zu senkrechten Plätzen, wenn es dort welche gibt |
| mehrere passen | die, zu der gerade am wenigsten Flugzeuge unterwegs sind |

## Prüfen

| Befehl | Erwartet |
|---|---|
| `bcs.Airport.Fly` | sofort startet an jeder Nebenbasis ein Flug, sonst steht der Grund im Log |
| `bcs.Airport.Flights` | *in range*, nächster Start in … s, Zahl in der Luft. Sonst *NO FLIGHTS* mit dem Grund |
| ohne Befehl, im Output Log | *ship in range at … m, next random flight in … s*, sobald dein Schiff nah genug ist |
| `bcs.Airport.Debug 1` | zwei Kreise um die Nebenbasis, grün, solange dein Schiff dazwischen ist |

Am [Weltrand](../../world/details/umlauf.md) bei 180° fliegt ein Flugzeug nicht über die Naht, sondern den langen Weg. Die Entfernung zum Schiff rechnet richtig.
