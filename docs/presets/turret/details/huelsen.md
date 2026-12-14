# 🗼 Turmsystem · Hülsen am Auswurf

← [Turmsystem](../README.md)

Ein Socket vom Typ **Auswurf** (*Ejection point*) wirft pro Schuss eine Hülse aus. Sie fliegt kurz ohne Kollision, damit sie aus dem Turm herauskommt, und prallt danach auf dem Deck auf und rollt. Braucht den Baustein `tu_fire`.

```mermaid
flowchart LR
    F["Fire"] -- "CasingEjectDelay<br/>(0 s)" --> S["Auswurf-Socket<br/>CasingMesh"]
    S --> H["Hülse simuliert,<br/>Tempo + Drall"]
    H -- "CasingCollisionDelay<br/>(0,15 s) ohne Kollision" --> C["Kollision an"]
    C --> D["fällt aufs Deck,<br/>rollt"]
    D -- "CasingLifeSpan<br/>oder MaxCasings" --> X["weg"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class S,H,C,D,X s
    class F go
```

## Warum im Turmsystem

| Gedanke | |
|---|---|
| Auslöser | die Hülse gehört zum Schuss, `Fire` kennt Takt, Muster und welcher Auswurf dran ist |
| Lage | der Auswurf-Socket dreht mit dem Turm und folgt den [Socket-Achsen](../../_gemeinsam/socket-achsen.md) |
| Allgemein genug | Static Mesh pro Socket für den einfachen Fall, `CasingClass` für alles andere (Blueprint mit Sound beim Aufprall usw.) |

## Einrichten

| # | Schritt |
|:-:|---|
| 1 | In Blender ein Empty `SOCKET_Eject` an der Stelle, wo die Hülse herauskommt, Blick in Wurfrichtung |
| 2 | Hülsen-Mesh mit **einfacher Kollision** importieren (im Static-Mesh-Editor *Collision › Add Capsule/Box*) |
| 3 | Im Socket-Eintrag Typ *Ejection point*, unter *Casing* `CasingMesh` wählen |
| 4 | Optional `EffectType` für Rauch am Auswurf, sonst *No effect* |
| 5 | Testen mit `bcs.Turret.Eject all` |

## Einstellungen

| Einstellung | Standard | Wo | Wirkung |
|---|---|---|---|
| `CasingMesh` | leer | *Turret › Sockets*, Eintrag › *Casing* | Mesh dieses Auswurfs. Leer: `CasingClass` |
| `CasingEjectDelay` | 0 s | *Turret › Ejection* | Zeit vom Schuss bis zum Auswurf, z. B. bis der Verschluss öffnet. Gilt auch für den Effekt am Auswurf. Lage des Sockets im Moment des Auswurfs. 0 = sofort |
| `CasingClass` | leer | *Turret › Ejection* | Actor für Auswürfe ohne Mesh. Simuliert seine Wurzel, gilt dieselbe Verzögerung |
| `CasingCollisionDelay` | 0,15 s | *Turret › Ejection* | so lange ohne Kollision, 0 = sofort |
| `CasingCollisionProfile` | `PhysicsActor` | *Turret › Ejection* | Kollision danach (nur bei `CasingMesh`) |
| `CasingSpeed`, `CasingSpread` | 300 cm/s, 10° | *Turret › Ejection* | Wurf nach vorn (Socket-Achsen), dazu die Geschwindigkeit des Schiffs |
| `CasingSpin` | 360°/s | *Turret › Ejection* | zufälliger Drall |
| `CasingLifeSpan` | 5 s | *Turret › Ejection* | dann weg, 0 = bleibt |
| `MaxCasings` | 40 | *Turret › Ejection* | höchstens so viele gleichzeitig, die älteste geht zuerst |

Hülsen sind nur Optik und werden nicht repliziert, jeder Rechner wirft seine eigenen aus. Sie wiegen fast nichts, das Schiff merkt den Aufprall praktisch nicht.

## Testen

| Befehl | Wirkung |
|---|---|
| `bcs.Turret.Eject <Socket\|all>` | Hülse auswerfen, ohne auszulösen, mit Anzahl in der Welt |
| `bcs.Turret.List` | Zeile `casings` mit Anzahl, Obergrenze und wartenden Auswürfen (`waiting to eject`) |
| `EjectCasing(Socket)`, `GetCasingCount()`, `GetPendingEjectionCount()` | dasselbe aus Blueprints. `EjectCasing` wirft sofort aus, ohne `CasingEjectDelay` |

| Problem | Abhilfe |
|---|---|
| Hülse fällt durch das Deck | Mesh ohne einfache Kollision, siehe Schritt 2 |
| Hülse bleibt im Turm hängen | `CasingCollisionDelay` größer |
| Hülse kommt zu früh | `CasingEjectDelay` setzen |
| fliegt in die falsche Richtung | [Socket-Achsen](../../_gemeinsam/socket-achsen.md), `bcs.Turret.Debug 1` zeigt rot = vorn |
