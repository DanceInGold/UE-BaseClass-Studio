# 🗼 Turmsystem · Turm für die KI

← [Turmsystem](../README.md) · [KI für Schiffe](../../ship_ai/README.md)

Ein Gegner bekommt denselben Turm wie dein Schiff, mit denselben Einstellungen. Dazu kommt nur ein Häkchen: `bUsedByAI` unter *Turret › AI*.

## Einrichten

1. Im Blueprint des Gegners das Turm-Component mit seinen Meshes aus deinem Schiff kopieren.
2. Am kopierten Turm `bUsedByAI` **an**. An deinem Schiff bleibt es aus.
3. Dein Schiff braucht [Lebenspunkte](../../health/README.md) mit mindestens einer Zone.

## Was das Häkchen ändert

```mermaid
flowchart LR
    AI[🧠 Schiffs-KI<br/>am selben Actor] -- "TargetActor" --> T[Turm richtet aus]
    T --> L{Land dazwischen?}
    L -- nein --> F[löst selbst aus]
    F -- Treffer --> H[❤️ Lebenspunkte<br/>deines Schiffs]
    L -- ja --> W[wartet]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class AI,T,L,W s
    class F,H go
```

| Thema | `bUsedByAI` aus | `bUsedByAI` an |
|---|---|---|
| Ziel | Erfassungssystem, Terminal | die Schiffs-KI, ein Erfassungssystem ist nicht nötig |
| Auslösen | `bAutoFire`, `bRequireAim` | immer selbst, immer erst ausgerichtet, nie über Land |
| Nachladen | `bAutoReload` | immer selbst |
| Reichweite | `MaxRange` | `MaxRange`, mindestens `AIMinRange` (80000 cm = 800 m). `MaxRange` 0 bleibt unbegrenzt |
| Schaden pro Treffer | `HitDamage` | `HitDamage`. Ist es 0 und `ProjectileClass` leer, `AIHitDamage` (5) |
| Schiff zerstört (`bDead`) | der Turm arbeitet weiter | bleibt stehen und löst nicht mehr aus, bis das Schiff repariert ist |
| Schiffs-KI aus oder Spieler am Steuer | der Turm arbeitet weiter | kein Ziel: löst nicht mehr aus und geht in Ruhelage, bis die KI wieder übernimmt |
| alles andere | wie eingestellt | wie eingestellt: Feuerrate, Trefferchance, Munition, Effekte, Sperrzonen |

`AIMinRange` gibt es, weil Schiffe der KI Abstand halten und nie auf 100 m herankommen. Reicht der Turm nicht bis `CombatDistance`, fährt das Schiff näher heran ([Verhalten](../../ship_ai/details/verhalten.md#mit-turm)).

## Treffer auf den Gegner

An den Lebenspunkten des Gegners `bBelongsToAI` unter *Health › AI* **an**, an deinem Schiff bleibt es aus. Dein eigener Turm braucht keine Änderung.

| `HitDamage` an deinem Turm | Gegner ohne Häkchen | Gegner mit `bBelongsToAI` |
|---|---|---|
| größer als 0 | `HitDamage` | `HitDamage` |
| 0, `ProjectileClass` leer | kein Schaden | `AIHitDamage` deines Turms (5) |

Ob ein Schuss trifft, entscheidet auf beiden Seiten die Trefferchance. Der Schaden geht an die Zone des getroffenen Meshs, sonst an die nächste Zone am Einschlag.

## Prüfen

| Befehl | Erwartet |
|---|---|
| `bcs.Turret.List` | `used by the AI 1`, Name der Schiffs-KI, `damage per hit` über 0 |
| `bcs.Health.List` | beim Gegner `belongs to the AI 1`, bei dir `0` |
| `bcs.Turret.List` mit dem Gegner als Ziel | an deinem Turm `target belongs to the AI 1`, `damage per hit` über 0 |
| `bcs.ShipAI.List` | *turret reaches … m*, Ziel ist dein Schiff |
| `bcs.Health.Kill * <Gegner>`, dann `bcs.Turret.List` | Turm des Gegners steht still, `ship destroyed 1`, Grund *ship destroyed*. Nach `bcs.Health.Repair * <Gegner>` arbeitet er wieder |
| `bcs.ShipAI.Enable 0 <Gegner>`, dann `bcs.Turret.List` | `target none`, der Turm löst nicht mehr aus. Mit `1` geht es weiter |
| `bcs.Turret.Chance 1` | jeder Schuss trifft, zurück mit `off` |
| `bcs.Turret.AI 1 <Name>` | Häkchen im Spiel setzen, ohne den Blueprint zu ändern |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Log: *has no ship AI* | keine Schiffs-KI am selben Actor, oder ihre Klasse ist noch auf dem alten Stand: neu schreiben und bauen |
| Turm dreht sich, löst aber nicht aus | `bcs.Turret.List` nennt den Grund: Sperrzone, Drehgrenzen, Land, Reichweite |
| löst aus, obwohl das Schiff zerstört ist | `bUsedByAI` ist aus, oder die zerstörte Zone ist nicht `bCritical` |
| löst nicht aus, während du das Schiff der KI selbst steuerst | gewollt. `bcs.Turret.AI 0 <Name>` oder `SetUsedByAI` gibt dir den Turm |
| Treffer kosten nichts | dein Schiff hat keine Zone. `CreateZonesFromMeshes` an den Lebenspunkten |
| dein Schiff geht zu schnell kaputt | `AIHitDamage` oder `HitDamage` am Gegner kleiner, `MaxHealth` der Zonen größer |
