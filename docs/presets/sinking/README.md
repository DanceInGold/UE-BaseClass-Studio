# 🌊 Sinken

> Lässt ein Schiff glaubwürdig untergehen, sobald eine kritische Zone zerstört ist, jedes Mal etwas anders.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `sinking` | Actor Component | `SinkingComponent` | `Sinking` | 🟡 | – |

🟡 Rechnet auf jedem Rechner selbst. Die zufällige Variante kann dort verschieden ausfallen, mit `FixedVariant` ist sie gleich.

## Was es macht

- **Auslöser:** kritische Zone der [Lebenspunkte](../health/README.md) zerstört, ohne weitere Einstellung. Auch per `StartSinking`.
- **Auftrieb:** Buoyancy und Schiffsbewegung gehen aus, das Schiff sackt erst langsam ab und sinkt dann immer schneller.
- **Varianten:** kentern, über Bug, über Heck, auf der Seite, aufrecht. Zufällig gewählt, Seite und Winkel ändern sich jedes Mal.
- **Dauer:** nach `SinkDuration` Sekunden liegt das ganze Schiff unter Wasser.
- **Zurück:** nach einer Reparatur oder mit `Refloat` schwimmt es wieder.

## So funktioniert es

```mermaid
flowchart LR
    D["bDead der<br/>Lebenspunkte"] --> W["StartDelay"]
    B([StartSinking]) --> V
    W --> V["Variante wählen<br/>Weight, Seite, Winkel"]
    V --> O["Buoyancy und<br/>Schiffsbewegung aus"]
    O --> S["absacken<br/>Schaukeln, Auslaufen"]
    S --> K["kippen und<br/>tiefer gehen"]
    K --> E["OnSunk"]
    E --> X{WhenSunk}
    X -- Stay --> U([bleibt unten])
    X -- Hide --> H([unsichtbar])
    X -- Destroy --> R([entfernt])

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef out fill:#2563eb,stroke:#1e40af,color:#ffffff
    class D,W,V,O,S,K,X s
    class E out
```

Ab dem Start bewegt die Komponente den Rumpf selbst, die Physik der Wurzel ist so lange aus. Nur so stimmt die eingestellte Dauer genau. Kurven und eigene Varianten: [Varianten](details/varianten.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((🌊 Sinken))
    hp[❤️ Lebenspunkte] -- bDead --> me
    me -- schaltet ab --> sm[🚢 Schiffsbewegung]
    me -. "schaltet ab (SwitchOff)" .-> tur[🗼 Turmsystem]
    spa[🎯 Spawner] -. "erzeugt Schiffe damit" .-> me
    me -. "bSinking, SinkProgress" .-> fx[✨ Effekt-Komponente]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class hp,sm partner
    class tur,spa,fx optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [❤️ Lebenspunkte](../health/README.md) | `bDead` startet das Sinken, eine Reparatur beendet es | `bCritical` an der Zone, z. B. am Rumpf |
| [🚢 Schiffsbewegung](../ship_movement/README.md) | wird beim Sinken abgeschaltet, das Schiff läuft aus | nichts nötig |
| [🗼 Turmsystem](../turret/README.md) | Türme der KI stehen still, sobald das Schiff zerstört ist | beim Gegner nichts nötig ([Turm für die KI](../turret/details/ki.md)). Eigene Türme: Komponentenname in `SwitchOff` |
| [🎯 Spawner](../spawner/README.md) | sinkende Schiffe zählen nicht mehr als lebend | `WhenSunk` = *Destroy* am Gegner |
| [✨ Effekt-Komponente](../effect/README.md) | Blasen oder Rauch je nach Fortschritt | Auslöser *Value* mit `bSinking` oder `SinkProgress` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Auslöser, Varianten und Dauer** `si_core` | ✓ | `StartSinking`, `Refloat`, `SetSinkProgress`, `GetSinkProgress`, `GetSinkTimeLeft`, `GetSinkVariant`, `IsSinking`, Events `OnSinkingStarted`, `OnSunk`. Ausgaben `bSinking`, `bSunk`, `SinkProgress`, `SinkTimeLeft` |
| **Debug und Konsolenbefehle** `si_debug` | ✓ | `LogSinking()`, Befehle unten, CVar `bcs.Sinking.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| wie lange es bis ganz unter Wasser dauert | `SinkDuration` (90 s) | *Sinking* |
| erst die Explosion, dann sinken | `StartDelay` (0 s) | *Sinking* |
| nur selbst auslösen | `bSinkOnDeath` aus, dann `StartSinking` | *Sinking* |
| was danach mit dem Schiff passiert | `WhenSunk` (*Stay*) | *Sinking* |
| eigene Türme oder anderes abschalten | `SwitchOff` | *Sinking* |
| Reparatur hebt es nicht wieder | `bRefloatOnRepair` aus | *Sinking* |
| eine Variante öfter, seltener oder nie | `Weight` in `Variants` | *Sinking › Variants* |
| immer dieselbe Variante | `FixedVariant` | *Sinking › Variants* |
| mehr oder weniger Zufall | `AngleVariation` (0,15) | *Sinking › Variants* |
| Wasser liegt nicht auf Höhe 0 | `WaterHeight` (0 cm) | *Sinking › Water* |
| tiefer sinken | `SunkDepth` (500 cm über dem höchsten Punkt) | *Sinking › Water* |
| schneller stehen bleiben | `CoastTime` (15 s) | *Sinking › Water* |
| weniger Schaukeln | `SwayAngle` (1,5°) | *Sinking › Water* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Sinking.List [Filter]` | Zustand, Varianten und was abgeschaltet wird ins Output Log |
| `bcs.Sinking.Start [Variante\|*] [Sekunden] [Filter]` | sofort sinken, auch ohne Schaden, z. B. `bcs.Sinking.Start Capsize 20 BP_Enemy`. Ohne Filter sinken alle Schiffe |
| `bcs.Sinking.Refloat [Filter]` | wieder aufschwimmen, für den nächsten Versuch |
| `bcs.Sinking.Progress <0..1> [Filter]` | zu einem Moment springen |
| `bcs.Sinking.Enable <0\|1\|toggle>` | aus: hält mitten im Sinken an |
| `bcs.Sinking.Debug 1` | Variante, Prozent, Restzeit und Wasserlinie am Schiff, `0` aus |

Pro Instanz `bDrawDebug`, aus Blueprints `LogSinking()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Setup im ShipTest](details/setup-shiptest.md) | einbauen, Gegner und eigenes Schiff, testen, Fehlersuche |
| [Varianten](details/varianten.md) | die fünf Varianten, Ablauf, eigene anlegen |

<details>
<summary>💡 Ideen für später</summary>

- Schlagseite zur getroffenen Zone statt zufällig.
- Rumpf bricht in zwei Teile.
- Variante vom Server an alle Clients geben.

</details>
