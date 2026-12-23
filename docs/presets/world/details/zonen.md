# 🌍 Weltsystem · Zonen

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Baustein `ws_zones`. Eine Zone ist ein Gebiet auf See, das einer Seite gehört: **freundlich**, **neutral** oder **feindlich**. Du legst sie in der App auf der Weltkarte an, das Spiel meldet, wenn das Schiff hineinfährt.

## In der App anlegen

Öffnen: im Editor *Tools › BaseClass Studio › Weltkarte öffnen* oder in der App links **Weltkarte**.

| Ich will … | So geht's |
|---|---|
| ein echtes Seegebiet nehmen, z. B. Nordsee | auf der Karte anklicken oder suchen, dann *Freundlich*, *Neutral* oder *Feindlich*. Noch einmal dieselbe Seite nimmt es wieder heraus |
| ein eigenes Gebiet | **Eigene Zone zeichnen**, Punkte klicken, mit Enter oder Klick auf den ersten Punkt schließen |
| Ecken ändern | Zone wählen, weiße Punkte ziehen, kleine Punkte fügen neue ein, Doppelklick entfernt |
| übereinander liegende Zonen wählen | mehrmals auf dieselbe Stelle klicken |
| in Häfen genau zeichnen | **Genauere Karte**: eigenes [Kartenpaket](kartendaten.md) nur zum Anzeigen laden |
| speichern | **Im Projekt speichern**, landet in `Content/WorldMap/WorldZones.json` |

Im laufenden Spiel übernimmt `bcs.WorldSystem.Zone reload` den neuen Stand.

## Schiffe spawnen

```mermaid
flowchart LR
    E["Event<br/>OnZoneEntered"] --> Q{Side}
    Q -- Enemy --> F["FindPlaceInZone<br/>(Id, Min, Max)"] --> S[Spawn Actor<br/>gegnerisches Schiff]
    Q -- Friendly --> G[FindPlaceInZone] --> H[Spawn Actor<br/>eigenes Schiff]
    L["Event<br/>OnZoneLeft"] --> D[Schiffe entfernen]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class E,Q,F,S,G,H,L,D s
```

`FindPlaceInZone` sucht einen zufälligen Ort **auf See** in der Zone, zwischen Mindest- und Höchstabstand zum Schiff in cm. Findet es keinen, gibt es `false` zurück.

| Funktion | Wofür |
|---|---|
| `GetSideAt(Ort)` | Seite an einem Ort. Liegen Zonen übereinander, gilt die kleinste. Ohne Zone *Neutral* |
| `GetZonesAt(Ort)` | alle Zonen dort, die kleinste zuerst |
| `SetZoneSide(Id, Seite)` | Gebiet wechselt im Spiel die Seite, gilt bis zum Neustart |
| `WatchActor(Actor)` | Events auch für andere Schiffe. Das eigene wird immer beobachtet |
| Ausgaben `Zone`, `ZoneSide` | für Terminal, Werteliste und eigene Klassen |

Die Id steht in der App unter dem Namen der Zone. Sie bleibt gleich, auch wenn du die Zone umbenennst.

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| kein Event | `bcs.WorldSystem.List`: Zahl der Zonen und Zone des Schiffs prüfen. 0 Zonen: Datei fehlt im Projekt |
| Event kommt nach dem Start nicht | es kommt beim ersten Prüfen nach `ZoneCheckInterval`. Binde es in *BeginPlay* |
| Zone in der App geändert, im Spiel nicht | `bcs.WorldSystem.Zone reload` |
| „Im Projekt liegen andere Zonen“ | jemand hat die Datei geändert. Einen der beiden Stände wählen |
