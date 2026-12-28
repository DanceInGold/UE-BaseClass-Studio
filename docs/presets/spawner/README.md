# 🎯 Spawner für Actors

> Lässt Schiffe oder andere Actors erscheinen: welche, wie viele und in welcher Entfernung. Mit dem Weltsystem nie an Land oder am Strand.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `spawner` | Actor | `SpawnerActor` | `Spawner` | 🟡 | – |

🟡 Spawnt auf dem Server rund um das Schiff des ersten Spielers. Die gespawnten Klassen müssen selbst replizieren.

## Was es macht

- **Auslöser:** Gebiet oder [Spawnzone](../world/details/zonen-mit-typ.md#spawnen) der Weltkarte betreten, Spielstart, eigenes Event oder Konsole.
- **Menge:** zwischen `MinCount` und `MaxCount` gleichzeitig. Sind es zu wenige, kommen nach einer Pause neue.
- **Schwierigkeit:** eine Spawnzone mit Stufe 1 bis 5 ändert Menge, Klassen und Verhalten ([mehr](details/einrichten.md#schwierigkeit)).
- **Ort:** zwischen Mindest- und Höchstentfernung, mit Abstand zur Küste passend zur Größe des Schiffs.
- **Aufräumen:** entfernt, was zu weit weg ist, und den Rest nach dem Verlassen der Zone.
- **Wofür:** gegnerische Schiffe, Handelsschiffe, Patrouillen vor einem Hafen. Mehrere Spawner im Level sind erlaubt.

## So funktioniert es

```mermaid
flowchart LR
    Z["Zone betreten<br/>sp_zone"] --> A{Zu wenige<br/>am Leben?}
    E["StartSpawning<br/>Spielstart"] --> A
    A -- ja --> P["Zufälliger Ort<br/>Min bis Max"]
    P --> S{"Freies Wasser?<br/>sp_sea"}
    S -- "nein" --> P
    S -- "Karte lädt noch" --> S
    S -- ja --> N[Actor erscheint<br/>OnActorSpawned]
    N --> A
    L["Zone verlassen,<br/>zu weit weg"] --> R["entfernen<br/>sp_remove"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class Z,E,A,P,S,N,L,R s
```

Pro Schritt erscheint höchstens ein Actor. Findet der Spawner keinen Ort, sucht er beim nächsten Schritt weiter.

## Kompatible Presets

```mermaid
flowchart LR
    me((🎯 Spawner))
    wo[🌍 Weltsystem] -- "Zonen, freies Wasser, Schiff" --> me
    hp[❤️ Lebenspunkte] -- "bDead: zählt als verloren" --> me
    me -- "erzeugt" --> own[🚢 dein Schiff<br/>mit 🧠 Schiffs-KI]
    me -. "Lebende, aktiv" .-> val[🪟 Terminal-Inhalt<br/>Werteliste]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class wo,hp,own partner
    class val optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🌍 Weltsystem](../world/README.md) | Zonen, Land, Packeis, Weltrand, Schiff des Spielers | nichts, eines im Level reicht. **Ohne** Weltsystem keine Zonen und keine Prüfung auf Land |
| [❤️ Lebenspunkte](../health/README.md) | ein zerstörtes Schiff zählt nicht mehr, auch wenn das Wrack noch da ist | nichts, sonst `DeadValue` |
| [🧠 KI für Schiffe](../ship_ai/README.md) | fährt die gespawnten Schiffe: patrouillieren, annähern, fliehen | am Schiff selbst, der Startort ist die Mitte seiner Patrouille |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Klassen, Anzahl und Entfernung** `sp_core` | ✓ | `StartSpawning`, `StopSpawning`, `SpawnNow`, `ClearSpawned`, `IsSpawning`, `GetSpawnedActors`, Events `OnActorSpawned`, `OnAllGone`, Ausgaben `AliveCount`, `WaitingCount`, `bSpawning` |
| **Sichere Orte auf See** `sp_sea` | ✓ | Abstand zur Küste, freier Weg, wartet auf die Karte |
| **Auslöser Zone** `sp_zone` | ✓ | nach Inhalt, Seite oder einzelnen Zonen, Schwierigkeit, `FindZoneAt`, Ausgabe `SpawnZone` |
| **Aufräumen** `sp_remove` | ✓ | nach Entfernung und nach dem Stopp, auch Wracks |
| **Debug und Konsolenbefehle** `sp_debug` | ✓ | `LogSpawner()`, Befehle unten, CVar `bcs.Spawner.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| festlegen, was erscheint | `SpawnClasses`: `ActorClass`, `Weight` (1), `Radius` (0 = wird gemessen) | *Spawner* |
| viele kleine und selten ein großes Schiff | zwei Einträge, z. B. `Weight` 5 und 1 | *Spawner* |
| mehr oder weniger gleichzeitig | `MinCount` (2), `MaxCount` (4) | *Spawner › Amount* |
| Verluste nicht ersetzen | `bRefill` aus | *Spawner › Amount* |
| schneller oder langsamer Nachschub | `RefillPause` (60 s) | *Spawner › Amount* |
| insgesamt begrenzen | `MaxTotal` (0 = unbegrenzt) | *Spawner › Amount* |
| näher oder weiter weg | `MinDistance` (300.000 cm = 3 km), `MaxDistance` (800.000 cm = 8 km) | *Spawner › Place* |
| mehr Abstand untereinander | `Spacing` (50.000 cm = 500 m) | *Spawner › Place* |
| rund um einen festen Ort statt um das Schiff | `SpawnAround` auf *Spawner* | *Spawner › Place* |
| dass sie auf das Schiff zufahren | `Facing` (*Random*) auf *Towards the center* | *Spawner › Place* |
| mehr Abstand zur Küste | `ShoreDistance` (50.000 cm = 500 m, dazu die Größe des Schiffs) | *Spawner › Sea* |
| auch hinter Inseln | `bNeedFreeWay` (an) aus | *Spawner › Sea* |
| andere Seiten | `ZoneSides` (*Enemy*), leer = alle | *Spawner › Zone* |
| etwas anderes als Schiffe, z. B. Beute | `ZoneContent` (`ships`) auf den Inhalt der Spawnzone | *Spawner › Zone* |
| nur bestimmte Zonen | `ZoneIds` (leer = alle), die Id zeigt die App | *Spawner › Zone* |
| auch außerhalb der Zone | `bOnlyInsideZone` (an) aus | *Spawner › Zone* |
| Menge je Schwierigkeit | `LevelAmounts` (0.5, 1, 1.5, 2, 3) | *Spawner › Difficulty* |
| Verhalten je Schwierigkeit | `LevelProfiles` (*Timid*, *Cautious*, –, *Attacker*, *Attacker*) | *Spawner › Difficulty* |
| starke Schiffe erst in schweren Zonen | `MinLevel` (1), `MaxLevel` (5) am Eintrag in `SpawnClasses` | *Spawner* |
| ganz ohne Zone | `bSpawnAtStart` (aus) an oder `StartSpawning` | *Spawner* |
| später aufräumen | `RemoveDistance` (3.000.000 cm = 30 km), `RemoveDelay` (30 s), `KeepDistance` (300.000 cm = 3 km) | *Spawner › Remove* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Spawner.List [Filter]` | Zustand, Inhalt, Schwierigkeit, Zone, Lebende mit Entfernung und warum Orte abgelehnt wurden |
| `bcs.Spawner.Spawn [Anzahl] [Filter]` | sofort so viele, auch ohne Zone und über `MaxCount` hinaus |
| `bcs.Spawner.Start [Filter]`, `bcs.Spawner.Stop [Filter]` | ein- und ausschalten |
| `bcs.Spawner.Clear [Filter]` | alles Gespawnte entfernen |
| `bcs.Spawner.Debug 1` | Kreise für Mindest- und Höchstentfernung (grün = aktiv), rote Linie über jedem Actor, gelb: Karte lädt noch |

Pro Instanz `bDrawDebug`, aus Blueprints `LogSpawner()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Einrichten und testen](details/einrichten.md) | vom Preset zum ersten Schiff, Prüfliste, Fehlersuche |
| [Eigene Logik anschließen](details/eigene-logik.md) | Gegnern Befehle geben, freie Wege prüfen |
| [Zonen](../world/details/zonen.md) | Zonen in der App anlegen |
