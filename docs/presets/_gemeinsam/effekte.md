# ✨ Effekte

← [Alle Presets](../README.md)

Jeder Effekt ist ein **Blueprint-Actor**. Niagara, Volumen (VDB), Licht, Geometry Cache und Sound stellst du darin ein, die Klasse weiß nur, wann, wo und wie lange. Warum: [ADR 0008](../../adr/0008-effekte-als-blueprint-actors.md).

```mermaid
flowchart LR
    K["Klasse<br/>Auslösen, Stufe, Einschlag"] -- spawnt --> A["Blueprint-Actor<br/>Niagara, Volumen, Licht, Sound"]
    A --> L["läuft<br/>EffectActorLifeSpan"]
    L --> S["Stopp: keine neuen Partikel,<br/>Sound blendet aus,<br/>Event OnEffectStop"]
    T["Träger aus<br/>oder zerstört"] -. "bei Laufzeit 0" .-> S
    S --> N["klingt aus<br/>EffectLingerTime"] --> X([entfernt])

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class K,L,S,N,T s
    class A go
```

## Einstellungen pro Effekt

| Feld | Standard | Wirkung |
|---|---|---|
| `EffectActor` | leer | der Blueprint-Actor |
| `EffectActorLifeSpan` | 0, an Mündung und Einschlag 3 s | so lange läuft der Effekt. 0 = bis er gestoppt wird oder sich selbst entfernt |
| `EffectLingerTime` | 2 s | Nachlaufzeit nach dem Stopp, auch wenn der Träger schon aus oder weg ist. 0 = sofort weg |
| `bAttachEffectActor` | an | bewegt sich mit dem Träger |
| `EffectTransform` | keine Verschiebung | Lage, Drehung, Größe am Träger. Mündung: im Blueprint verschieben, Einschlag: `Scale` |

| Träger wird … | Effekt mit Laufzeit | Effekt mit Laufzeit 0 |
|---|---|---|
| abgeschaltet (`SetComponentEnabled`) | läuft zu Ende | Turmsystem: klingt aus. Lebenspunkte: läuft weiter, der Schaden ist ja noch da |
| zerstört | läuft an Ort und Stelle zu Ende | klingt aus |

## Effekt-Actor anlegen

| # | Schritt |
|:-:|---|
| 1 | Blueprint-Klasse mit Elternklasse **Actor** anlegen, z. B. `BP_FX_Muzzle` |
| 2 | Komponenten hinein: *Niagara Particle System*, *Heterogeneous Volume*, *Point Light*, *Audio* … mit *Auto Activate* an. **X zeigt nach vorn**, am Einschlag von der Oberfläche weg |
| 3 | Kollision der Komponenten auf *NoCollision*, sonst kann der Effekt das Schiff anstoßen |
| 4 | Blueprint als `EffectActor` eintragen, Laufzeit und Nachlaufzeit setzen |

**Volumen (VDB):** `.vdb`-Sequenz importieren (wird *Sparse Volume Texture*), Material mit *Material Domain* = **Volume**, im Blueprint am *Heterogeneous Volume* Material, Bildrate, Start- und Endbild setzen und bei *BeginPlay* `Play` aufrufen.

**Eigenes Ausblenden:** Niagara und Sound stoppt die Klasse selbst. Für Licht oder Volumen im Blueprint ein *Custom Event* namens **`OnEffectStop`** ohne Eingänge anlegen und dort ausblenden.

## Volumen weit weg vom Ursprung

Unreal zeichnet *Heterogeneous Volumes* mit einfacher Genauigkeit. Je weiter weg vom Weltursprung, desto gröber wird das Raster, auf das jeder Punkt des Volumens rutscht.

| Entfernung vom Ursprung | Raster | Kleiner Effekt, z. B. Mündung |
|---|---|---|
| 100 km | 1 cm | sieht sauber aus |
| 1.000 km | 8 cm | wird kantig |
| 5.000 km | 32 cm | besteht aus Blöcken |
| 20.000 km (Rand der Welt) | 128 cm | nicht brauchbar |

Dagegen hilft keine Einstellung und keine Konsolenvariable. Der Befehl `pnpm unreal:volumes` passt deshalb vier Shader-Dateien der Unreal-Installation an: Die Strahlen laufen dann relativ zur Kamera statt zum Weltursprung.

