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
| Physik-Körper stoßen zusammen | Hit-Event, schaltet die Komponente am eigenen Actor selbst ein |
| Überlappen (*Overlap*) | Overlap-Event |
| Schiffe ohne Physik fahren ineinander | eigene Prüfung alle 0,1 s, Unreal meldet das nicht |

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

Berührt der Actor mehrere Teile zugleich, zählt das zuerst gemeldete. Bleibt ein Schiff liegen und schläft seine Physik ein, kann das nächste Anstoßen als neue Berührung zählen.
