# Preset: Lebenspunkte und Schaden

Ein Health-Component, das man in einen Blueprint steckt (Schiff, Station, Fahrzeug) und das jedem Mesh dieses Blueprints eigene Lebenspunkte, Panzerung und Schadensstufen geben kann. Meshes ohne Zone gehören nicht dazu und nehmen keinen Schaden. Fällt ein Mesh oder das Ganze auf 0, lösen Reaktionen aus, zum Beispiel „Rumpf zerstört → Sinken-Component aktivieren“.

- **Standard-Grundtyp:** Actor Component (keine eigene Position, arbeitet mit den Meshes des Besitzers)
- **Empfohlene Bausteine:** keine. *Replikation* ergänzen, falls später Multiplayer kommt
- **Multiplayer:** 🟢 ja. Der Zustand aller Zonen wird repliziert, Schaden rechnet nur der Server, jeder Client tauscht Meshes und startet Effekte selbst. Einzige Lücke: *Reparatur* vom Client aus braucht einen Server-RPC (🟡).
- **Typische Leser:** HUD (Anzeige) liest `HealthRatio` und `bDead`, eine KI (Entscheidung) z. B. „fliehen unter 30 %“
- **Verträgt sich nicht mit:** dem Systembaustein *Schaden* `sys_health`. Das Health-Component ersetzt ihn mit Zonen.

## Funktionen

| Baustein | Std. | Benötigt | Pro Zone (im Details-Panel) | Am Component | Funktionen und Events |
|---|---|---|---|---|---|
| **Trefferzonen und Lebenspunkte** `h_zones` | ✓ | | `MeshComponent` (Dropdown), `MaxHealth`, `Weight`, `bCritical` | `Zones`, Knopf *Create Zones From Meshes* | `ApplyZoneDamage`, `ApplyDamageToComponent`, `GetZoneState`, `GetZoneHealthRatio`, `GetHealthRatio`, `IsDead`, Events `OnZoneDamaged`, `OnZoneDestroyed`, `OnDeath`. Ausgaben `HealthRatio`, `bDead` |
| **Panzerung** `h_armor` | ✓ | Zonen | `MaxArmor`, `ArmorAbsorption` (0 bis 1) | | `GetZoneArmorRatio` |
| **Schadensstufen mit Mesh-Tausch** `h_stages` | ✓ | Zonen | `Stages`: je Stufe Schwelle in %, optional Panzerungs-Schwelle, `Mesh`, `ActivateComponents` | | Event `OnZoneStageChanged` |
| **Ersatz-Kollision** `h_collision` | | Zonen | `CollisionMesh` | | legt beim Start eine unsichtbare Kollision an |
| **Reaktionen bei Zerstörung** `h_death` | ✓ | Zonen | `ActivateOnDestroyed`, `bHideOnDestroyed`, `bDetachOnDestroyed` | `ActivateOnDeath`, `DestroyOwnerAfter` (s) | |
| **Unreal-Schaden empfangen** `h_ue_damage` | ✓ | Zonen | | `FallbackZone` | reagiert auf `ApplyPointDamage` und `ApplyRadialDamage` |
| **Reparatur** `h_repair` | | Zonen | | | `RepairZone`, `RepairAll` |
| **Debug und Konsolenbefehle** `h_debug` | ✓ | Zonen | | `bDebugHealth` | `LogZones`, Konsolenbefehle `bcs.<Kurzname>.*`, Anzeige an jedem Mesh. Nicht in Shipping-Builds |

Parameter in der App: Lebenspunkte und Panzerung, mit denen neue Zonen starten, der Panzerungs-Anteil und die Zeit bis zum Entfernen des Besitzers. Alles andere stellt man pro Blueprint im Unreal-Editor ein.

## Was wo passiert

Ehrlich getrennt, weil der Generator die Meshes eines Blueprints nicht kennen kann und auch nicht soll: dieselbe Klasse soll in jedem Schiff funktionieren.

| Schritt | Wo | Wie |
|---|---|---|
| Klasse mit Zonen-Logik, Structs, Events | **Generator** (App) | wie jedes Preset, Funktionen an- und abwählen |
| Meshes des Blueprints auslesen | **Unreal-Editor** | Knopf *Create Zones From Meshes* am Component legt für jedes Static Mesh eine Zone an. Das Feld `MeshComponent` jeder Zone ist ein Dropdown mit den Mesh-Namen |
| Lebenspunkte, Panzerung, Stufen-Meshes, Kollisionsmesh zuordnen | **Unreal-Editor** | im Details-Panel des Components, pro Blueprint |
| Mesh gehört nicht dazu | **Unreal-Editor** | einfach keine Zone dafür anlegen bzw. die Zone löschen |
| Ersatz-Kollision anlegen | **Laufzeit** (BeginPlay) | unsichtbare Static-Mesh-Komponente am sichtbaren Mesh, dessen Kollision wird abgeschaltet |
| Mesh tauschen, Effekte starten, Reaktionen | **Laufzeit** (bei Schaden) | auf Server und Clients aus dem Zonen-Zustand |

