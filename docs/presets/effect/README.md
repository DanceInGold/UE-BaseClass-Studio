# ✨ Effekt-Komponente

> Component unter einem Mesh: spielt Effekte an dessen Sockets und bewegt Klappen, sobald ein Wert eines anderen Presets oder eine Landebahn auslöst.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `effect` | Scene Component | `EffectComponent` | `Effect` | 🟡 | – |

🟡 Effekte und Klappen laufen auf jedem Rechner selbst. Landebahnen lösen nur auf dem Server aus, weil Flugzeuge ihre Phase noch nicht replizieren.

## Was es macht

- **Auslöser:** jede Ausgabe eines anderen Presets (Munition, Hitze, Zustand …) oder ein Ereignis auf einer Landebahn, auch schon ihre Auswahl im Tower-Terminal.
- **Effekte:** Blueprint-Actors mit Niagara, Volumen (VDB), Licht und Sound, je mit Verzögerung, Laufzeit und Nachlaufzeit.
- **Gruppen:** mehrere Landebahnen teilen sich Effekt-Sockets und Effekte. Auslöser, Effekte und Klappen stehen nur einmal an der Komponente.
- **Klappen:** Scharnier oder Schiene. Das Mesh wählst du einmal, jede Gruppe nennt nur die Sockets, an denen es sitzt.
- **Nur eigene Sockets:** Die Auswahllisten zeigen nur Sockets des Meshes, an dem die Komponente hängt.

## So funktioniert es

```mermaid
flowchart LR
    subgraph K["einmal an der Komponente"]
        T["Triggers<br/>z. B. Takeoff"]
        E["Effects<br/>Dampf, Wasser"]
        MO["Motions<br/>Klappe, ein Mesh"]
    end
    T --> G1["Gruppe West<br/>Runway_09, Runway_10"]
    T --> G2["Gruppe Ost<br/>Runway_27, Runway_28"]
    G1 --> M1(("Hinge_West"))
    G2 --> M2(("Hinge_East"))
    G1 -- "StartDelay" --> S1(("FX_West"))
    G2 -- "StartDelay" --> S2(("FX_East"))
    E -.-> S1 & S2
    MO -.-> M1 & M2
```

| Auslöser | Gruppe ist aktiv | Effekt mit Laufzeit 0 |
|---|---|---|
| keiner eingetragen | ab *Begin Play*, solange der Actor existiert | läuft, bis der Actor weg ist, klingt dann aus |
| dauert an (Startlauf, Wert über Schwelle) | solange er zutrifft | läuft so lange, klingt dann aus |
| Moment (Wert sinkt, `TriggerGroup`) | nur kurz | läuft bis zum nächsten Auslösen oder `StopEffects` |

Effekte mit eigener Laufzeit spielen immer zu Ende. Jeder neue Auslöser startet sie erneut, auch wenn die Gruppe noch aktiv ist.

## Kompatible Presets

