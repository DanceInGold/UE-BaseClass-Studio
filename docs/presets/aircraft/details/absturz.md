# Absturz

[← Flugzeug](../README.md)

Baustein *Flugzeug: Absturz* `ac_crash`, in der Standardauswahl. Bei einer schon angelegten Flugzeug-Klasse in der App anhaken und die Klasse neu schreiben.

```mermaid
flowchart LR
    T([Treffer]) --> Z["Lebenspunkte:<br/>kritische Zone zerstört"] -- bDead --> C["Flugbahn aus<br/>Phase Crashing"]
    H([StartCrash]) --> C
    C --> F["fällt mit seinem Schwung,<br/>Nase voran, rollt"]
    F -- Boden, Schiff --> G["ImpactEffects<br/>Wrack bleibt liegen"]
    F -- Wasser --> W["WaterImpactEffects<br/>Wrack versinkt"]
    G --> X(["weg nach<br/>WreckLifeSpan"])
    W --> X

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef bad fill:#fee2e2,stroke:#ef4444,color:#7f1d1d
    class Z,F s
    class C,G,W bad
```

## Einrichten

| # | Schritt |
|:-:|---|
| 1 | [Lebenspunkte](../../health/README.md)-Component in den Flugzeug-Blueprint, *Create Zones From Meshes* |
| 2 | An der Zone, deren Verlust zum Absturz führt, `bCritical` an, z. B. Rumpf oder Triebwerk |
| 3 | `DestroyOwnerAfter` auf −1 lassen, sonst verschwindet das Flugzeug mitten im Fall |
| 4 | `ImpactEffects` am Flugzeug eintragen, z. B. eine Explosion. Rauch beim Fallen: `EffectsOnDeath` an den Lebenspunkten |
| 5 | Testen: `bcs.Aircraft.Crash` oder `bcs.Health.Kill <Zone>` im Flug |

Sind alle gewichteten Zonen zerstört, stürzt es auch ohne kritische Zone ab.

## Einstellungen

Alle unter *Aircraft › Crash*.

| Ich will … | Einstellung |
|---|---|
| nur von Hand abstürzen lassen | `bCrashOnDeath` aus (an), dann `StartCrash()` |
| schneller oder langsamer fallen | `CrashGravity` (980 cm/s²), `MaxFallSpeed` (8000 cm/s) |
| weiter nach vorn oder steiler fallen | `CrashDrag` (0,1 = verliert 10 % Vorwärtstempo pro Sekunde, 0 = keins) |
| mehr rollen, Seite ist Zufall | `CrashRollRate` (40 °/s) |
| Helikopter, der sich um sich selbst dreht | `CrashYawRate` (10 °/s) hoch, `CrashRollRate` 0 |
| Nase schneller nach unten | `CrashNoseRate` (25 °/s), nur mit `bPitchWithFlightPath` |
| Wasseroberfläche | `WaterHeight` (0 cm), ohne Wasser im Level `bCrashIntoWater` aus (an) |
| Wrack schneller versinken lassen | `WreckSinkSpeed` (200 cm/s, 0 = bleibt oben) |
| Effekte am Einschlag | `ImpactEffects`, im Wasser `WaterImpactEffects` (leer = `ImpactEffects`), siehe [Effekte](../../_gemeinsam/effekte.md) |
| Wrack länger liegen lassen | `WreckLifeSpan` (30 s, 0 = bleibt) |

## Gut zu wissen

| Thema | |
|---|---|
| Auf einem Schiff | das Wrack hängt am getroffenen Teil und fährt mit |
| Geparkt oder am Boden | es bleibt am Boden, Effekte und Wrack-Zeit laufen sofort |
| Tower und Flugzeugliste | zeigen *crashing*. Nach dem Einschlag ist der Flug fertig und die Zielbahn frei |
| Reparatur | im Fall hält sie nichts mehr auf. Danach startet `StartFlight` das Wrack wieder als ganzes Flugzeug |
| Multiplayer | der Server rechnet, Clients sehen die Bewegung. Einschlag-Effekte nur mit *Replicates* **an** im Effekt-Blueprint |

## Fehlersuche

| Problem | Prüfen |
|---|---|
| fliegt nach dem Treffer weiter | `bcs.Aircraft.List`, Zeile *crash*: *found 0* = keine Lebenspunkte am Flugzeug, *dead 0* = Zone noch nicht zerstört oder nicht `bCritical` |
| fällt durch den Boden | Boden braucht Kollision, die *Visibility* blockt |
| hält unter oder über dem Wasser | `WaterHeight` an das Level anpassen |
| Wrack schwimmt statt zu versinken | das Wasser-Mesh blockt *Visibility* und zählt als Boden: Kollision dort aus |
| Wrack steckt im Boden | `GroundOffset` (*Aircraft › Landing*) = Höhe der Wurzel über dem Boden |
