# 🗼 Turmsystem · Effekte

← [Turmsystem](../README.md)

Jeder Austrittspunkt und jeder Auswurf hat ein Dropdown **`EffectType`** (am Auswurf optional, die Hülse selbst: [Hülsen](huelsen.md)). Der Eintrag zeigt dann nur die passenden Felder. `Sound` spielt bei jeder Art.

| Effektart | Wofür | Felder |
|---|---|---|
| **Niagara system** (Standard) | Mündungsfeuer, Funken, Rauch als Partikel | `Effect` |
| **Volume (VDB as Sparse Volume Texture)** | gebackene Volumen-Simulation (Houdini, EmberGen, Blender) als `.vdb`-Sequenz | `VolumeMaterial`, `VolumeFrameRate`, `VolumeStartFrame`, `VolumeEndFrame`, `VolumeDuration`, `bVolumeLoop`, `MaxVolumes`, `VolumeTransform` |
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

Jedes Auslösen spielt einen *Heterogeneous Volume Component* vom Startframe ab und blendet ihn nach `VolumeDuration` aus (0 = einmal Start bis Ende). Er wird per Name und Reflection angesprochen, das Modul braucht keine weitere Abhängigkeit.

## Jedes Auslösen zeigt den Effekt

Ist der Effekt länger als der Abstand zweier Schüsse, laufen mehrere gleichzeitig. Kein Auslösen wird verschluckt.

```mermaid
flowchart LR
    S["Auslösen"] --> T{"Effektart"}
    T -- Niagara --> N["neue Komponente<br/>ohne Pool, ohne Vorab-Culling"]
    T -- Volumen --> F{"freies Volumen<br/>am Socket?"}
    F -- ja --> P["von vorn abspielen"]
    F -- nein --> M{"weniger als<br/>MaxVolumes?"}
    M -- ja --> C["neues anlegen"] --> P
    M -- nein --> O["ältestes neu starten"] --> P

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class T,F,M,N,P,C,O s
    class S go
```

| Einstellung (Eintrag › *Effect*) | Standard | Wirkung |
|---|---|---|
| `MaxVolumes` | 4 | so viele Volumen spielen an diesem Socket gleichzeitig. Faustregel: Dauer × `FireRate` aufgerundet, z. B. 89 Frames bei 60 fps (1,5 s) × 2/s = 3 |

Neu gestartet wird über die Blueprint-Funktionen des Components: `SetPlaying(false)`, `SetFrame(Start)`, `Play()`. Fehlen sie in einer Engine-Version, setzt das Turmsystem die Felder direkt.

## Actor einrichten

Blueprint-Actor anlegen, der seinen Effekt bei *BeginPlay* abspielt (z. B. *Geometry Cache Component* mit *Auto Play*). Das Turmsystem spawnt ihn am Socket, hängt ihn an (`bAttachEffectActor`) und entfernt ihn nach `EffectActorLifeSpan`.

## Effekt fällt zurück

Mit `bEffectFallsBack` löst sich ein Effekt (Niagara, Volumen oder Actor) beim Auslösen sofort vom Turm. Er dreht nicht mehr mit Gier- und Nickachse, übernimmt das Tempo des Schiffs und verliert es exponentiell, z. B. Mündungsblitz und Rauch.

```mermaid
flowchart LR
    S["Auslösen"] --> H["löst sich vom Turm,<br/>volles Schiffstempo<br/>EffectHoldTime"]
    H --> L["behält<br/>Tempo × EffectInheritSpeed"]
    L --> B["verliert Tempo<br/>× e^(−EffectSpeedLoss · t)"]
    B --> Z["bleibt hinter<br/>dem Schiff zurück"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class H,L,B,Z s
    class S go
```

| Einstellung (Eintrag › *Effect*) | Standard | Wirkung |
|---|---|---|
| `bEffectFallsBack` | aus | an: löst sich vom Turm und fällt zurück. Aus: bleibt am Socket und dreht mit |
| `EffectHoldTime` | 0,1 s | so lange volles Schiffstempo, bleibt also an der Mündung |
| `EffectInheritSpeed` | 1 | Anteil des Schiffstempos danach, 0 = bleibt sofort stehen |
| `EffectSpeedLoss` | 3 /s | wie schnell das Tempo exponentiell sinkt |

| `EffectSpeedLoss` | nach 0,5 s übrig | nach 1 s übrig | Eindruck |
|---|---|---|---|
| 0 | 100 % | 100 % | fliegt mit dem Schiff |
| 0,7 | 70 % | 50 % | langsames Zurückfallen |
| 1 | 61 % | 37 % | |
| 3 | 22 % | 5 % | bleibt schnell zurück |

Bewegt wird die Niagara-Komponente, das Volumen bzw. der Actor. Partikel im *Local Space* gehen mit, Partikel im *World Space* bleiben ohnehin liegen. Ein Actor-Effekt mit `bEffectFallsBack` wird nicht angehängt, `bAttachEffectActor` gilt dann nicht.

`bcs.Turret.FallBack <on|off|log> [Socket|all]` schaltet es zur Laufzeit um und zeigt die Werte. Aus Blueprints: `SetEffectFallsBack(Socket, bFallsBack)`.

## Testen

`bcs.Turret.Effect <Socket|all>` spielt Effekt und Sound ab, ohne auszulösen. `bcs.Turret.Effects` zählt pro Socket: ausgelöst, gestartet, verpasst, und wie viele Volumen gerade spielen. Mit `bcs.Turret.Debug 1` erscheinen zurückfallende Effekte als Punkte (rot am Socket, magenta losgelassen), `bcs.Turret.List` zählt sie.

| Problem | Abhilfe |
|---|---|
| kein Effekt | `EffectType` passt nicht zum gefüllten Feld, `Effect` leer, oder `Niagara` fehlt in der `.Build.cs` |
| Volumen unsichtbar | Material nicht *Volume*, `VolumeEndFrame` < `VolumeStartFrame`, oder `VolumeTransform` setzt es woandershin |
| Log `has no HeterogeneousVolumeComponent` | Engine-Version passt nicht |
| Effekt dreht mit Gier und Nick | `bEffectFallsBack` an (gilt ab `tu_core` v11 auch für Volumen), testen mit `bcs.Turret.FallBack on` |
| Effekt nur bei jedem 2. oder 3. Auslösen, immer im selben Takt | mehrere Einträge auf einem Socket bei *abwechselnd*, vor `tu_fire` v8 wurde pro Eintrag gewechselt. Klasse neu erzeugen, siehe [Mehrere Effekte an einer Mündung](ziele-und-ausloesen.md#mehrere-effekte-an-einer-mündung) |
| Effekt nur bei manchen Schüssen (vor `tu_core` v10) | Klasse neu erzeugen. `bcs.Turret.Effects` zeigt dann ausgelöst = gestartet |
| Volumen startet mitten in der Sequenz neu | alle `MaxVolumes` belegt, das älteste wurde neu gestartet. `MaxVolumes` erhöhen |
| `missed` > 0 bei Niagara, Log `did not spawn` | *Effect Type* des Systems begrenzt Instanzen, Distanz oder Budget. Dort *Max System Instances* bzw. *Cull* anpassen |
