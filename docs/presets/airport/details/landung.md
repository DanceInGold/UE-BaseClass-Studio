# 🛬 Flughafen · Auslöser bei Landung

← [Flughafen](../README.md)

Baustein **Auslöser bei Landung** `ap_landing`. In Klassen, die du schon hast, einmal in der App unter *Funktionen* anklicken.

## Was passiert

```mermaid
flowchart LR
    F[✈️ Flugzeug steht<br/>nach der Landung] -- "IBcsAirport" --> A[🛬 Flughafen]
    A --> E([Event<br/>OnAircraftLanded])
    A --> L["LandingActions<br/>von oben nach unten"]
    L --> C["Funktion am Ziel,<br/>z. B. HealthComponent.RepairAll"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class F,E,L,C s
    class A go
```

Gilt an jedem Flughafen, egal ob `bMainBase` an oder aus ist. Flugzeuge aus dem Preset [Flugzeug](../../aircraft/README.md) melden ihre Landung selbst.

## Einrichten

1. Am `AirportComponent` unter *Airport › Landing* einen Eintrag in `LandingActions` anlegen.
2. In `Function` aus der Liste wählen, was passieren soll.
3. In `Target` wählen, wo die Funktion aufgerufen wird.

| Feld | Standard | Bedeutung |
|---|---|---|
| `Function` | leer | Funktion einer erzeugten Klasse, `Klasse.Funktion`. Hat das Ziel mehrere Komponenten dieser Klasse, gilt sie für alle |
| `OwnEvent` | leer | statt `Function`: Name eines eigenen Events im Blueprint des Ziels |
| `Inputs` | leer | Eingaben der Reihe nach, mit Komma getrennt, z. B. `Hull, 50, 0`. Eine Actor-Eingabe bekommt von selbst das Flugzeug |
| `Target` | *Own actor* | wo aufgerufen wird, siehe unten |
| `OnlyAircraft` | leer | nur wenn ein Flugzeug dieser Klasse landet |
| `Delay` | 0 s | so lange nach der Landung |

| `Target` | Ziel |
|---|---|
| *Own actor (with this airport)* | nur der Actor, in dem dieses `AirportComponent` sitzt, und seine Komponenten |
| *Ship of the player* | dein Schiff und seine Komponenten |
| *The aircraft* | das gelandete Flugzeug |
| *One actor* | ein Actor im Level, `Actor` |
| *All actors with a tag* | jeder Actor mit `ActorTag`, geht auch aus einem Blueprint heraus |

## Beispiele

| Bei der Landung … | `Function` | `Inputs` | `Target` |
|---|---|---|---|
| mein Schiff reparieren (Baustein `h_repair`) | `HealthComponent.RepairAll` | – | *Ship of the player* |
| meine Türme nachladen | `TurretComponent.Reload` | – | *Ship of the player* |
| zwei Gegner erscheinen lassen | `SpawnerActor.SpawnNow` | `2` | *All actors with a tag* |
| Effekt am Flughafen auslösen | `EffectComponent.TriggerGroup` | Name der Gruppe | *Own actor* |

Die Namen richten sich nach deinen Klassen. Effekte an einer Landebahn gehen auch ohne Eintrag, mit dem [Auslöser *Landed*](../../effect/details/ausloeser.md) der Effekt-Komponente.

## Prüfen

| Befehl | Erwartet |
|---|---|
| `bcs.Airport.Landings` | pro Eintrag *ok* oder *NOTHING TO CALL*, dazu Zahl der Landungen |
| `bcs.Airport.Land` | tut sofort alles, was eine Landung tut, ohne Flugzeug |
| `bcs.Airport.Fly` | ein Helikopter fliegt wirklich zur Hauptbasis und landet dort |

## Wenn etwas nicht klappt

| Log | Abhilfe |
|---|---|
| *the target has no such function* | falsches `Target`, oder die Klasse sitzt nicht an diesem Actor |
| *input … is missing* | Wert in `Inputs` ergänzen |
| *no target found* | `Actor` ist leer, kein Actor hat den Tag, oder es gibt gerade kein Schiff |
| keine Zeile *landing of …* | Flugzeug landete woanders, oder seine Klasse ist noch auf dem alten Stand: neu schreiben und bauen |
