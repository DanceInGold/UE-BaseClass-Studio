# 🎯 Spawner · Einrichten und testen

← [Spawner für Actors](../README.md) · [Alle Presets](../../README.md)

**Voraussetzung:** ein Level mit [Weltsystem](../../world/details/einrichten.md) und Schiff, dazu eine feindliche [Zone](../../world/details/zonen.md).

## 1. Klassen erzeugen

| Schritt | Wo |
|---|---|
| Klasse mit Preset **Spawner für Actors** anlegen, Name `SpawnerActor` | App |
| Alle Klassen schreiben, auch das **Weltsystem** und die Kontaktkarte. Der Spawner braucht deren neuen Stand | App bei laufendem Editor. Baut das Projekt nicht, `pnpm bcs generate <projekt>.bcsproj` |
| Bauen, Editor öffnen | IDE |

## 2. Ein Schiff zum Testen

Jede Actor-Klasse geht. Für den Anfang reicht ein Blueprint `BP_TestEnemy` (Elternklasse *Actor*) mit einem Static Mesh als Root, der Bug zeigt nach +X. Soll es schwimmen, wie beim eigenen Schiff [Buoyancy](../../world/details/ozean-buoyancy.md) einrichten. Soll es von selbst fahren: [KI für Schiffe](../../ship_ai/details/einrichten.md).

## 3. Spawner ins Level setzen

1. Blueprint `BP_Spawner` mit Elternklasse `SpawnerActor` anlegen und irgendwo ins Level ziehen. Der Platz ist egal, solange `SpawnAround` auf *Player ship* steht.
2. *Spawner › Spawn Classes*: Eintrag hinzufügen, `ActorClass` = `BP_TestEnemy`.

Das reicht. Sobald das Schiff in eine feindliche Zone fährt, erscheinen 2 bis 4 davon in 3 bis 8 km Entfernung.

Zum Testen in Sichtweite: `MinDistance` 50000 und `MaxDistance` 150000 (500 m bis 1,5 km).

## Schwierigkeit

Nur [Spawnzonen](../../world/details/zonen-mit-typ.md#spawnen) haben eine. In einem Gebiet gilt genau, was am Spawner steht.

| Stufe | `MinCount`, `MaxCount` mal | Verhalten der [KI für Schiffe](../../ship_ai/README.md) |
|:-:|:-:|---|
| 1 | 0,5 | *Timid* |
| 2 | 1 | *Cautious* |
| 3 | 1,5 | wie am Schiff eingestellt |
| 4 | 2 | *Attacker* |
| 5 | 3 | *Attacker* |

Mit `MinLevel` und `MaxLevel` am Eintrag in `SpawnClasses` kommt eine Klasse nur in passenden Stufen. Gesamte Zahl begrenzen: `MaxTotal`.

## 4. Prüfliste

| Schritt | Erwartung |
|---|---|
| Spielen, auf offener See `bcs.Spawner.Spawn 3` | nach etwa einer Sekunde drei Schiffe, Meldungen mit Entfernung im Log |
| `bcs.Spawner.Debug 1` | zwei Kreise um das Schiff, rote Linie über jedem gespawnten |
| `bcs.Spawner.Clear` | alle drei weg |
| in eine feindliche Zone fahren | Log: *zone …*, dann 2 bis 4 Schiffe |
| in eine Spawnzone *Schiffe* mit Stufe 5 fahren | `bcs.Spawner.List`: *difficulty 5*, 6 bis 12 Schiffe |
| Zone verlassen, 30 s warten | Schiffe weiter weg als 3 km verschwinden, nähere erst später |
| ein Schiff zerstören, bis nur noch eines übrig ist | nach 60 s kommt Nachschub |
| `bcs.WorldSystem.Goto 53.885 8.7` (Küste bei Cuxhaven), `bcs.Spawner.Spawn 5` | alle auf dem Wasser, keines näher als 500 m am Land |
| dort `bcs.WorldSystem.Sea` | *BLOCKED* Richtung Land (Süden), *free* auf See, dazu grüne und rote Linien |
| `bcs.WorldSystem.Goto -17 179.99`, `bcs.Spawner.Spawn 3` | erscheinen in der Nähe, auch jenseits von 180° |

## Wenn etwas nicht klappt

`bcs.Spawner.List` nennt fast immer den Grund.

| Meldung oder Problem | Ursache und Abhilfe |
|---|---|
| *NOTHING TO SPAWN*, *nothing to spawn at difficulty …* | `SpawnClasses` ist leer, `ActorClass` fehlt, `Weight` ist 0 oder keine Klasse passt zur Schwierigkeit |
| *world system NONE* | kein Weltsystem im Level. Es gibt dann keine Zonen und keine Prüfung auf Land |
| *zone none that matches* | Schiff in keiner Zone, der Inhalt passt nicht zu `ZoneContent` oder die Seite nicht zu `ZoneSides`. Bei Zonen übereinander zählt die kleinste |
| viele *outside of the zone* | Zone ist kleiner als `MinDistance`. Entfernung verringern oder `bOnlyInsideZone` aus |
| viele *too close to land* | enges Gewässer: `ShoreDistance` kleiner |
| viele *without free way* | Schiff liegt im Hafen oder hinter einer Insel, oder `SpawnAround` steht auf *Spawner* und der steht an Land: `bNeedFreeWay` aus |
| viele *too close to others* | `Spacing` kleiner oder `MaxDistance` größer |
| Schiff steht im Wasser zu tief oder zu hoch | `HeightOffset`, dazu `SeaLevel` am Weltsystem prüfen |
| Größe falsch gemessen, z. B. durch ein großes Effekt-Mesh | `Radius` am Eintrag selbst eintragen (halbe Länge) |
| Actor verschwindet gleich wieder | er liegt weiter weg als `RemoveDistance` |
