# Preset: Leer

Startpunkt für Klassen, die in kein Thema passen. Es gibt keine Themen-Funktionen, aber Systembasis und alle allgemeinen Bausteine stehen zur Verfügung.

- **Standard-Grundtyp:** Actor (frei wählbar)
- **Multiplayer:** 🟢 ja, solange nur Systembasis und allgemeine Bausteine aktiv sind.

## Wofür

- Eigenständige Objekte wie eine Raumstation, die Ziele findet und eine Entscheidung trifft.
- Prototypen für neue Presets: erst mit allgemeinen Bausteinen ausprobieren, dann ein eigenes Preset daraus machen.
- Klassen, die nur Werte aus anderen Klassen lesen und weitergeben (Adapter).

## Beispiel: Verteidigungsturm einer Station

```mermaid
flowchart LR
    A[Preset Leer<br/>Grundtyp Actor] --> B[+ Zustand und Event]
    B --> C[+ Ziele mit Tag finden<br/>Tag: Enemy]
    C --> D[+ Auf Ziel ausrichten]
    D --> E[+ Entscheidung nach Werten<br/>Wenn Kontakte > 0 → aktiv]
    E --> F[+ Debug-Anzeige]
```

## Debuggen und Testen zur Laufzeit

Das Preset hat die allgemeine **Debug-Anzeige und Konsolenbefehle** (`debug`) als Standard. Sie braucht keine Zielsuche mehr und funktioniert mit jeder Klasse ohne eigenen Debug-Baustein. Bei `CustomActor` ist der Kurzname `CustomActor`, der optionale Filter schränkt auf Actors ein, deren Name den Text enthält.

| Befehl | Wirkung |
|---|---|
| `bcs.CustomActor.List [Filter]` | schreibt Systemzustand, Energiebedarf, Lebenspunkte, Modus und Ziele ins Output Log (je nachdem, welche Bausteine aktiv sind) |
| `bcs.CustomActor.State <Offline\|Online\|Damaged> [Filter]` | setzt den Systemzustand (mit *Zustand und Event*) |
| `bcs.CustomActor.Damage <Menge> [Filter]` | zieht Lebenspunkte des Systems ab, negative Werte heilen (mit *Schaden*) |
| `bcs.CustomActor.Debug 1` | zeigt für alle Name, Zustand und Lebenspunkte, mit *Ziele finden* auch Suchradius und Linie zum Ziel. `0` schaltet ab |

Aus Blueprints loggt `LogState`. Nicht in Shipping-Builds.

## Ideen für später

- Weitere Startpunkte als eigene Presets: Interaktives Objekt, Pickup, Spawner, Trigger-Zone.
