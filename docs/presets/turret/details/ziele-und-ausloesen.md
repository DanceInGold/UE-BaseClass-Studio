# 🗼 Turmsystem · Ziele und Auslösen

← [Turmsystem](../README.md)

## Ziele: nur aus dem Erfassungssystem

```mermaid
flowchart TD
    A[Tick] --> L["Liste des Erfassungssystems<br/>DetectedActors[].Actor"]
    L --> X{"Ziel von SetAimTarget<br/>noch in der Liste?"}
    X -- nein --> R[Ziel verwerfen]
    X -- ja --> T[auf dieses Ziel ausrichten]
    R --> F{"bFollowDetectionSelection<br/>und Auswahl in der Liste?"}
    F -- ja --> S[auf die Auswahl ausrichten]
    T & S --> M{"in Reichweite?<br/>MaxRange"}
    M -- ja --> Go["ausrichten, Nickachse<br/>nach RangeElevation"]
    M -- "nein, Ignore" --> W
    F -- nein --> W{"länger als ReturnToRestDelay<br/>ohne Ziel?"}
    W -- ja --> Rest[zurück in die Ruhelage]
```

| Regel | |
|---|---|
| welches Erfassungssystem | `DetectionSource`, sonst eines **unter** dem Turm (eigener Sensor), sonst alle am Actor |
| `SetAimTarget` | nimmt nur Actors aus dieser Liste, sonst `false`. Das Terminal zählt eine Ablehnung nicht als Übergabe |
| `ClearAimTarget`, `ReturnToRest` | fahren **sofort** in die Ruhelage und bleiben dort, bis ein neues Ziel kommt |
| Ruhelage | die Stellung der Teile im Blueprint |
| Offline | nichts bewegt sich |
| Reichweite | Ziel weiter als `MaxRange`: ignoriert oder nur verfolgt, siehe [Reichweite](reichweite.md) |

### Mehrere Erfassungssysteme am Schiff

Zum Beispiel `Detection` für alles und `CIWSRadar` für das Nahbereichssystem.

| `DetectionSource` am Turm | übergebene Ziele (Terminal, Aufgaben) | Auswahl, der er folgt |
|---|---|---|
| Name gesetzt | nur aus diesem | aus diesem |
| leer, eines unter dem Turm | nur aus dem unter dem Turm | aus dem unter dem Turm |
| leer, sonst | aus allen am Actor | aus dem ersten in der Komponentenliste des Blueprints |

`bcs.Turret.Targets` zeigt, welche zählen. Soll ein Turm nur auf sein eigenes Erfassungssystem hören, `DetectionSource` setzen.

## Sperrzonen

Ein Bereich aus Gier (`YawFrom` im Uhrzeigersinn bis `YawTo`) und Nick (`PitchFrom` bis `PitchTo`), gemessen an der Ruhelage. Typisch: die Brücke hinter dem Turm.

| Modus | Wirkung |
|---|---|
| **Kein Auslösen** | darf hindurchschwenken, löst dort aber nicht aus |
| **Keine Ausrichtung** | zeigt nie hinein. Ziel in der Zone: hebt sich darüber, wenn die Nickachse kann, sonst bleibt es an der Kante. Zone im Weg: erst darüber, sonst bei Rundum-Turm den anderen Weg, sonst warten |

`bcs.Turret.Debug 1` zeigt die Kanten: rot = keine Ausrichtung, orange = kein Auslösen.

## Auslöse-Kette

```mermaid
flowchart LR
    F["Fire()"] --> R{Feuerrate}
    R -- ok --> O{online?}
    O -- ja --> A{Munition,<br/>nicht nachladen?}
    A -- ja --> H{nicht<br/>überhitzt?}
    H -- ja --> Rg{in<br/>Reichweite?}
    Rg -- ja --> Z{keine<br/>Sperrzone?}
    Z -- ja --> Aim{ausgerichtet?<br/>bRequireAim}
    Aim -- ja --> Y["Effekt, Sound, Rückstoß,<br/>Klappe, Hülse, Projektil, OnFired"]
    R & O & A & H & Rg & Z & Aim -- nein --> X[GetFireBlockReason]

    classDef ok fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef no fill:#fee2e2,stroke:#ef4444,color:#7f1d1d
    class Y ok
    class X no
```

