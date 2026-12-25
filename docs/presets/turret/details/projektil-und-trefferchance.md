# 🗼 Turmsystem · Projektil und Trefferchance

← [Turmsystem](../README.md)

Baustein `tu_shot`, braucht `tu_fire`. Pro Schuss fliegt ein Mesh, ein Effekt oder beides vom Austrittspunkt zum Kontakt. Ob es trifft, entscheidet **nur eine Wahrscheinlichkeit**, es gibt keine Flugbahn und keine Ballistik.

```mermaid
flowchart LR
    F["Fire"] --> K{"auf Kontakt<br/>ausgerichtet?"}
    K -- nein --> G["fliegt geradeaus<br/>MissFlyOn weit"]
    K -- ja --> W["Würfeln gegen<br/>Trefferchance"]
    W -- Treffer --> T["Mesh folgt dem Kontakt<br/>bis zur Oberfläche"]
    W -- Fehlschuss --> D["Mesh fliegt daneben<br/>vorbei"]
    T --> HE["HitEffect, HitDamage"]
    D --> L["fliegt weiter, landet<br/>MissEffect"]
    HE --> R(["OnShotReport<br/>an Terminal"])
    D --> R

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class F,K,W,G,D,L s
    class T,HE,R go
```

## Einrichten

| # | Schritt | Wo |
|:-:|---|---|
| 1 | Baustein **Projektil und Trefferchance** an (Standard), Klasse neu erzeugen | App |
| 2 | `ProjectileMesh` wählen (leer lassen, wenn nur ein Effekt fliegen soll), bei Bedarf `ProjectileScale`, `ProjectileRotation` (Spitze zeigt nach X) | *Turret › Projectile* |
| 3 | optional `ProjectileTrailEffect`: Blueprint-Actor, folgt dem Projektil und klingt nach der Ankunft `EffectLingerTime` (2 s) aus | *Turret › Projectile* |
| 4 | `HitEffect` und `MissEffect`: `EffectActor` mit Blueprint, siehe [Effekt-Actor anlegen](../../_gemeinsam/effekte.md#effekt-actor-anlegen) | *Turret › Impact* |
| 5 | Kontakt braucht Kollision auf *Visibility*, sonst explodiert der Treffer in der Mitte statt an der Hülle | Kontakt-Actor |
| 6 | `ProjectileClass` von `tu_fire` leer lassen, sonst fliegt zusätzlich ein eigener Actor | *Turret › Fire* |

Ohne `ProjectileMesh` und `ProjectileTrailEffect` ist der Schuss unsichtbar, Treffer, Einschlag und Meldung gibt es trotzdem.

## Leuchtspur: nur ein Effekt

Der Effekt braucht kein Mesh. Er startet am Austrittspunkt, fliegt mit `ProjectileSpeed` zum Kontakt und klingt dort aus.

| Schritt | |
|---|---|
| Blueprint-Actor | nur eine Niagara-Komponente mit Ribbon, *Auto Activate* an, Partikel im **World Space**, sonst zieht das Band nicht nach |
| `ProjectileMesh` | leer |
| `ProjectileTrailEffect` | der Blueprint, `EffectActorLifeSpan` 0 (fliegt bis zur Ankunft), `EffectLingerTime` = Lebenszeit des Bands |
| `ProjectileTrailEvery` | bei jedem wievielten Schuss er erscheint |

| Einstellung (*Turret › Projectile*) | Standard | Wirkung |
|---|---|---|
| `ProjectileTrailEvery` | 1 | Effekt bei jedem Schuss, 2 = jedem zweiten, 5 = jedem fünften |
| `ProjectileMeshEvery` | 1 | dasselbe für das Mesh |

Gezählt wird pro Austrittspunkt, der erste Schuss zeigt ihn. So bekommen bei *abwechselnd* alle Mündungen ihre Spur. **Treffer, Schaden und Meldung zählen bei jedem Schuss**, auch ohne sichtbares Projektil.

Sichtbare Spuren pro Sekunde = `FireRate` ÷ `ProjectileTrailEvery`, z. B. 10/s ÷ 2 = 5/s.

## Trefferchance

| Fall | Regel | Einstellung (Standard) |
|---|---|---|
| Kontakt steht (Tempo ≤ `StationarySpeed`) | feste Chance | `HitChanceStationary` (0,9) |
| Kontakt bewegt sich | `HitChanceMoving` × e^(−`SpeedFalloff` × (Tempo − `StationarySpeed`) / `FalloffSpeed`) | `HitChanceMoving` (0,6), `SpeedFalloff` (1), `FalloffSpeed` (2000 cm/s), `StationarySpeed` (50 cm/s) |
| weitere Schüsse auf **denselben** Kontakt | jeder Schuss schließt `HitChanceGainPerShot` der Lücke zu 100 % | `HitChanceGainPerShot` (0,1), höchstens `MaxHitChance` (0,95) |
| neuer Kontakt oder keiner | Zähler fängt bei 0 an | – |
| Tempo | relativ zum eigenen Schiff, zwei Schiffe nebeneinander „stehen“ | `bRelativeSpeed` (an) |

Alles unter *Turret › Hit Chance*. Werte von 0 bis 1, also 0,6 = 60 %.

### Abfall mit dem Tempo

`SpeedFalloff` ist der eine Wert, der die Kurve steiler oder flacher macht.

| Tempo des Kontakts | `SpeedFalloff` 0,5 | **1** | 2 |
|---|--:|--:|--:|
| steht | 90 % | **90 %** | 90 % |
| knapp über 50 cm/s | 60 % | **60 %** | 60 % |
| 1000 cm/s | 47 % | **37 %** | 23 % |
| 2050 cm/s | 36 % | **22 %** | 8 % |
| 4050 cm/s | 22 % | **8 %** | 1 % |

`SpeedFalloff` 0 = das Tempo spielt keine Rolle, jeder bewegte Kontakt hat `HitChanceMoving`.

### Besser mit jedem Schuss

Mit `HitChanceGainPerShot` 0,1 auf denselben Kontakt:

| Schuss | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|--:|--:|--:|--:|--:|--:|--:|--:|
| Start 60 % | 60 | 64 | 68 | 71 | 74 | 76 | 79 | 81 |
| Start 22 % (schnell) | 22 | 30 | 37 | 43 | 49 | 54 | 59 | 63 |

Gezählt wird pro `Fire`, nicht pro Rohr: bei *alle zugleich* haben alle Projektile eines Schusses dieselbe Chance.

## Treffer und Fehlschuss

| | Treffer | Fehlschuss |
|---|---|---|
| Ziel des Mesh | Punkt im Kontakt, gestreut um `HitSpread` (0,3) seiner Größe | Punkt neben dem Kontakt, quer zur Schusslinie, `MissDistanceMin` (100 cm) bis `MissDistanceMax` (600 cm) außerhalb seiner Größe |
| Bewegung | gleitet auf der Linie, folgt dem Kontakt (Zielpunkt dreht und fährt mit) | ebenso, bis es am Kontakt vorbei ist |
| Ende | an der Oberfläche (Linie gegen den Kontakt), sonst am Zielpunkt | fliegt `MissFlyOn` (5000 cm) weiter, landet am ersten Hindernis (`bMissLandsOnWorld`) |
| Effekt | `HitEffect`, mit `bAttachToContact` am Kontakt festgemacht | `MissEffect` am Landepunkt |
| Schaden | `HitDamage` als Unreal-Punktschaden (0 = keiner), `HitDamageType` | – |
| Meldung | `OnShotReport` beim Einschlag | `OnShotReport`, wenn es am Kontakt vorbei ist |

Flugzeit = Abstand ÷ `ProjectileSpeed` (20000 cm/s), festgelegt beim Abschuss. Ein Schuss ohne ausgerichtetes Ziel (`bRequireAim` aus) fliegt geradeaus, ohne Würfeln und ohne Meldung.

### Einschlag-Effekt

`HitEffect` und `MissEffect` haben dieselben Felder (*Turret › Impact*):

| Feld | |
|---|---|
| `EffectActor` | Blueprint-Actor mit dem ganzen Effekt, X zeigt von der Oberfläche weg. Leer: nur Sound |
| `EffectActorLifeSpan` | 3 s, läuft auch weiter, wenn der Kontakt zerstört ist. 0 = bis er sich selbst entfernt |
| `EffectLingerTime` | 2 s Nachlauf |
| `Scale` | Größe des Effekts |
| `bAttachToContact` | Treffer: Effekt fährt mit dem Kontakt |
| `Sound` | am Einschlag |

## Rückmeldung an das Terminal

```mermaid
sequenceDiagram
    participant T as 🗼 Turmsystem
    participant W as 🖥️ Terminal
    participant B as Blueprint
    T->>T: Projektil kommt an
    T->>B: OnShotResolved(Report)
    T->>W: OnShotReport(Report)
    W->>W: Zähler, letzter Bericht
    W->>B: OnTurretShotReported(Report)
```

Das Terminal (Baustein `tm_aim`) hängt sich selbst an alle Turmsysteme des Actors, beim Start, bei jeder Übergabe und jede Sekunde. Details: [Terminal › Kontakt-Übergabe](../../terminal/details/kontakt-uebergabe.md#rückmeldung-treffer-und-fehlschuss).

| `FBcsShotReport` | |
|---|---|
| `Turret` | Turmsystem, das ausgelöst hat |
| `Contact` | Kontakt, null wenn er inzwischen weg ist |
| `bHit` | Treffer oder Fehlschuss |
| `Location` | Einschlag oder Stelle neben dem Kontakt |
| `HitChance` | Chance, die der Schuss hatte (0 bis 1) |
| `ContactSpeed` | Tempo des Kontakts beim Abschuss |
| `ShotNumber` | wievielter Schuss auf diesen Kontakt |
| `EffectPoint` | Austrittspunkt |

Werte für Werteliste und Live-Status: `HitChance` (%), `ShotsAtContact`, `ShotsHit`, `ShotsMissed`, `bLastShotHit`.

## Blueprint

| Funktion / Event | |
|---|---|
| `GetHitChance` | Chance des nächsten Schusses auf das aktuelle Ziel |
| `ComputeHitChance(Tempo, Schüsse)` | dieselbe Regel, z. B. für eine Anzeige |
| `GetContactSpeed`, `GetShotsAtContact`, `GetShotsHit`, `GetShotsMissed`, `GetShotsInFlight` | Zustand |
| `GetLastShotReport`, `WasLastShotHit` | letzter Einschlag |
| `PlayImpactEffect(bHit)` | Effekt am Ziel testen, ohne Schuss |
| `OnShotResolved`, `OnShotReport` | Events pro angekommenem Projektil |
| `LogShots`, `SetForcedHitChance` | Debug |

## Testen

```text
bcs.Turret.Shots                Chance, Tempo des Ziels, Schüsse, Treffer, Fehlschüsse
bcs.Turret.ShotEvery effect 2   Effekt nur bei jedem zweiten Schuss (mesh, all)
bcs.Turret.Chance 1             jeder Schuss trifft (0 = keiner, off = Regel)
bcs.Turret.Fire                 einmal auslösen
bcs.Turret.Impact hit|miss      HitEffect / MissEffect ohne Schuss
bcs.Turret.Debug 1              Projektile im Flug: grün Treffer, rot Fehlschuss, weiß fliegt weiter
bcs.Terminal.Shots              was beim Terminal ankommt
```

Mit `bcs.Turret.Debug 1` steht über dem Ziel die Chance des nächsten Schusses, und jeder Einschlag erscheint im Log.

## Grenzen

| | |
|---|---|
| Multiplayer | Würfeln, Flug und Effekte laufen dort, wo `Fire` aufgerufen wird, Clients sehen sie noch nicht |
| Hindernisse | ein Treffer fliegt durch alles hindurch zum Kontakt, nur Fehlschüsse landen auf Hindernissen |
| Zufall | `FMath::FRand`, nicht reproduzierbar. Für feste Ergebnisse `bcs.Turret.Chance` |
