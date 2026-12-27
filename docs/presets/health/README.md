# ❤️ Lebenspunkte und Schaden

> Gibt jedem Mesh eines Blueprints eigene Lebenspunkte, Panzerung und Schadensstufen. Fällt ein Teil oder das Ganze, lösen Reaktionen aus.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `health` | Actor Component | `HealthComponent` | `Health` | 🟢 | – |

🟢 Zustand aller Zonen repliziert, Schaden rechnet nur der Server, jeder Client tauscht Meshes selbst. Reparatur vom Client braucht noch einen Server-RPC.

## Was es macht

- **Trefferzonen:** pro Mesh eine Zone mit `MaxHealth`, Gewicht und *kritisch*. Meshes ohne Zone nehmen keinen Schaden.
- **Panzerung:** schluckt einen Anteil jedes Treffers, solange sie reicht.
- **Schadensstufen:** Mesh tauschen, [Effekte](../_gemeinsam/effekte.md) wie Rauch und Feuer, Alarm je nach Lebenspunkten.
- **Zerstörung:** Teile ausblenden, abfallen lassen, Komponenten aktivieren (z. B. Sinken), Besitzer entfernen.
- **Unreal-Schaden:** nimmt `ApplyPointDamage` und `ApplyRadialDamage` an.

- **Für Gegner:** ein Häkchen `bBelongsToAI`, dann kosten Treffer deines Turms immer Lebenspunkte.

## So funktioniert es

```mermaid
flowchart LR
    A([Treffer]) --> Z{Mesh hat<br/>eine Zone?}
    Z -- nein --> FB[FallbackZone, sonst<br/>nächste Zone am Einschlag] --> P
    Z -- ja --> P[Panzerung nimmt<br/>ArmorAbsorption]
    P --> H[Rest auf<br/>Lebenspunkte]
    H --> S[Stufe:<br/>Mesh, Effekte]
    S --> D{0?}
    D -- ja --> R[OnZoneDestroyed]
    R --> T{kritisch oder<br/>alle zerstört?}
    T -- ja --> O[OnDeath]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef bad fill:#fee2e2,stroke:#ef4444,color:#7f1d1d
    class Z,FB,P,H,S,D,T s
    class R,O bad
```

`GetHealthRatio` ist der gewichtete Mittelwert aller Zonen mit `Weight > 0`. Tot ist der Besitzer, sobald eine kritische Zone oder alle gewichteten Zonen zerstört sind. Ablauf und Stufen im Detail: [Treffer und Schadensstufen](details/treffer-und-stufen.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((❤️ Lebenspunkte))
    me -- "HealthRatio, bDead" --> cont[🪟 Terminal-Inhalt<br/>HELM, Live-Status, Werteliste]
    me -- "HealthRatio, bDead" --> disp[📟 Anzeige]
    me -- "bDead: Absturz" --> air[✈️ Flugzeug]
    me -- "bDead: fällt weg" --> det[📡 Erfassungssystem]
    me -- bDead --> sink[🌊 Sinken]
    tur[🗼 Turmsystem] -. "Projektil mit<br/>Unreal-Schaden" .-> me
    me <-- "Zonen, Schutz" --> mm[⚓ Hauptmenü]
    cd[💥 Schaden bei<br/>Berührung] -- "Teil, Basisschaden" --> me
    me -. "ersetzt den Baustein<br/>Schaden sys_health" .-x sys[Systembasis]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class cont,disp,cd,mm,air,det,sink partner
    class tur,sys optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🪟 Terminal-Inhalt](../terminal_content/README.md) | HELM-Zeile `SYS`, Live-Status, Werteliste lesen `HealthRatio`, `bDead` | `DamagedBelow` am Live-Status |
