# 🗼 Turmsystem · Effekte

← [Turmsystem](../README.md)

Jeder Austrittspunkt und jeder Auswurf hat ein Dropdown **`EffectType`** (am Auswurf optional, die Hülse selbst: [Hülsen](huelsen.md)). Der Eintrag zeigt dann nur die passenden Felder. `Sound` spielt bei jeder Art.

| Effektart | Wofür | Felder |
|---|---|---|
| **Niagara system** (Standard) | Mündungsfeuer, Funken, Rauch als Partikel | `Effect` |
| **Volume (VDB as Sparse Volume Texture)** | gebackene Volumen-Simulation (Houdini, EmberGen, Blender) als `.vdb`-Sequenz | `VolumeMaterial`, `VolumeFrameRate`, `VolumeStartFrame`, `VolumeEndFrame`, `VolumeDuration`, `bVolumeLoop`, `VolumeTransform` |
| **Actor** | jede andere gebackene Simulation, z. B. *Geometry Cache* (Alembic) | `EffectActor`, `bAttachEffectActor`, `EffectActorLifeSpan` |
| **No effect (sound only)** | nur Sound | – |

Der Effekt bei Überhitzung (`OverheatEffect`) ist immer ein Niagara-System.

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

## Testen

`bcs.Turret.Effect <Socket|all>` spielt Effekt und Sound ab, ohne auszulösen.

| Problem | Abhilfe |
|---|---|
| kein Effekt | `EffectType` passt nicht zum gefüllten Feld, `Effect` leer, oder `Niagara` fehlt in der `.Build.cs` |
| Volumen unsichtbar | Material nicht *Volume*, `VolumeEndFrame` < `VolumeStartFrame`, oder `VolumeTransform` setzt es woandershin |
| Log `has no HeterogeneousVolumeComponent` | Engine-Version passt nicht |
