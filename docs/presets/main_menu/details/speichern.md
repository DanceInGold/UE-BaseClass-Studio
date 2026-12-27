# ⚓ Hauptmenü · Speichern

← [Hauptmenü und Speichern](../README.md) · [Alle Presets](../../README.md)

Ein Spielstand ist eine Datei `Saved/SaveGames/<SaveSlotName>.sav`. Er gilt für das Level, in dem er entstand.

## Was gespeichert wird

| Was | Woher |
|---|---|
| Ort und Kurs des Schiffs, Liegeplatz im Hafen | `mm_save`, `mm_harbor` |
| Platz der Spielfigur auf dem Schiff, Blickrichtung | `mm_save` |
| Fahrt, Maschine, Fahrhebel, Ruder | [Schiffsbewegung](../../ship_movement/README.md) |
| Leben und Panzerung jeder Zone | [Lebenspunkte](../../health/README.md) an Schiff und Spielfigur |
| Uhrzeit, Wetter, Seegang, Nässe, Schnee | [Lebendige Welt](../../../konzepte/lebendige-welt.md) |
| Munition, Aufgaben, Gegner, Zonen | noch nicht, siehe unten |

Wer an einem Platz sitzt, steht nach dem Laden daneben.

## Eigenes mitspeichern

```mermaid
flowchart LR
    S[Speichern] -- "GetSaveState" --> C[deine Klasse] -- "ein Text" --> D[(Spielstand)]
    D -- "RestoreSaveState" --> C2[deine Klasse<br/>beim nächsten Start]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class S,C,D,C2 s
```

| Weg | Wofür | So geht's |
|---|---|---|
| **Haken** | Variablen im Blueprint von Schiff oder Spielfigur | Variable wählen, Details › Erweitert › *SaveGame* an |
| **Zwei Funktionen** | jede Komponente an Schiff oder Spielfigur, jeder Actor im Level | Funktionen mit genau diesen Namen anlegen |

| Funktion | Ein- und Ausgang | Pflicht |
|---|---|:-:|
| `GetSaveState` | Ausgang: ein *String* | ✓ |
| `RestoreSaveState` | Eingang: ein *String* | ✓ |
| `CanSaveGame` | Ausgang: ein *Boolean*. `false` verhindert das Speichern, nur an Schiff und Spielfigur | |

Eine gemeinsame Elternklasse oder Schnittstelle ist nicht nötig, der Name reicht. Actors im Level werden nach Klasse gespeichert, darum nur **einen** pro Klasse so ausstatten.

## Reihenfolge beim Laden

| | Schritt |
|:-:|---|
| 1 | Variablen mit Haken, dann das Schiff mit allen an Bord an seinen Ort |
| 2 | Spielfigur auf ihren Platz, Blickrichtung |
| 3 | `RestoreSaveState` an Schiff und Spielfigur |
| 4 | `RestoreSaveState` im Level, z. B. Wetter. Wartet bis zu 3 s auf Actors, die erst entstehen |
| 5 | `OnGameLoaded`, danach wird das Bild hell |

**Grenze:** Ändert sich der Aufbau des Spielstands in einer neuen Version, wird ein alter nicht geladen. Das Spiel startet dann wie beim ersten Mal, das Log nennt den Grund.