## Ablauf eines Treffers

```mermaid
flowchart TD
    A([ApplyPointDamage / ApplyRadialDamage]) --> U[Unreal-Schaden empfangen]
    B([ApplyZoneDamage oder ApplyDamageToComponent<br/>aus Blueprint]) --> Z
    U --> K{Getroffene Komponente<br/>gehört zu einer Zone?<br/>sichtbares Mesh oder Ersatz-Kollision}
    K -- ja --> Z[Zone]
    K -- nein --> F{FallbackZone gesetzt?}
    F -- ja --> Z
    F -- nein --> X([ignoriert])
    Z --> P[Panzerung nimmt ArmorAbsorption<br/>des Treffers, solange sie reicht]
    P --> H[Rest geht auf die Lebenspunkte]
    H --> S[Stufe neu bestimmen<br/>Mesh tauschen, Effekte an]
    S --> D{Lebenspunkte 0?}
    D -- ja --> R[OnZoneDestroyed<br/>Komponenten aktivieren, ausblenden oder abfallen]
    R --> T{Zone kritisch<br/>oder alle gewichteten Zonen zerstört?}
    T -- ja --> O[OnDeath<br/>ActivateOnDeath, Besitzer nach Zeit entfernen]
```

**Panzerung:** `ArmorAbsorption = 1` heißt, die Panzerung schluckt alles, bis sie leer ist (klassischer Puffer). `0.6` heißt, 60 % eines Treffers gehen auf die Panzerung und 40 % schon durch auf die Lebenspunkte.

**Gesamt-Leben:** `GetHealthRatio` ist der gewichtete Mittelwert aller Zonen mit `Weight > 0`. Tot ist der Besitzer, sobald eine Zone mit `bCritical` zerstört ist oder alle Zonen mit Gewicht zerstört sind.

## Schadensstufen

Stufen stehen pro Zone von leicht nach schwer in der Liste. Aktiv ist die letzte, deren Schwellen erreicht sind. Schwellen sind Prozentwerte (0 bis 1), damit sie weiter passen, wenn man später die Lebenspunkte ändert.

Beispiel Rumpf eines Schiffs, `MaxHealth = 1000`, `MaxArmor = 300`, kritisch:

| # | `HealthRatioAtOrBelow` | `ArmorRatioAtOrBelow` | `Mesh` | `ActivateComponents` |
|---|---|---|---|---|
| 0 | 1.0 | 0.0 | `SM_Hull_Scratched` | |
| 1 | 0.6 | 1.0 | `SM_Hull_Damaged` | `Smoke_Hull` |
| 2 | 0.25 | 1.0 | `SM_Hull_Wrecked` | `Fire_Hull`, `Alarm_Sound` |

Stufe 0 greift, sobald die Panzerung weg ist, auch wenn die Lebenspunkte noch voll sind. Dazu bei der Zone `ActivateOnDestroyed = Sinking` und im Blueprint ein Sinken-Component mit Namen `Sinking`, bei dem *Auto Activate* aus ist.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Intakt
    Intakt --> Zerkratzt: Panzerung 0 %
    Zerkratzt --> Beschädigt: Leben ≤ 60 %
    Beschädigt --> Wrack: Leben ≤ 25 %
    Wrack --> Zerstört: Leben 0
    Zerstört --> [*]: OnZoneDestroyed, kritisch → OnDeath
    Wrack --> Beschädigt: Reparatur
    Beschädigt --> Zerkratzt: Reparatur
```

Hat eine Stufe kein Mesh, bleibt das Mesh der Stufe davor. Wird eine Stufe übersprungen (großer Treffer), starten trotzdem die Effekte aller dazwischen. Reparatur schaltet die Effekte der verlassenen Stufen wieder ab und setzt das Mesh zurück.

**Effekte und Sound** laufen bewusst über „Komponenten per Name aktivieren“: Niagara-System, Audio-Component oder Licht in den Blueprint legen, *Auto Activate* aus, Namen in die Stufe eintragen. So braucht das generierte Modul keine Abhängigkeit auf Niagara, und die Effekte sitzen schon an der richtigen Stelle. Dasselbe gilt für eigene Components wie Sinken: Sie bekommen `Activate`, ihr Tick läuft erst dann, und im Blueprint gibt es das Event *On Component Activated*.

## Debuggen und Testen zur Laufzeit

Mit `h_debug` (Standard an) lässt sich alles im laufenden Spiel über die Konsole (Taste `^` bzw. `` ` ``) prüfen, ohne Blueprint-Code. `<Kurzname>` ist der Klassenname ohne `Component`, bei `HealthComponent` also `Health`. Der optionale Filter schränkt auf Besitzer ein, deren Name den Text enthält.

