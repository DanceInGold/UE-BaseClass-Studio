# ❤️ Lebenspunkte · Treffer und Schadensstufen

← [Lebenspunkte und Schaden](../README.md)

## Ablauf eines Treffers

```mermaid
flowchart TD
    A([ApplyPointDamage / ApplyRadialDamage]) --> U[Unreal-Schaden empfangen]
    B([ApplyZoneDamage / ApplyDamageToComponent]) --> K
    U --> K{Getroffene Komponente<br/>gehört zu einer Zone?<br/>sichtbares Mesh oder Ersatz-Kollision}
    K -- ja --> Z[Zone]
    K -- nein --> F{FallbackZone gesetzt?}
    F -- ja --> Z
    F -- nein --> C{bClosestZone?}
    C -- "ja: nächste, noch nicht zerstörte" --> Z
    C -- nein --> X([ignoriert])
    Z --> P[Panzerung nimmt ArmorAbsorption<br/>des Treffers, solange sie reicht]
    P --> H[Rest geht auf die Lebenspunkte]
    H --> S[Stufe neu bestimmen<br/>Mesh tauschen, Effekte an]
    S --> D{Lebenspunkte 0?}
    D -- ja --> R[OnZoneDestroyed<br/>aktivieren, ausblenden, abfallen]
    R --> T{Zone kritisch<br/>oder alle gewichteten zerstört?}
    T -- ja --> O[OnDeath<br/>ActivateOnDeath, Besitzer nach Zeit entfernen]

    classDef bad fill:#fee2e2,stroke:#ef4444,color:#7f1d1d
    class R,O bad
```

## Panzerung

| `ArmorAbsorption` | Wirkung |
|:-:|---|
| 1 | Panzerung schluckt alles, bis sie leer ist (klassischer Puffer) |
| 0,6 | 60 % jedes Treffers auf die Panzerung, 40 % gleich auf die Lebenspunkte |
| 0 | Panzerung wirkt nicht |

## Schadensstufen

Stufen stehen pro Zone von leicht nach schwer. Aktiv ist die letzte, deren Schwellen erreicht sind. Schwellen sind Anteile (0 bis 1), so passen sie weiter, wenn sich `MaxHealth` ändert.

**Beispiel Rumpf**, `MaxHealth` 1000, `MaxArmor` 300, kritisch:

| # | `HealthRatioAtOrBelow` | `ArmorRatioAtOrBelow` | `Mesh` | `Effects` | `ActivateComponents` |
|:-:|:-:|:-:|---|---|---|
| 0 | 1,0 | 0,0 | `SM_Hull_Scratched` | | |
| 1 | 0,6 | 1,0 | `SM_Hull_Damaged` | `BP_FX_Smoke` | |
| 2 | 0,25 | 1,0 | `SM_Hull_Wrecked` | `BP_FX_Fire` | `Alarm_Sound` |

Dazu an der Zone `ActivateOnDestroyed` = `Sinking` und im Blueprint eine Sinken-Komponente namens `Sinking` mit *Auto Activate* aus.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Intakt
    Intakt --> Zerkratzt: Panzerung 0 %
    Zerkratzt --> Beschädigt: Leben ≤ 60 %
    Beschädigt --> Wrack: Leben ≤ 25 %
    Wrack --> Zerstört: Leben 0
    Zerstört --> [*]: kritisch → OnDeath
    Wrack --> Beschädigt: Reparatur
    Beschädigt --> Zerkratzt: Reparatur
```

| Regel | |
|---|---|
| Stufe ohne Mesh | das Mesh der Stufe davor bleibt |
| Stufe übersprungen | Effekte aller Stufen dazwischen starten trotzdem |
| Reparatur | Effekte der verlassenen Stufen aus, Mesh zurück |

## Effekte

Jeder Effekt ist ein Blueprint-Actor, siehe [Effekte](../../_gemeinsam/effekte.md).

| Liste | Startet | Endet |
|---|---|---|
| `Effects` an der Stufe | Stufe erreicht, am Mesh der Zone | Reparatur, klingt `EffectLingerTime` aus |
| `EffectsOnDestroyed` an der Zone | Zone zerstört, am Mesh der Zone | Reparatur |
| `EffectsOnDeath` (*Health › Death*) | Besitzer ausgefallen, an seiner Wurzel | Reparatur |

Mit `EffectActorLifeSpan` 0 läuft ein Effekt, solange die Stufe gilt. Wird der Besitzer entfernt (`DestroyOwnerAfter`), laufen Effekte mit Laufzeit zu Ende, die anderen klingen aus.

### Komponenten per Name

`ActivateComponents`, `ActivateOnDestroyed` und `ActivateOnDeath` bleiben für alles, was kein Effekt ist, z. B. eine Sinken-Komponente oder ein Alarm: *Auto Activate* aus, Namen eintragen, im Blueprint kommt *On Component Activated*. Bestehende Einträge mit Niagara-Komponenten funktionieren weiter.

## Was wo passiert

| Schritt | Wo |
|---|---|
| Klasse mit Zonen-Logik, Structs, Events | **App** |
| Meshes auslesen, Zonen anlegen | **Editor**, Knopf *Create Zones From Meshes* |
| Leben, Panzerung, Stufen, Kollisionsmesh | **Editor**, pro Blueprint im Details-Panel |
| Ersatz-Kollision anlegen | **Laufzeit**, BeginPlay |
| Mesh tauschen, Effekte, Reaktionen | **Laufzeit**, auf Server und Clients |

Der Generator kennt die Meshes eines Blueprints bewusst nicht: dieselbe Klasse soll in jedem Schiff funktionieren.
