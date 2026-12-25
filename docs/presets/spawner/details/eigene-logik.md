# 🎯 Spawner · Eigene Logik anschließen

← [Spawner für Actors](../README.md) · [Alle Presets](../../README.md)

Der Spawner kümmert sich nur um das Erscheinen und Aufräumen. Was ein Schiff danach tut, steckt in seiner eigenen Klasse oder seinem AI Controller. Für Schiffe gibt es das fertig: [KI für Schiffe](../../ship_ai/README.md).

```mermaid
flowchart LR
    S[🎯 Spawner] -- "1 erzeugt" --> A[🚢 Schiff]
    S -- "2 SpawnDefaultController" --> C[🧠 AI Controller<br/>aus AIControllerClass]
    S -- "3 OnActorSpawned" --> B[dein Blueprint<br/>gibt Befehle]
    A -- "GetOwner" --> S
    C -- "CheckSeaWay<br/>CheckSeaPlace" --> W[🌍 Weltsystem]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class S,A,C,B,W s
```

| Ich will … | So geht's |
|---|---|
| jedem neuen Schiff ein Ziel geben | in `BP_Spawner` **Assign On Actor Spawned**, `Actor` auf die eigene Klasse casten |
| vom Schiff aus zum Spawner | `GetOwner`, auf `SpawnerActor` casten. Von dort `GetSpawnedActors` für die anderen der Gruppe |
| einen AI Controller | `AIControllerClass` am Pawn setzen, `Auto Possess AI` ist egal |
| wissen, wann alle besiegt sind | **Assign On All Gone**. Kommt nicht, wenn der Spawner selbst aufräumt |
| selbst bestimmen, wann es losgeht | `StartSpawning`, `StopSpawning`, oder `SpawnNow` für eine feste Zahl |

## Freies Wasser prüfen

Beide Funktionen gehören zum [Weltsystem](../../world/README.md) und gelten für jedes Schiff, nicht nur für das eigene.

| Funktion | Frage | Standard |
|---|---|---|
| `CheckSeaPlace(Ort, ShoreDistance)` | Hat ein Schiff dort Platz? | 50.000 cm zur Küste |
| `CheckSeaWay(Von, Nach, Clearance)` | Ist der gerade Weg frei? | 10.000 cm auf beiden Seiten |

| Antwort | Bedeutung |
|---|---|
| `Free` | freies Wasser |
| `Blocked` | Land, zu nah an der Küste, Packeis oder Weltrand |
| `Loading` | Karte lädt dort noch. Gleich noch einmal fragen, spätestens nach einer Sekunde |

**Grenze:** Die Karte kennt noch keine Wassertiefen. Bis dahin zählt der Abstand zur Küste.