```mermaid
flowchart LR
    me((✨ Effekt-<br/>Komponente))
    ap[🛬 Flughafen] -- "Cooldown, gewählte Bahn" --> me
    tw[🪟 Tower-Terminal] -- "gewählte Bahn" --> ap
    ac[✈️ Flugzeug] -- Phase und Landebahn --> me
    tu[🗼 Turmsystem] -- "Munition, Hitze" --> me
    hp[❤️ Lebenspunkte] -- "HealthRatio, bDead" --> me
    any[jede Klasse mit Ausgaben] -. Data .-> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class ap,ac,tu,hp,tw partner
    class any optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [✈️ Flugzeug](../aircraft/README.md) | Phase, Start- und Landebahn über `IBcsAircraft`, jedes Flugzeug der Welt | `Type` *Runway*, `RunwayEvent` |
| [🛬 Flughafen](../airport/README.md) | Cooldown und Auswahl der Bahn über `IBcsAirport`, am selben Actor | `RunwayEvent` *Cooldown*, *Selected* |
| [🪟 Tower-Terminal](../terminal_content/details/tower-startbahnen.md) | meldet gewählte Bahnen an den Flughafen, von dort liest sie die Komponente | `RunwayEvent` *Selected* |
| [🗼 Turmsystem](../turret/README.md), [❤️ Lebenspunkte](../health/README.md) und alle anderen | jede Ausgabe aus `Data`, per Name | `Type` *Value*, `Value` aus der Liste |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Effekte: Gruppen, Sockets und Verzögerung** `fx_core` | ✓ | `Triggers`, `Effects`, `Groups`, `SocketAxes`, `TriggerGroup`, `StartGroup`, `EndGroup`, `SetGroupEnabled`, `StopEffects`, `IsGroupActive`, Events `OnGroupStarted`, `OnGroupEnded`, Ausgaben `ActiveGroups`, `RunningEffectCount` |
| **Effekte: Auslöser aus Werten** `fx_value` | ✓ | Auslöser *Value* mit Bedingung, Quelle und Vergleichswert |
| **Effekte: Auslöser Landebahnen** `fx_runway` | ✓ | Auslöser *Runway*, `Runways` pro Gruppe, `RunwaySocketPattern`, `TriggerRunway` |
| **Effekte: Klappen und bewegte Teile** `fx_motion` | ✓ | `Motions`, `MotionSockets`, `MotionHeightOffset`, `bMotionAtCrossing`, `bMotionPerRunway` pro Gruppe, `bPhysicsNeutralParts`, `CloseMotions`, `GetMotionProgress` |
| **Effekte: Debug und Konsolenbefehle** `fx_debug` | ✓ | `LogEffectGroups()`, `LogEffectSockets()`, Befehle unten, CVar `bcs.Effect.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung (Standard) | Wo |
|---|---|---|
| Effekt läuft einfach, sobald der Actor da ist | nur `Effects` füllen, `Triggers` und `Groups` leer | *Effects* |
| alle Gruppen gleich auslösen | `Triggers` (leer = startet mit dem Actor) | *Effects* |
| alle Gruppen spielen dieselben Effekte | `Effects` (leer) | *Effects* |
| Effekt später starten | `StartDelay` (0 s) | *Effects › Effects* |
| Effekt erst, wenn der Auslöser vorbei ist | `bPlayAtEnd` (aus) | *Effects › Effects* |
| Laufzeit und Nachlaufzeit | `EffectActorLifeSpan` (0 = solange der Auslöser dauert), `EffectLingerTime` (2 s) | *Effects › Effects* |
| Landebahnen zusammenfassen | `Runways` (leer = alle Bahnen des Meshes) | *Effects › Groups* |
| Ort der Effekte | `EffectSockets` (leer = an der Komponente) | *Effects › Groups* |
| eine Gruppe macht etwas anderes | `bOwnTriggers`, `bOwnEffects`, `bOwnMotions` (aus) | *Effects › Groups* |
| schon vor dem Start auslösen | Auslöser mit `RunwayEvent` *Selected* | *Effects › Triggers* |
| nicht zu oft auslösen | `RetriggerPause` (0 s) | *Effects › Groups* |
| teure Effekte begrenzen | `MaxEffectActors` (0 = unbegrenzt, pro Socket) | *Effects › Effects* |
| Klappe oder Teil bewegen | `Motions` › `Mesh` (leer) | *Effects › Motions* |
| Ort der Klappen | `MotionSockets` (leer = nichts bewegt sich), `MotionHeightOffset` (0 cm) | *Effects › Groups* |
| Klappe je Landebahn, wo sich Bahn und Scharnier-Linie kreuzen | `bMotionAtCrossing` (aus) | *Effects › Groups* |
| nur die Klappe der ausgelösten Bahn bewegen | `bMotionPerRunway` (aus) | *Effects › Groups* |
| Effekt zeigt in die falsche Richtung | `SocketAxes` (Blender-Export) | *Sockets* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Effect.List [Filter]` | Gruppen, Auslöser mit aktuellem Wert, Effekte, Klappen, erkannte Flugzeuge, gewählte und gesperrte Bahnen |
| `bcs.Effect.Sockets [Filter]` | Mesh, seine Sockets mit Richtung, Meshes darunter |
| `bcs.Effect.Trigger <Gruppe\|all> [Filter]` | Gruppe einmal auslösen |
| `bcs.Effect.Runway <Socket\|all> [Filter]` | alle Gruppen dieser Landebahn auslösen, ohne Flugzeug |
| `bcs.Effect.Hold <Gruppe\|all> <0\|1> [Filter]` | Gruppe aktiv halten, `0` beendet |
| `bcs.Effect.GroupEnable <Gruppe\|all> <0\|1> [Filter]` | einzelne Gruppen aus- und einschalten |
| `bcs.Effect.StopEffects [Filter]` | alle Effekte stoppen, sie klingen aus |
| `bcs.Effect.SocketAxes [Blender\|Unreal\|Custom\|log] [Filter]` | Socket-Achsen zur Laufzeit umschalten |
| `bcs.Effect.Enable <0\|1\|toggle> [Filter]` | Component aus- und einschalten |
| `bcs.Effect.Debug 1` | Pfeil pro Effekt-Socket (grün = aktiv), Linien von den Landebahnen, Drehachsen der Klappen, gelb die Linien einer Kreuzung |

Pro Instanz `bDrawDebug`, aus Blueprints `LogEffectGroups()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Beispiel Flughafen](details/beispiel-flughafen.md) | Schritt für Schritt: Effekte und Klappen je Landebahn-Gruppe |
| [Auslöser](details/ausloeser.md) | Landebahn-Ereignisse, Werte und Bedingungen mit Beispielen |
| [Klappen und bewegte Teile](details/klappen.md) | Scharnier, Schiene, Zeiten, Kreuzung mit der Landebahn |
| [Effekte](../_gemeinsam/effekte.md) | Effekt-Actor mit Niagara oder VDB anlegen |

<details>
<summary>💡 Ideen für später</summary>

- Effekt am Flugzeug statt am Socket
- Dauerdrehung als dritte Bewegungsart
- Flugphase replizieren, damit Landebahnen auch auf Clients auslösen

</details>
