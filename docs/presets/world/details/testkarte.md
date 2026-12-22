# 🌍 Weltsystem · Testkarte

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Baustein `ws_map`. Eine Weltkarte über dem ganzen Bild, nur zum Testen: Ort auf See anklicken, und das Schiff steht mit dir und allen an Bord dort.

```mermaid
flowchart LR
    C["bcs.WorldSystem.Map"] --> M[🗺️ Testkarte]
    M -- Klick --> Q{Land?}
    Q -- nein --> S[Schiff und Crew<br/>stehen dort] --> Z[Karte schließt]
    Q -- ja --> N[Hinweis, nichts passiert]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class M self
    class C,Q,S,Z,N s
```

## Bedienen

| Eingabe | Wirkung |
|---|---|
| `bcs.WorldSystem.Map` in der Konsole | auf und zu |
| **Klick** auf Wasser | Schiff dorthin setzen |
| **Klick** auf einen gelben Punkt | genau an diesen Ort |
| Ziehen mit der linken Maustaste | Karte verschieben |
| Mausrad | zoomen, von der ganzen Welt bis in den Hafen |
| Rechtsklick oder Esc | schließen, ohne zu springen |

Unten stehen Breite, Länge, Entfernung und Peilung am Mauszeiger, oben die Position des Schiffs. Zonen aus der App sind als Umriss zu sehen, Packeis als heller Streifen.

## Eigene Orte

Im Blueprint unter *World › Test Map* bei `MapPlaces`: Name, dann X = Breite und Y = Länge. Norden und Osten sind positiv.

| Ich will … | Einstellung |
|---|---|
| nach dem Sprung auf der Karte bleiben | `bCloseMapAfterJump` aus |
| die Karte mit einer Taste öffnen | im Blueprint die Taste mit `ToggleWorldMap` verbinden |

## Testkarte oder Seekarte?

| | Testkarte | [Seekarte im Terminal](../../terminal_content/details/seekarte.md) |
|---|---|---|
| Wofür | Testen, Teleportieren | Spielen: Kontakte, Echos, Messbereiche |
| Wo | über dem ganzen Bild | auf dem Bildschirm eines Terminals |
| Im fertigen Spiel | nein, fehlt in Shipping-Builds | ja |

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| Befehl unbekannt | Baustein *Testkarte zum Teleportieren* in der App einschalten, Klasse schreiben, bauen |
| Fehler *unresolved external* mit `SWidget` oder `FSlate…` | `Slate` und `SlateCore` fehlen in der `.Build.cs` |
| *That is land* | nah an der Küste erst hineinzoomen, dann klicken |
| *No ship found* | die Figur steht nicht auf dem Schiff. Aufs Deck stellen oder `ShipActor` setzen |
| Esc beendet das Spiel im Editor | mit Rechtsklick schließen |
| *The map is not loaded* | Kartendatei fehlt, siehe [Einrichten](einrichten.md#1-karte-ins-projekt-legen) |
| Maus nach dem Schließen nicht gefangen | einmal ins Bild klicken |