`GetFireBlockReason` und `bcs.Turret.Fire` nennen den Grund. Mit `bAutoFire` löst das Turmsystem selbst aus, sobald es ausgerichtet ist.

## Mehrere Effekte an einer Mündung

Einträge auf demselben Socket sind ein Punkt und lösen zusammen aus, z. B. Blitz und zurückfallender Rauch an einer Mündung. Ohne unterschiedliches Verhalten reicht ein Blueprint-Actor mit beidem. *Abwechselnd* (`FirePattern`) wechselt von Socket zu Socket, nicht von Eintrag zu Eintrag.

| Einträge | Abwechselnd, vor `tu_fire` v8 | ab `tu_fire` v8 |
|---|---|---|
| 3 auf `Barrel/Muzzle` (Blitz, Rauch, Sound) | jeder nur bei jedem 3. Auslösen | alle bei jedem Auslösen |
| je 1 auf `Muzzle_L` und `Muzzle_R` | links, rechts, links … | unverändert |

Am Auswurf genauso: alle Effekte des Sockets, eine Hülse (die vom Eintrag mit `CasingMesh`).

## Rückstoß und Rohre

Ein Rückstoß gehört zu den Austrittspunkten auf seinem Rohr. Bei *abwechselnd* gleitet also nur das Rohr zurück, das gerade auslöst. Ein Rückstoß ohne Austrittspunkt auf seinem Rohr spielt bei jeder Auslösung.

```mermaid
flowchart LR
    A["nach hinten<br/>RecoilTime"] -- "bremst ab<br/>RecoilEaseOut" --> H["steht hinten<br/>RecoilHoldTime"]
    H --> B["nach vorn<br/>RecoilReturnTime"]
    B -- "weich<br/>RecoilReturnEase" --> R[Ruhelage]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,H,B,R s
```

| Glättung | Standard | 1 | höher |
|---|---|---|---|
| `RecoilEaseOut` (Eintrag › *Recoil*) | 2 | volles Tempo bis an den Anschlag | bremst früher und weicher ab |
| `RecoilReturnEase` (Eintrag › *Recoil*) | 2 | gleichmäßig nach vorn | weicher anfahren und ankommen |
| `HingeEase` (Eintrag › *Hinge*) | 2 | gleichmäßig | langsam, schnell, langsam, stärker ausgeprägt |

## Drehender Lauf und Dauereffekt

Beide reagieren auf jedes Auslösen und laufen zwischen zwei Auslösungen weiter: [Drehender Lauf](drehender-lauf.md), [Dauereffekt](effekte.md#dauereffekt).

## Klappe beim Auslösen

Ein Socket *Scharnier* mit `bOpenOnFire` öffnet sich bei jedem Schuss und schließt danach wieder, z. B. eine Mündungsklappe oder ein Lüftungsschlitz. Ein Schuss, während sie offen ist, hält sie länger offen.

```mermaid
flowchart LR
    S["Schuss"] --> W["warten<br/>FireOpenDelay"]
    W --> O["öffnen<br/>FireOpenTime"]
    O --> H["offen halten<br/>FireHoldTime"]
    H --> C["schließen<br/>FireCloseTime"]
    S2["weiterer Schuss"] -. "Haltezeit neu" .-> H

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class W,O,H,C s
    class S,S2 go
```

| Einstellung (Eintrag › *Hinge*) | Standard | Wirkung |
|---|---|---|
| `bOpenOnFire` | aus | bei jedem Schuss öffnen |
| `FireOpenDelay` | 0 s | Wartezeit vom Schuss bis zum Öffnen |
| `FireOpenTime` | 0,1 s | Dauer des Öffnens, 0 = `HingeSpeed` |
| `FireHoldTime` | 0,3 s | bleibt so lange offen nach dem letzten Schuss |
| `FireCloseTime` | 0,3 s | Dauer des Schließens, 0 = `HingeSpeed` |

Winkel kommen aus `ClosedAngle` und `OpenAngle`, die Glättung aus `HingeEase`. Mit `bOpenWhileReloading` bleibt die Klappe beim Nachladen offen. Testen ohne Schuss: `bcs.Turret.HingeFire all`, Phase steht in `bcs.Turret.Sockets` (`fire phase` 0 ruhig, 1 warten, 2 öffnen, 3 offen, 4 schließen).
