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
    F -- nein --> W{"länger als ReturnToRestDelay<br/>ohne Ziel?"}
    W -- ja --> Rest[zurück in die Ruhelage]
```

| Regel | |
|---|---|
| welches Erfassungssystem | `DetectionSource`, sonst eines **unter** dem Turm (eigener Sensor), sonst das erste am Actor |
| `SetAimTarget` | nimmt nur Actors aus dieser Liste, sonst `false`. Das Terminal zählt eine Ablehnung nicht als Übergabe |
| `ClearAimTarget`, `ReturnToRest` | fahren **sofort** in die Ruhelage und bleiben dort, bis ein neues Ziel kommt |
| Ruhelage | die Stellung der Teile im Blueprint |
| Offline | nichts bewegt sich |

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
    H -- ja --> Z{keine<br/>Sperrzone?}
    Z -- ja --> Aim{ausgerichtet?<br/>bRequireAim}
    Aim -- ja --> Y["Effekt, Sound, Rückstoß,<br/>Hülse, Projektil, OnFired"]
    R & O & A & H & Z & Aim -- nein --> X[GetFireBlockReason]

    classDef ok fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef no fill:#fee2e2,stroke:#ef4444,color:#7f1d1d
    class Y ok
    class X no
```

`GetFireBlockReason` und `bcs.Turret.Fire` nennen den Grund. Mit `bAutoFire` löst das Turmsystem selbst aus, sobald es ausgerichtet ist.

## Rückstoß und Rohre

Ein Rückstoß gehört zu den Austrittspunkten auf seinem Rohr. Bei *abwechselnd* gleitet also nur das Rohr zurück, das gerade auslöst. Ein Rückstoß ohne Austrittspunkt auf seinem Rohr spielt bei jeder Auslösung.