| [📟 Anzeige](../display/README.md) | Werte in Textfelder | Quelle in der App |
| [🌊 Sinken](../sinking/README.md) | kritische Zone zerstört: das Schiff geht unter | `bCritical` an der Zone, `DestroyOwnerAfter` auf −1 |
| [🗼 Turmsystem](../turret/README.md) | Projektile, die Unreal-Schaden auslösen, treffen die Zonen | `bBelongsToAI` am Gegner. Treffer ohne eigene Zone zählen für die nächste (`bClosestZone`) |
| [💥 Schaden bei Berührung](../contact_damage/README.md) | wer dieses Schiff berührt, macht Schaden. Die Zone wird hier bestimmt, mit *Unreal-Schaden empfangen* auch für Teile ohne Zone | `FallbackZone`, `bClosestZone` |
| [⚓ Hauptmenü](../main_menu/README.md) | speichert Leben und Panzerung jeder Zone. Mit dem Tag `BcsProtected` am Besitzer nimmt er keinen Schaden, das Menü setzt ihn, solange es offen ist | nichts |
| [🧠 KI für Schiffe](../ship_ai/README.md) | flieht je nach `HealthRatio`, steht bei `bDead` | `FleeBelowHealth` an der KI |
| [✈️ Flugzeug](../aircraft/README.md) | kritische Zone zerstört: es [stürzt ab](../aircraft/details/absturz.md) | `bCritical` an der Zone |
| [📡 Erfassungssystem](../detection/README.md) | bei `bDead` wird der Besitzer [nicht mehr erfasst](../detection/details/ausgabe-und-auswahl.md#zerstörte-actors) | `bCritical` an der Zone, `bIgnoreDestroyed` am Erfassungssystem |
| [Systembasis](../_gemeinsam/bausteine.md#systembasis) | verträgt sich nicht mit *Schaden* `sys_health`, die Zonen ersetzen ihn | – |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Trefferzonen und Lebenspunkte** `h_zones` | ✓ | `Zones`, Knopf *Create Zones From Meshes*, `ApplyZoneDamage`, `ApplyDamageToComponent`, `GetHealthRatio`, `IsDead`, `bBelongsToAI`, `SetBelongsToAI`, `StopEffects`, `GetSaveState`, `RestoreSaveState`, `CanSaveGame`, Events `OnZoneDamaged`, `OnZoneDestroyed`, `OnDeath` |
| **Panzerung** `h_armor` | ✓ | pro Zone `MaxArmor`, `ArmorAbsorption`, `GetZoneArmorRatio` |
| **Schadensstufen mit Mesh-Tausch** `h_stages` | ✓ | pro Zone `Stages` mit `Mesh`, `Effects`, `ActivateComponents`, Event `OnZoneStageChanged` |
| **Ersatz-Kollision** `h_collision` | | pro Zone `CollisionMesh`, unsichtbare Kollision zur Laufzeit |
| **Reaktionen bei Zerstörung** `h_death` | ✓ | pro Zone `EffectsOnDestroyed`, `ActivateOnDestroyed`, `bHideOnDestroyed`, `bDetachOnDestroyed`. `EffectsOnDeath`, `ActivateOnDeath`, `DestroyOwnerAfter` |
| **Unreal-Schaden empfangen** `h_ue_damage` | ✓ | `ApplyPointDamage`, `ApplyRadialDamage`, `FallbackZone`, `bClosestZone` |
| **Reparatur** `h_repair` | | `RepairZone`, `RepairAll` |
| **Debug und Konsolenbefehle** `h_debug` | ✓ | Anzeige an jedem Mesh, Treffer im Log. `LogZones`, `LogEffects` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| festlegen, was getroffen werden kann | eine Zone pro Mesh, Knopf *Create Zones From Meshes* | *Health* › `Zones` |
| Lebenspunkte eines Teils | `MaxHealth` (100) | Zone |
| Teil zählt mehr oder gar nicht zum Ganzen | `Weight` (1, 0 = zählt nicht) | Zone |
| Teil zerstört = alles zerstört | `bCritical` | Zone |
| Panzerung | `MaxArmor`, `ArmorAbsorption` (0 bis 1) | Zone |
| Schadensbilder | `Stages`: Schwelle, `Mesh`, `Effects`, `ActivateComponents` | Zone |
| was beim Zerstören passiert | `EffectsOnDestroyed`, `ActivateOnDestroyed`, `bHideOnDestroyed`, `bDetachOnDestroyed` | Zone |
| was beim Tod passiert | `EffectsOnDeath`, `ActivateOnDeath`, `DestroyOwnerAfter` (−1 = nie) | *Health › Death* |
| Treffer ohne Zone immer auf dieselbe Zone | `FallbackZone` | *Health* |
| Treffer ohne Zone ignorieren | `bClosestZone` (an) aus, `FallbackZone` leer. An: sie zählen für die nächste Zone, die noch nicht zerstört ist | *Health* |
| Lebenspunkte gehören zur Gegner-KI | `bBelongsToAI` (aus) an, siehe [Turm für die KI](../turret/details/ki.md#treffer-auf-den-gegner) | *Health › AI* |
| vereinfachte Trefferform | `CollisionMesh` | Zone |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Health.List [Filter]` | alle Zonen: Leben, Panzerung, Stufe, zerstört, kritisch, Gewicht. Nicht gefundene Meshes sind markiert |
| `bcs.Health.Damage <Zone> <Menge> [Filter]` | Schaden auf eine Zone, z. B. `bcs.Health.Damage Hull 250` |
| `bcs.Health.Kill [Zone\|*] [Filter]` | Zone oder alle zerstören, zum Testen von Sinken und Tod |
| `bcs.Health.Repair [Filter]` | alles auf voll (mit *Reparatur*) |
| `bcs.Health.AI <0\|1> [Filter]` | gehört zur Gegner-KI oder nicht, ohne den Blueprint zu ändern |
| `bcs.Health.Effects [Filter]` | laufende Effekte mit Zone, Stufe und Nachlaufzeit |
| `bcs.Health.StopEffects [Filter]` | laufende Effekte stoppen, sie klingen aus |
| `bcs.Health.Enable <0\|1>` | aus: Schaden wird ignoriert |
| `bcs.Health.Debug 1` | Name, Leben, Panzerung, Stufe über jedem Mesh (grün, kritisch orange, zerstört rot), Treffer im Log |

Pro Instanz `bDebugHealth`, aus Blueprints `LogZones()` und `LogEffects()`. Nicht in Shipping-Builds. Schaden aus der Konsole wirkt nur mit Authority (Standalone, Listen-Server).

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Setup im ShipTest](details/setup-shiptest.md) | Zonen für das Testschiff, Rumpf kritisch, testen |
| [Treffer und Schadensstufen](details/treffer-und-stufen.md) | Panzerung, Stufen-Beispiel, Effekte |
| [Grenzen](details/grenzen.md) | was generiert wird und was im Editor passiert, was noch nicht geht |

<details>
<summary>💡 Ideen für später</summary>

- Meshes des Blueprints schon in der App zeigen und Zonen dort vorbereiten.
- Skeletal Meshes mit Zonen pro Bone, Instanced Static Meshes pro Instanz.
- Schadensarten als Multiplikator pro Zone über `UDamageType`.
- Überlauf auf eine Eltern-Zone, Reparatur über Zeit, Einschusslöcher als Event.
- Server-RPC für Reparatur.

</details>
