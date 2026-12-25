# 💥 Schaden bei Berührung · Schaden und Panzerung

← [Schaden bei Berührung](../README.md)

## Rechnung

Die Panzerung hält den Schaden an den Lebenspunkten auf, solange sie reicht. Wie viel sie nimmt, sagt `ArmorAbsorption` der [Zone](../../health/details/treffer-und-stufen.md#panzerung).

| Größe | Formel |
|---|---|
| Panzerung verliert | `BaseArmorDamage` × `ArmorAbsorption`, höchstens was noch da ist |
| aufgehaltener Anteil | verlorene Panzerung / `BaseArmorDamage` |
| Lebenspunkte verlieren | `BaseHealthDamage` × (1 − aufgehaltener Anteil) |

**Beispiele** mit `BaseHealthDamage` 50 und `BaseArmorDamage` 100:

| Panzerung | `ArmorAbsorption` | Panzerung verliert | Lebenspunkte verlieren |
|:-:|:-:|:-:|:-:|
| 200 | 1 | 100 | 0 |
| 40 | 1 | 40 | 30 |
| 200 | 0,5 | 50 | 25 |
| 0 | 1 | 0 | 50 |

| Sonderfall | Wirkung |
|---|---|
| `BaseArmorDamage` 0 | geht an der Panzerung vorbei, voller Schaden an den Lebenspunkten |
| `BaseHealthDamage` 0 | kostet nur Panzerung |
| beide gleich groß | rechnet wie ein normaler Treffer |

## Was als Berührung zählt

| Berührung | Erkannt durch |
|---|---|
| Actors fahren ineinander (Standard) | eigene Prüfung alle 0,1 s, mit und ohne Physik |
| Überlappen (*Overlap*), beide mit *Generate Overlap Events* | zusätzlich sofort per Overlap-Event |
| feste Teile stoßen zusammen (`SolidParts`, `bDetectOnly` aus) | zusätzlich Hit-Event |

```mermaid
flowchart LR
    B[berührtes Teil] --> Z{hat eine Zone?}
    Z -- ja --> T([Treffer])
    Z -- nein --> S{fest, kein<br/>reiner Auslöser?}
    S -- nein --> X([zählt nicht])
    S -- ja --> F["FallbackZone oder<br/>nächste Zone"] --> T

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class B,Z,S,F s
```

Sehr schnelle, kleine Actors können zwischen zwei Prüfungen durch dünne Teile fliegen. Dann hilft *Generate Overlap Events* am Getroffenen.

Berührt der Actor mehrere Teile zugleich, zählt das zuerst gemeldete. Bleibt ein Schiff liegen und schläft seine Physik ein, kann das nächste Anstoßen als neue Berührung zählen.

## Nur erkennen, nicht kollidieren

Mit `bDetectOnly` (an) stellt die Komponente beim Start alle Teile ihres Actors von *Block* auf *Overlap*, für alle Objekttypen. Die Kollision ganz auszuschalten ginge nicht, dann wäre auch keine Berührung mehr zu erkennen.

| Mit dem Actor … | Wirkung |
|---|---|
| ein Schiff fährt hinein | fährt ungebremst hindurch und bekommt Schaden |
| Turmsystem und Fadenkreuz | treffen ihn weiter, Trace-Kanäle bleiben unverändert |
| er selbst fährt gegen Land | fährt auch dort hindurch |
| er hat Physik und Schwerkraft | fällt durch den Boden, wenn ihn nichts hält |
| Crew steht auf seinem Deck | fällt hindurch: das Deck in `SolidParts` eintragen |
| angehängte andere Actors | behalten ihre Kollision |

Teile in `SolidParts` können andere wieder schieben.
