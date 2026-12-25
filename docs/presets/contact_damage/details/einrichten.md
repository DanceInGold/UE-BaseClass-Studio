# 💥 Schaden bei Berührung · Einrichten und testen

← [Schaden bei Berührung](../README.md) · [Alle Presets](../../README.md)

**Voraussetzung:** die Schiffe haben [Lebenspunkte](../../health/README.md) mit mindestens einer Zone.

## 1. Klassen erzeugen

| Schritt | Wo |
|---|---|
| Klasse mit Preset **Schaden bei Berührung** anlegen, Name `ContactDamageComponent` | App |
| Alle Klassen schreiben, auch die **Lebenspunkte**. Die Komponente braucht deren neuen Stand | App bei laufendem Editor |
| Bauen, Editor öffnen | IDE |

## 2. Tags setzen

Im Blueprint des Schiffs: *Class Defaults › Actor › Tags*.

| Actor | Tag |
|---|---|
| dein Schiff | `Ship` |
| gegnerische Schiffe | `Enemy` |

Ist der Gegner eine Kopie deines Schiffs, trägt er auch `Ship`. Dann `Ship` am Gegner entfernen, sonst lassen sich beide nicht unterscheiden.

## 3. Komponente anhängen

| Beispiel | An welchen Actor | `TargetTags` |
|---|---|---|
| Mine oder Eisberg, trifft jeden | `BP_Mine` | `Ship`, `Enemy` |
| Gegner rammt nur dich | `BP_Enemy` | `Ship` |
| du rammst nur Gegner | `BP_Ship` | `Enemy` |

Sollen beim Rammen beide Schaden nehmen, bekommen beide Schiffe die Komponente. Der Actor braucht ein Mesh oder eine Kollisionsform mit Kollision (*Query* oder *Query and Physics*). Die Kollision nicht selbst ausschalten: Die Komponente macht den Actor beim Start durchlässig (`bDetectOnly`).

**Mine nach dem Treffer entfernen:** im Blueprint Event `OnContactHit` → *Destroy Actor*.

## Das Startschiff wird verschont

Mit `bIgnoreLauncher` (an) macht der Actor an seinem Startschiff nie Schaden, auch nicht bei der Rückkehr.

| Als Startschiff zählt | Wann erkannt |
|---|---|
| das Schiff, auf oder in dem der Actor steht | in dem Moment, in dem er erscheint |
| der Actor, an dem er hängt oder hing | solange er hängt, gilt auch nach dem Abkoppeln |
| sein *Owner* und sein *Instigator* | immer |

Verschiebst du den Actor erst nach dem Spawnen auf das Schiff, rufe `IgnoreActor(Schiff)` auf. Mit `bIgnore` aus nimmt dieselbe Funktion ein Schiff wieder heraus.

## 4. Prüfliste

| Schritt | Erwartung |
|---|---|
| `bcs.ContactDamage.List` | bei jedem Schiff *takes damage*, bei ausgeschlossenen *NO DAMAGE* |
| `bcs.ContactDamage.Hit` | das nächste erlaubte Schiff verliert Leben oder Panzerung |
| `bcs.ContactDamage.Debug 1`, Mine rammen | ein Treffer im Log mit Zone, Leben und Panzerung |
| dabei Tempo und Kurs ansehen | das Schiff fährt ungebremst durch die Mine |
| am Hindernis liegen bleiben | kein zweiter Treffer |
| wegfahren, nach 1 s wieder berühren | neuer Treffer |
| Actor mit `Ship` und `Enemy` vom eigenen Schiff starten | kein Schaden am eigenen Schiff, `bcs.ContactDamage.List` zeigt *started from* |
| Tag am Schiff entfernen, erneut rammen | kein Schaden |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Schiff fehlt in `bcs.ContactDamage.List` | es hat keine Lebenspunkte oder deren Klasse ist auf dem alten Stand: neu schreiben und bauen |
| *NO DAMAGE, no matching actor tag* | Tag fehlt oder steht an der Komponente statt am Actor |
| *IT CANNOT TOUCH ANYTHING* | kein Teil hat Kollision, oder die Namen in `ContactParts` stimmen nicht |
| `Hit` wirkt, Berühren nicht | das getroffene Teil hat keine Zone. `FallbackZone` oder `bClosestZone` an den Lebenspunkten |
| Schiff wird trotzdem geschoben oder gebremst | `bcs.ContactDamage.List` nennt die Teile: `bDetectOnly` an, `SolidParts` leeren. Angehängte Actors haben eigene Kollision |
| Crew fällt durchs Deck, Actor fällt durch den Boden | [Nur erkennen](schaden-und-panzerung.md#nur-erkennen-nicht-kollidieren): Teil in `SolidParts` eintragen |
| Schaden schon mit Abstand | der Actor hat eine große Auslöser-Kugel: in `ContactParts` nur das Mesh eintragen |
| mehrere Treffer beim Entlangschrammen | `TouchEndDelay` größer |
| eigenes Schiff nimmt beim Start Schaden | `bcs.ContactDamage.List` nennt kein *started from*: `IgnoreActor` aufrufen oder beim Spawnen *Owner* setzen |
| ein Gegner nimmt nie Schaden | steht er bei *started from*, stand der Actor beim Erscheinen auf oder in ihm: woanders spawnen oder `IgnoreActor` mit `bIgnore` aus |
