# 🗼 Turmsystem · Effekte

← [Turmsystem](../README.md)

Jeder Austrittspunkt und jeder Auswurf hat ein Dropdown **`EffectType`** (am Auswurf optional, die Hülse selbst: [Hülsen](huelsen.md)). Der Eintrag zeigt dann nur die passenden Felder. `Sound` spielt bei jeder Art.

| Effektart | Wofür | Felder |
|---|---|---|
| **Niagara system** (Standard) | Mündungsfeuer, Funken, Rauch als Partikel | `Effect` |
| **Volume (VDB as Sparse Volume Texture)** | gebackene Volumen-Simulation (Houdini, EmberGen, Blender) als `.vdb`-Sequenz | `VolumeMaterial`, `VolumeFrameRate`, `VolumeStartFrame`, `VolumeEndFrame`, `VolumeDuration`, `bVolumeLoop`, `VolumeTransform` |
| **Actor** | jede andere gebackene Simulation, z. B. *Geometry Cache* (Alembic) | `EffectActor`, `bAttachEffectActor`, `EffectActorLifeSpan` |
| **No effect (sound only)** | nur Sound | – |

Der Effekt bei Überhitzung (`OverheatEffect`) ist immer ein Niagara-System. Einschläge am Kontakt haben dieselben Effektarten: [Projektil und Trefferchance](projektil-und-trefferchance.md#einschlag-effekt).

## Volumen einrichten (UE 5.8)

| # | Schritt |
|:-:|---|
| 1 | `.vdb`-Sequenz in den Content Browser ziehen, Unreal legt eine animierte *Sparse Volume Texture* an |
| 2 | Material mit *Material Domain* = **Volume**, darin *Sparse Volume Texture Sample*, Dichte nach *Extinction*, Farbe nach *Albedo* bzw. *Emissive* |
| 3 | am Socket `EffectType` = *Volume*, `VolumeMaterial` = dieses Material, `VolumeEndFrame` = letzte Frame-Nummer, `VolumeFrameRate` = Bildrate der Simulation |
| 4 | `VolumeTransform` verschiebt, dreht, skaliert relativ zum Socket |

Beim ersten Auslösen entsteht pro Socket ein *Heterogeneous Volume Component*, der die Frames abspielt und nach `VolumeDuration` (0 = einmal Start bis Ende) ausblendet. Er wird per Name und Reflection angesprochen, das Modul braucht keine weitere Abhängigkeit.

## Actor einrichten

Blueprint-Actor anlegen, der seinen Effekt bei *BeginPlay* abspielt (z. B. *Geometry Cache Component* mit *Auto Play*). Das Turmsystem spawnt ihn am Socket, hängt ihn an (`bAttachEffectActor`) und entfernt ihn nach `EffectActorLifeSpan`.

## Effekt fällt zurück

Mit `bEffectFallsBack` bleibt ein Niagara- oder Actor-Effekt erst am Socket und fällt dann hinter dem fahrenden Schiff zurück, z. B. Mündungsrauch.

```mermaid
flowchart LR
    S["Schuss"] --> H["hängt am Socket<br/>EffectHoldTime"]
    H --> L["lässt los, behält<br/>Tempo × EffectInheritSpeed"]
    L --> B["verliert Tempo<br/>EffectSpeedLoss"]
    B --> Z["bleibt hinter<br/>dem Schiff zurück"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class H,L,B,Z s
    class S go
```

| Einstellung (Eintrag › *Effect*) | Standard | Wirkung |
|---|---|---|
| `bEffectFallsBack` | aus | Effekt fällt nach der Haltezeit zurück |
| `EffectHoldTime` | 0,1 s | so lange am Socket |
| `EffectInheritSpeed` | 1 | Anteil des Schiffstempos beim Loslassen, 0 = bleibt sofort stehen |
| `EffectSpeedLoss` | 3 /s | wie schnell es das Tempo verliert: 1 = nach 1 s ein Drittel übrig, 3 = ein Zwanzigstel |

Bewegt wird die Niagara-Komponente bzw. der Actor. Partikel im *Local Space* gehen mit, Partikel im *World Space* bleiben ohnehin liegen. Für *Volumen* gibt es das nicht.

## Testen

`bcs.Turret.Effect <Socket|all>` spielt Effekt und Sound ab, ohne auszulösen. Mit `bcs.Turret.Debug 1` erscheinen zurückfallende Effekte als Punkte (rot am Socket, magenta losgelassen), `bcs.Turret.List` zählt sie.

| Problem | Abhilfe |
|---|---|
| kein Effekt | `EffectType` passt nicht zum gefüllten Feld, `Effect` leer, oder `Niagara` fehlt in der `.Build.cs` |
| Volumen unsichtbar | Material nicht *Volume*, `VolumeEndFrame` < `VolumeStartFrame`, oder `VolumeTransform` setzt es woandershin |
| Log `has no HeterogeneousVolumeComponent` | Engine-Version passt nicht |
