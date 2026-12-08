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

## Ideen für später

- Weitere Startpunkte als eigene Presets: Interaktives Objekt, Pickup, Spawner, Trigger-Zone.
