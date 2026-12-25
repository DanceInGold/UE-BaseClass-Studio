# 🗼 Turmsystem · Effekte

← [Turmsystem](../README.md)

Jeder Effekt ist ein Blueprint-Actor. Anlegen, VDB, Ausblenden und Umstieg: [Effekte](../../_gemeinsam/effekte.md).

| Stelle | Einstellung | Wo |
|---|---|---|
| Austrittspunkt, Dauereffekt, Auswurf | `EffectActor` am Socket | *Turret › Sockets* › *Effect* |
| Einschlag, Fehlschuss | `HitEffect`, `MissEffect` | *Turret › Impact* |
| Spur am Projektil | `ProjectileTrailEffect` | *Turret › Projectile* |
| Überhitzung, an allen Austrittspunkten | `OverheatedEffect` | *Turret › Heat* |

## Felder am Socket

| Feld | Standard | Wirkung |
|---|---|---|
| `EffectActor` | leer | Blueprint-Actor, X zeigt nach vorn. Leer: nur `Sound` |
| `EffectActorLifeSpan` | 3 s | so lange läuft er, am [Dauereffekt](#dauereffekt) ab dem letzten Auslösen. 0 = bis er sich selbst entfernt oder der Turm aus oder weg ist |
| `EffectLingerTime` | 2 s | klingt danach aus, auch ohne Turm |
| `MaxEffectActors` | 0 | höchstens so viele zugleich, der älteste geht zuerst. 0 = unbegrenzt |
| `bAttachEffectActor` | an | dreht mit dem Socket |
| `Sound` | leer | spielt bei jedem Auslösen, am Dauereffekt nur beim Start |

## Jedes Auslösen zeigt den Effekt

Jedes Auslösen spawnt einen eigenen Actor, auch wenn der letzte noch läuft.

```mermaid
flowchart LR
    S["Auslösen"] --> N["neuer Effekt-Actor<br/>am Socket"] --> M{"mehr als<br/>MaxEffectActors?"}
    M -- ja --> O["ältesten entfernen"]
    M -- nein --> L["läuft und klingt aus"]
    O --> L

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class N,M,O,L s
    class S go
```

Zugleich in der Welt: (`EffectActorLifeSpan` + `EffectLingerTime`) × `FireRate`, z. B. (1 s + 1 s) × 2/s = 4.

## Dauereffekt

Der Socket-Typ *Continuous effect point* hält **einen** Effekt über viele Auslösungen am Laufen, z. B. einen Niagara-Strahl. Jedes Auslösen setzt nur die Laufzeit zurück, ohne Neustart.

```mermaid
flowchart LR
    S["Auslösen"] --> Q{"läuft der<br/>Effekt schon?"}
    Q -- nein --> N["Effekt startet"] --> L["läuft<br/>EffectActorLifeSpan"]
    Q -- "ja, Laufzeit neu" --> L
    L -- "kein Auslösen mehr" --> A["klingt aus<br/>EffectLingerTime"] --> X([entfernt])

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class Q,N,L,A s
    class S go
```

| Einstellen | |
|---|---|
| `EffectActorLifeSpan` | etwas länger als der Abstand zweier Auslösungen, sonst reißt der Effekt ab. `FireRate` 10/s: 0,2 s reichen |
| `EffectLingerTime` | mindestens die Lebenszeit der Partikel, dann geht er weich aus |
| Niagara-System im Blueprint | *Loop Behavior* = **Infinite**. Ein einmaliger Burst endet sonst von selbst, obwohl der Actor weiterläuft |

| Socket des Dauereffekts | läuft bei |
|---|---|
| derselbe wie ein Austrittspunkt | jedem Auslösen dieses Punkts. *Abwechselnd* mit 2 Mündungen: Abstand verdoppelt sich |
| ein eigener | jedem Auslösen des Turms, ohne eigenes Projektil |
| kein Austrittspunkt vorhanden | er ist selbst die Mündung: Projektil, Rückstoß und `OnFired` kommen von dort |

Löst der Turm während des Ausklingens wieder aus, startet ein neuer Effekt und der alte klingt zu Ende. Wird der Turm abgeschaltet oder zerstört, läuft die Laufzeit ab und der Effekt klingt aus, mit Laufzeit 0 sofort. `MaxEffectActors` und `bEffectFallsBack` gelten hier nicht.

## Effekt fällt zurück

Mit `bEffectFallsBack` löst sich ein Effekt beim Auslösen sofort vom Turm. Er dreht nicht mehr mit Gier- und Nickachse, übernimmt das Tempo des Schiffs und verliert es exponentiell, z. B. Mündungsblitz und Rauch.

```mermaid
flowchart LR
    S["Auslösen"] --> H["löst sich vom Turm,<br/>hängt am Schiff<br/>EffectHoldTime"]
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
| `EffectHoldTime` | 0,1 s | so lange hängt er fest am Schiff, bleibt also an der Mündung |
| `EffectInheritSpeed` | 1 | Anteil des Schiffstempos danach, 0 = bleibt sofort stehen |
| `EffectSpeedLoss` | 3 /s | wie schnell das Tempo exponentiell sinkt |

| `EffectSpeedLoss` | nach 0,5 s übrig | nach 1 s übrig | Eindruck |
|---|---|---|---|
| 0 | 100 % | 100 % | fliegt mit dem Schiff |
| 0,7 | 70 % | 50 % | langsames Zurückfallen |
| 1 | 61 % | 37 % | |
| 3 | 22 % | 5 % | bleibt schnell zurück |

Bewegt wird der Effekt-Actor. Partikel im *Local Space* gehen mit, Partikel im *World Space* bleiben ohnehin liegen. `bAttachEffectActor` gilt dann nicht.

`bcs.Turret.FallBack <on|off|log> [Socket|all]` schaltet es zur Laufzeit um und zeigt die Werte. Aus Blueprints: `SetEffectFallsBack(Socket, bFallsBack)`.

## Testen

`bcs.Turret.Effect <Socket|all>` spielt Effekt und Sound ab, ohne auszulösen. `bcs.Turret.Effects` zeigt pro Socket: ausgelöst, gestartet, verpasst, gerade in der Welt. `bcs.Turret.StopEffects` lässt laufende ausklingen, `bcs.Turret.Enable 0` prüft den abgeschalteten Turm. Mit `bcs.Turret.Debug 1` erscheinen zurückfallende Effekte als Punkte (rot am Socket, magenta losgelassen).

| Problem | Abhilfe |
|---|---|
| kein Effekt, Log `no longer plays` | altes Niagara-System oder Volumen am Socket: in einen Blueprint-Actor legen, [Umstieg](../../_gemeinsam/effekte.md#umstieg-von-niagara--und-volumen-feldern) |
| kein Effekt, `started` zählt hoch | im Blueprint *Auto Activate* aus, oder Volumen ohne `Play` bei *BeginPlay* |
| Effekt zeigt in die falsche Richtung | im Blueprint zeigt der Effekt nicht nach X, oder [Socket-Achsen](../../_gemeinsam/socket-achsen.md) |
| Dauereffekt flackert oder startet neu | `EffectActorLifeSpan` länger als der Abstand zweier Auslösungen |
| Dauereffekt endet, obwohl `playing 1` | Niagara-System auf *Loop Behavior* Infinite |
| Effekt reißt am Ende ab | `EffectLingerTime` länger als die Lebenszeit der Partikel |
| Licht oder Volumen geht hart aus | Event `OnEffectStop` im Blueprint, dort ausblenden |
| Effekt bleibt für immer | `EffectActorLifeSpan` 0 und der Blueprint entfernt sich nicht selbst |
| Bildrate bricht bei hoher Feuerrate ein | Laufzeit kürzen, `MaxEffectActors` setzen |
| Schiff ruckelt beim Auslösen | Kollision im Effekt-Actor auf *NoCollision* |
| Effekt zittert beim Zurückfallen gegen das fahrende Schiff | behoben ab `tu_core` v17, Klasse neu erzeugen |
| Volumen (VDB) sieht nur weit weg vom Ursprung nach groben Blöcken aus | Grenze von Unreal, nicht vom Turm. `pnpm unreal:volumes apply` passt die Shader der Engine an, siehe [Volumen weit weg vom Ursprung](../../_gemeinsam/effekte.md#volumen-weit-weg-vom-ursprung) |
| Effekt dreht mit Gier und Nick | `bEffectFallsBack` an, testen mit `bcs.Turret.FallBack on` |
| Effekt nur bei jedem 2. oder 3. Auslösen | Klasse neu erzeugen, siehe [Mehrere Effekte an einer Mündung](ziele-und-ausloesen.md#mehrere-effekte-an-einer-mündung) |
