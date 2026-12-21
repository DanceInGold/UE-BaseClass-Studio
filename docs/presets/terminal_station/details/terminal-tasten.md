# 🪑 Terminal-Platz · Terminal-Tasten am Platz

← [Terminal-Platz](../README.md)

Baustein `ts_terminal`. Ein Terminal auf einer Widget Component hat keinen Tastaturfokus, darum kommt dort weder `SwitchKey` noch *C* der Kamerasicht an. Solange jemand am Platz sitzt, gibt der Platz zwei Input Actions an die Terminals desselben Actors weiter.

```mermaid
flowchart LR
    K[Taste C / Tab] --> IA[Input Action<br/>Gruppe StationTerminal]
    IA --> P[🪑 Platz<br/>PressStationTerminals]
    P -- "PressTerminalAction" --> T[🖥️ Terminal<br/>Widget Component am Actor]
    T -- "NextCamera" --> C[🪟 Kamerasicht]
    T -- "NextContent" --> W[Fenster mit SwitchKey]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class K,IA,P,T,C,W s
```

| Input Action | Standard | Wirkung |
|---|---|---|
| `TerminalNextCamera` | *C*, Steuerkreuz rechts | jede sichtbare Kamerasicht zeigt die nächste Kamera |
| `TerminalNextContent` | *Tab*, Steuerkreuz oben | jedes Fenster mit `SwitchKey` zeigt den nächsten Inhalt. Hat keins eine `SwitchKey`: jedes Fenster mit mehr als einem Inhalt |

## Einrichten

| Schritt | Wo | Was |
|:-:|---|---|
| 1 | App, Klasse Terminal-Platz | Baustein *Terminal-Tasten am Platz* an (Standard bei neuen Klassen), Klasse schreiben und bauen |
| 2 | Konsole im Editor oder Spiel | `bcs.TerminalStation.CreateInput` legt die Input-Assets an. Ohne Assets ersetzt der Platz sie zur Laufzeit |
| 3 | Actor | Platz und Widget Component des Terminals hängen am **selben** Actor, z. B. `BP_Ship` |
| 4 | Play, am Platz sitzen, *C* | nächste Kamera. Andere Taste: Asset `IMC_TerminalStation_StationTerminal` |
| 5 | mehrere Bildschirme am Actor | `TerminalFilter` = Teil des Namens der Widget Component, z. B. `HelmScreen` |

## Prüfen

| Befehl | Wirkung |
|---|---|
| `bcs.Terminal.Action NextCamera` | was die Taste macht, ohne Platz. *not used*: keine Kamerasicht sichtbar |
| `bcs.Terminal.Key C` | wie *C* mit Fokus |
| `bcs.Terminal.Key` | Tasten der Fenster und sichtbaren Inhalte |
| `bcs.TerminalStation.Terminal [Aktion]` | Bildschirme, an die der Platz seine Tasten gibt, und ob *StationTerminal* aktiv ist. Mit Aktion: drücken wie die Taste |
| `bcs.TerminalStation.Input` | aktive Eingabegruppen, *StationTerminal* muss dabei sein, solange du sitzt |

Aus Blueprints: `PressStationTerminals(NextCamera)` am Platz, `PressTerminalAction` am Terminal.

## Fehlersuche

| Zeichen | Ursache |
|---|---|
| *C* tut nichts, `bcs.Terminal.Action NextCamera` schaltet | im Output Log nach *station key NextCamera* suchen. Keine Zeile: Taste kommt nicht an, Baustein `ts_terminal` fehlt in **deiner** Klasse (bei bestehenden Klassen selbst anhaken), Gruppe nicht aktiv oder *C* in einem eigenen Mapping Context mit höherer Priorität belegt. Zeile mit *0 screen(s)*: Platz findet kein Terminal am Actor, `bcs.TerminalStation.Terminal` |
| auch `Action` schaltet nicht | Kamerasicht nicht sichtbar, oder nur eine Kamera (Anzeige oben links *1/1*) |
| falscher Bildschirm schaltet | `TerminalFilter` setzen |
| Terminal ohne Platz, z. B. im Viewport | dort hat es Fokus, `SwitchKey` und *C* wirken direkt |