| # | Schritt |
|:-:|---|
| 1 | Editor schließen |
| 2 | `pnpm unreal:volumes apply`. Liegt die Engine unter `C:\Program Files`, das Terminal *als Administrator* öffnen. Andere Engine: `--engine "<Ordner>"` |
| 3 | Editor starten. Der erste Start übersetzt die Volumen-Shader neu und dauert länger |

| Gut zu wissen | |
|---|---|
| Zurück zum Original | `pnpm unreal:volumes restore`, Stand ansehen mit `status` |
| Gilt für | alle Projekte dieser Engine auf diesem Rechner, auch für gepackte Spiele, die dort gebaut werden |
| Andere Rechner, Update der Engine | `apply` dort bzw. danach noch einmal |
| Engine | 5.8.0 bis 5.8.4. Passen die Shader nicht, ändert der Befehl nichts und sagt es |
| Nicht angepasst | Path Tracer, Hardware-Raytracing der Volumen, Umgebungsverdeckung, *Preshading* |
| Geprüft | in Unreal bestätigt (25.12.2026), dazu mit den Shadern von 5.8 auf einem Software-Renderer bis 20.000 km |

Ohne Anpassung: Effekte, die mit dem Schiff um die Welt fahren, als **Niagara** bauen, z. B. mit einem aus der VDB gerenderten Flipbook.

## Worauf achten

| Thema | |
|---|---|
| Effekt über viele Auslösungen | Turmsystem: Socket-Typ *Continuous effect point*, siehe [Dauereffekt](../turret/details/effekte.md#dauereffekt) |
| Hohe Feuerrate | jedes Auslösen spawnt einen Actor, das kostet mehr als eine reine Niagara-Komponente. Laufzeit kurz halten, teure Effekte mit `MaxEffectActors` begrenzen, mit `stat unit` messen |
| Laufende Werte (z. B. Hitze) | im Blueprint über *Get Owner* lesen, das ist der Actor mit der Komponente |
| *BeginPlay* | läuft vor dem Anhängen, *Get Attach Parent Actor* ist dort noch leer. *Get Owner* geht |
| Multiplayer | Lebenspunkte starten Effekte auf jedem Rechner selbst: *Replicates* im Blueprint **aus**, sonst doppelt. Turmsystem startet sie nur dort, wo `Fire` läuft: mit *Replicates* **an** sehen Clients sie auch |
| Dedizierter Server | spawnt nur Effekte mit *Replicates* |

## Umstieg von Niagara- und Volumen-Feldern

Alte Felder spielen nicht mehr, vorhandene `EffectActor`-Einträge laufen weiter. Beim Start nennt das Log jede Stelle, an der noch ein altes Niagara-System oder Volumen steht, bei Volumen mit Bildrate, Bildern und Lage.

| Früher | Jetzt |
|---|---|
| `EffectType`, `Effect`, `Volume…` am Socket, `HitEffect`, `MissEffect` | `EffectActor` |
| `MaxVolumes` | `MaxEffectActors` (0 = unbegrenzt) |
| `ProjectileTrail` | `ProjectileTrailEffect` |
| `OverheatEffect` | `OverheatedEffect` |
| Modul `Niagara` in der `.Build.cs` | nicht mehr nötig |

## Wer Effekte hat

| Preset | Stellen | Konsole |
|---|---|---|
| [🗼 Turmsystem](../turret/details/effekte.md) | Austrittspunkt, Dauereffekt, Auswurf, Einschlag, Projektil-Spur, Überhitzung | `bcs.Turret.Effect`, `.Effects`, `.StopEffects`, `.Impact` |
| [❤️ Lebenspunkte](../health/details/treffer-und-stufen.md#effekte) | Schadensstufe, zerstörte Zone, Ausfall | `bcs.Health.Effects`, `.StopEffects` |
| [✈️ Flugzeug](../aircraft/details/absturz.md) | Einschlag am Boden, Einschlag im Wasser | `bcs.Aircraft.Crash` |
| [✨ Effekt-Komponente](../effect/README.md) | beliebige Sockets eines Meshes, ausgelöst von Werten oder Landebahnen | `bcs.Effect.Trigger`, `.Hold`, `.List`, `.StopEffects` |

## Regel für neue Presets

Struct `FBcsEffect` und Funktionen `BcsEffects::Spawn`, `Track`, `Stop`, `StopAll` aus `tu_core`, `h_zones` bzw. `fx_core` übernehmen, nie eigene Felder für Niagara oder Volumen. `pnpm test` prüft das (`scripts/test/effects.test.mjs`). Scharniere, Rückstoß und andere Bewegungen sind keine Effekte und bleiben, wie sie sind.