| Befehl | Wirkung |
|---|---|
| `bcs.Health.List [Filter]` | schreibt alle Zonen mit Leben, Panzerung, Stufe, zerstört, kritisch und Gewicht ins Output Log. Zonen, deren Mesh nicht gefunden wurde, sind markiert |
| `bcs.Health.Damage <Zone> <Menge> [Filter]` | Schaden auf eine Zone, z. B. `bcs.Health.Damage Hull 250 Frigate` |
| `bcs.Health.Kill [Zone] [Filter]` | zerstört eine Zone, ohne Angabe oder mit `*` alle. Zum Testen von Sinken und Tod |
| `bcs.Health.Repair [Filter]` | alles auf voll (nur mit Baustein *Reparatur*) |
| `bcs.Health.Debug 1` | Anzeige für alle: Name, Leben, Panzerung und Stufe über jedem Zonen-Mesh (grün, kritisch orange, zerstört rot), dazu jeder Treffer im Output Log. `0` schaltet ab |

Pro Instanz gibt es dasselbe über das Häkchen `bDebugHealth` im Details-Panel, aus Blueprints über `LogZones`. Befehle, CVar und Anzeige werden in Shipping-Builds nicht mitgebaut. Schaden aus der Konsole wirkt nur, wo der Rechner Authority hat (Standalone, Listen-Server).

## Einrichten im Unreal-Editor

1. Klasse mit dem Preset erzeugen, Projekt bauen, Component in den Blueprint ziehen.
2. Component auswählen, im Details-Panel *Create Zones From Meshes* klicken. Für jedes Static Mesh entsteht eine Zone. Zonen für Meshes, die nicht dazugehören, wieder löschen.
3. Pro Zone Lebenspunkte, Panzerung, kritisch und Gewicht setzen, Stufen und optional ein Kollisionsmesh eintragen.
4. Blueprint kompilieren und speichern.

## Grenzen und was in Unreal zu prüfen ist

Generator, Snapshots und die Syntaxprüfung gegen die Unreal-Stubs laufen in CI. Folgendes geht erst in einem echten Unreal 5.8 zu prüfen und ist noch nicht im Editor getestet:

- **Dropdown und Knopf im Blueprint-Editor.** Beides liest die Komponenten im Blueprint-Editor aus dem Construction Script (`SimpleConstructionScript`) und bei platzierten Instanzen direkt vom Besitzer. Falls das Dropdown im Blueprint-Editor leer bleibt, kann man den Namen auch eintippen, er muss nur dem Komponenten-Namen entsprechen.
- **Mobility:** Mesh-Tausch und Abfallen gehen nur mit beweglichen Komponenten. Das Component stellt Zonen-Meshes beim Start auf *Movable*. Ist ein Mesh in der Hierarchie unter einem statischen Mesh, warnt Unreal.
- **Ersatz-Kollision und Physik:** Simuliert das sichtbare Mesh Physik (z. B. ein physikalischer Schiffsrumpf als Root), bleibt dessen eigene Kollision, weil der Physik-Körper sie braucht. Dann die vereinfachte Kollision direkt im Static-Mesh-Asset einstellen.
- **Nur Static Meshes.** Skeletal Meshes und Instanced Static Meshes sind noch nicht dabei.
- **Abgefallene Teile** kommen bei Reparatur nicht zurück an ihren Platz, ausgeblendete schon.
- `OnZoneDamaged` kommt mit Replikation nur auf dem Server. Stufen, Zerstörung und Tod kommen auch auf Clients.

## Ideen für später

- Meshes des Blueprints schon in der App anzeigen und Zonen dort vorbereiten. Braucht das Plugin aus Meilenstein 2 und einen Befehl, der das Construction Script eines Blueprints liest und Werte in den Component-Template schreibt.
- Skeletal Meshes mit Zonen pro Bone, Instanced Static Meshes pro Instanz.
- Schadensarten (kinetisch, Energie, explosiv) als Multiplikator pro Zone über `UDamageType`.
- Schaden auf eine Eltern-Zone weiterreichen, wenn eine Zone zerstört ist (Überlauf).
- Reparatur über Zeit, Reparatur nur bis zu einer Stufe, Kosten.
- Trefferpunkt-genaue Effekte (Einschussloch an `HitLocation`) als Event.
- Speichern und Laden des Zonen-Zustands.
- Server-RPC für Reparatur und Schaden vom Client, sobald es den allgemeinen Baustein „Server-Aufrufe“ gibt.
