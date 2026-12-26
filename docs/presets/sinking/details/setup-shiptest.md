# 🌊 Sinken · Setup im ShipTest

← [Sinken](../README.md) · [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md)

**Voraussetzung:** `BP_Ship` mit [Lebenspunkten](../../health/details/setup-shiptest.md), Zone `Hull` mit `bCritical`.

## 1. Einbauen

| # | Was |
|:-:|---|
| 1 | Preset *Sinken* in der App wählen, Klasse schreiben, bauen |
| 2 | `BP_Ship` öffnen, *Add* > `SinkingComponent`. Mehr ist nicht nötig |
| 3 | `SinkDuration` einstellen, z. B. 90 s |
| 4 | Liegt das Wasser nicht auf Höhe 0: `WaterHeight` |

`ActivateOnDeath` an den Lebenspunkten bleibt leer, die Komponente merkt den Tod selbst.

## 2. Gegner und eigenes Schiff

| | Gegner | Eigenes Schiff |
|---|---|---|
| `WhenSunk` | *Destroy* | *Stay*, sonst verschwindet der Spieler mit |
| `SwitchOff` | leer, Türme der KI schalten selbst ab | Namen der Türme, falls sie ausgehen sollen |
| `SinkDuration` | kürzer, z. B. 60 s | länger, z. B. 180 s |
| danach | Spawner füllt auf | Event `OnSunk` für den Game-Over-Bildschirm |

`DestroyOwnerAfter` an den Lebenspunkten auf −1 lassen, sonst verschwindet das Schiff mitten im Sinken.

## 3. Testen

| Schritt | Erwartung |
|---|---|
| `bcs.Sinking.List` | *floats*, darunter *switches off* mit Buoyancy und Schiffsbewegung |
| `bcs.Sinking.Start Capsize 20` | Schiff kentert und ist nach 20 s ganz unter Wasser |
| `bcs.Sinking.Refloat` | schwimmt wieder und lässt sich fahren |
| dasselbe mit `BowFirst`, `SternFirst`, `OnSide`, `Upright` | jede sieht anders aus |
| in Fahrt `bcs.ShipHealth.Kill Hull` | sinkt von selbst, läuft dabei aus, kein Ruck am Anfang |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Schiff sinkt nach dem Treffer nicht | `bcs.Sinking.List`: steht hinter *health field* *false or missing*, ist keine zerstörte Zone `bCritical` |
| springt am Anfang oder dreht sich um einen Punkt über oder unter Wasser | `WaterHeight` passt nicht zur Höhe des Ozeans |
| ist am Ende noch zu sehen | hohe Wellen: `SunkDepth` größer |
| verschwindet zu früh | `DestroyOwnerAfter` an den Lebenspunkten auf −1 |
| zappelt beim Sinken | etwas anderes bewegt den Rumpf noch. Komponente in `SwitchOff` eintragen |
| sinkt durch den Meeresboden | gewollt, der Boden wird nicht geprüft. In flachem Wasser `SunkDepth` klein halten |
