# 🚢 Schiffsbewegung · Fahrmodell und Wasserlage

← [Schiffsbewegung](../README.md)

## Das Modell

| Größe | Formel | Bedeutung |
|---|---|---|
| Schubbeschleunigung | `A = 1,472 · Vmax / AccelerationTime` | bei voller Maschine nach `AccelerationTime` 90 % der Höchstfahrt |
| Widerstand | `k = A / Vmax²` | quadratisch mit der Fahrt |
| Ziel-Drehrate | `Ruderanteil · Fahrt / (Drehkreis / 2)` | der Rumpf folgt ihr mit `YawResponseTime` |
| Krängung | folgt der Fliehbeschleunigung | bis `MaxHeelAngle`, Richtung `HeelDirection` |

Standard für 150 m, 9500 t, 35 kn: 100 s bis 90 % Fahrt, Maschine 20 s hoch und 10 s herunter, Ruder 35° mit 5 °/s, Drehkreis 675 m, Drehträgheit 6 s, Krängung bis 6° in die Kurve. Zum Vergleich: Eine echte Fregatte dieser Größe dreht bei 30 kn mit Hartruder einen Kreis von 4 bis 5 Schiffslängen und krängt 4 bis 8°.

## Alle Regler

| Einstellung | Standard | Kategorie | Was sie tut |
|---|---|---|---|
| `MaxSpeedKnots` | 35 | *Ship › Engine* | Höchstfahrt in Knoten |
| `AccelerationTime` | 100 s | *Ship › Engine* | Zeit bis 90 % Höchstfahrt bei voller Maschine |
| `EngineSpoolUpTime` / `EngineSpoolDownTime` | 20 s / 10 s | *Ship › Engine* | Maschine von 0 auf 100 % bzw. zurück |
| `ThrottleChangeRate` | 0,25/s | *Ship › Engine* | wie schnell der Hebel per Taste wandert |
| `ReverseThrustRatio` | 0,2 | *Ship › Engine* | Rückwärtsschub als Anteil |
| `CoastDrag` | 0,004 | *Ship › Hull* | zusätzliches Auslaufen |
| `LateralDrag` | 30 | *Ship › Hull* | Seitenwiderstand gegen Abdriften |
| `TurnSpeedLoss` | 0,8 | *Ship › Hull* | Fahrtverlust in der Kurve |
| `MoveMode` | Auto | *Ship › Hull* | Physics, wenn der Rumpf simuliert, sonst Kinematic |
| `MassTons`, `bApplyMassToBody` | 9500, aus | *Ship › Hull* | Masse auf den Rumpf schreiben |
| `MaxRudderAngle` | 35° | *Ship › Rudder* | Hartruder |
| `RudderRate` | 5 °/s | *Ship › Rudder* | wie schnell das Ruder dreht |
| `RudderInputMode` | Incremental | *Ship › Rudder* | A/D verstellt und bleibt. *Hold* federt zurück |
| `TurningCircleDiameter` | 675 m | *Ship › Rudder* | Drehkreis bei Hartruder |
| `YawResponseTime` | 6 s | *Ship › Rudder* | wie träge der Bug reagiert |
| `LowSpeedSteering` | 0,15 | *Ship › Rudder* | Restlenkung bei wenig Fahrt |
| `MaxHeelAngle` | 6° | *Ship › Heel* | größte Krängung |
| `HeelDirection` | IntoTurn | *Ship › Heel* | *OutOfTurn* legt nach außen, wie viele echte Verdränger |
| `HeelResponseTime` | 4 s | *Ship › Heel* | wie schnell sich die Krängung aufbaut |

## Fahrgefühl einstellen

| Wunsch | Regler |
|---|---|
| Motor dreht schneller hoch | `EngineSpoolUpTime` ↓ |
| schneller Fahrt aufnehmen | `AccelerationTime` ↓ |
| schneller langsamer werden | `CoastDrag` ↑, `EngineSpoolDownTime` ↓ |
| Ruder dreht schneller | `RudderRate` ↑ |
| engere Kurven | `TurningCircleDiameter` ↓ |
| Bug reagiert direkter | `YawResponseTime` ↓ |
| stärkere Neigung | `MaxHeelAngle` ↑ |
| nach außen legen | `HeelDirection` = OutOfTurn |
| Neigung baut sich langsamer auf | `HeelResponseTime` ↑ |
| Kamera der Figur soll nicht mitkippen | an der [Spielfigur](../../crew_character/README.md) `bCameraFollowsDeckTilt` aus |

## Wasserlage beruhigen

*Linear Damping* am Rumpf bremst jede Bewegung, also auch die Fahrt. Der Baustein `sm_stabilize` dämpft nur **Auf und Ab**, **Rollen** und **Stampfen**. Vortrieb, Seitenwiderstand und Kurs bleiben unberührt. Wirkt nur mit Physik.

| Einstellung (*Ship › Water*) | Standard | Wirkung |
|---|---|---|
| `bStabilizeInWater` | an | An/Aus |
| `HeaveDamping` | 1,0 | Auf und Ab. 1 nimmt pro Sekunde etwa zwei Drittel weg, 3 ist sehr ruhig |
| `MaxHeaveSpeed` | 100 cm/s | darüber schnell abbauen, gegen Springen. 0 = keine Grenze |
| `RollDamping` | 0,8 | Rollen. Die Krängung in der Kurve bleibt |
| `PitchDamping` | 1,5 | Stampfen |

**Im Spiel ausprobieren:**

```text
bcs.ShipMovement.Stabilize 0           zum Vergleich aus
bcs.ShipMovement.Damping               aktuelle Werte ins Log
bcs.ShipMovement.Damping 2 1 2.5       Auf/Ab 2, Rollen 1, Stampfen 2,5
bcs.ShipMovement.Damping 2 1 2.5 60    dazu höchstens 60 cm/s senkrecht
```

Passende Werte danach in `BP_Ship` eintragen, Konsolenwerte gelten nur bis Spielende. Weiter hilft: mehr und kleinere Pontoons auf Höhe der Wasserlinie, *Angular Damping* am Rumpf 0,5 bis 1. In Schritten von 0,5 erhöhen.

## Tasten ändern

1. Mapping Context öffnen, z. B. `Content/BaseClassStudio/Input/ShipMovement/IMC_ShipMovement_Ship`.
2. Taste ändern oder hinzufügen. Gegenrichtung einer Achse: Modifier *Negate*.
3. Speichern, kein Neubau nötig.

Eigene Assets an anderer Stelle trägst du an der Komponente unter *Input* ein (`ThrottleAction`, `ShipInputContext`), Priorität daneben (`ShipInputPriority`).
