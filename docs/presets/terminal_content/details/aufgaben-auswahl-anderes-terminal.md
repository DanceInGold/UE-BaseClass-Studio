# 🪟 Terminal-Inhalt · Aufgaben: Auswahl von einem anderen Terminal

← [Aufgaben](aufgaben.md) · [Terminal-Inhalt](../README.md)

Baustein `tc_queue`. Ein Bildschirm zeigt die Aufgabenliste, gewählt wird auf der Karte eines anderen Bildschirms. Standard bleibt das eigene Terminal.

```mermaid
flowchart LR
    A[🖥️ Terminal A<br/>Kontaktkarte] -- "Auswahl<br/>(GetHostSelection)" --> Q[🎯 Aufgaben<br/>in Terminal B]
    Q -- "Confirm" --> B[🖥️ Terminal B<br/>Warteschlange tm_queue]
    B --> T[🗼 Turmsystem]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class Q self
    class A,B,T partner
```

Nur die **Auswahl** kommt vom anderen Terminal. Die Aufgaben landen in der Warteschlange des eigenen Terminals.

## Quelle wählen (*Queue › Selection*)

| Einstellung | Standard | Findet |
|---|---|---|
| `SelectionSourceTag` | leer | Terminal in einer Widget Component, deren Actor oder Component diesen Tag hat |
| `SelectionSourceName` | leer | Terminal, dessen Widget, Widget Component oder Actor diesen Text im Namen hat. Auch ein Terminal im Viewport (nur Widget-Name) |
| `SetSelectionSourceTerminal(Terminal)` | – | genau dieses Terminal, zur Laufzeit. Geht vor Tag und Name, *None* setzt zurück |

Beide leer: eigenes Terminal. Tag und Name gesetzt: beide müssen passen.

```mermaid
flowchart TD
    S{Referenz gesetzt?} -- ja --> R[dieses Terminal]
    S -- nein --> T{Tag oder Name?}
    T -- nein --> O[eigenes Terminal]
    T -- ja --> F[Suche, höchstens 1× pro Sekunde<br/>bis gefunden]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class S,T,R,O,F s
```

## Einrichten

| Schritt | |
|---|---|
| 1 | Bildschirm-Actor mit der Karte bekommt einen Tag, z. B. `MapScreen` (*Actor › Tags* oder an der Widget Component) |
| 2 | Widget Blueprint des Aufgaben-Inhalts › *Class Defaults* › *Queue › Selection* › `SelectionSourceTag` = `MapScreen` |
| 3 | Diesen Inhalt in `Windows` › `Contents` des **anderen** Terminals eintragen, das mit `tm_queue` |

Zwei Bildschirme mit verschiedenen Quellen: je ein Widget Blueprint des Aufgaben-Inhalts. Oder per Blueprint `SetSelectionSourceTerminal` mit dem Widget aus *Get User Widget Object* der Widget Component.

Andere Daten von anderen Bildschirmen, z. B. den Eintrag direkt setzen: Kanal `Entry` per `ExchangeInputs` ([Datenaustausch](datenaustausch.md)).

## Was man sieht

| Anzeige | Bedeutung |
|---|---|
| `New task: select an entry on <Terminal>` | Quelle gefunden, dort ist nichts gewählt |
| `New task: Target_B (selected)` | Auswahl vom anderen Terminal |
| `New task: selection source tag MapScreen not found` | kein Terminal passt, *Take entry* und *Confirm* bleiben grau |

## Testen

```text
bcs.TerminalTasks.Source                  woher die Auswahl kommt und was dort gewählt ist
bcs.TerminalTasks.Source tag=MapScreen    Quelle per Tag setzen
bcs.TerminalTasks.Source Bridge           Quelle per Name setzen
bcs.TerminalTasks.Source own              zurück zum eigenen Terminal
bcs.Terminal.Select Target_B              wählen, gilt für jedes Terminal des Schiffs (oder auf der Karte klicken)
bcs.TerminalTasks.Confirm 3               übernehmen und bestätigen
bcs.TerminalTasks.Debug 1                 Statuszeile mit source
```

Aus Blueprints: `GetSelectionSourceTerminal`, `UsesOtherSelectionSource`, `GetSourceSelection`, `LogTerminalTasks()`.

## Fehlersuche

| Meldung | Ursache |
|---|---|
| `NOT FOUND` | Tag fehlt am Actor oder an der Widget Component, Name falsch, oder das andere Terminal ist noch nicht gespawnt (sucht weiter) |
| Confirm fügt nichts hinzu | Eintrag steht nicht in der Kontaktliste des **eigenen** Terminals. Beide Terminals sollten dasselbe Schiff zeigen (`TargetActor`) |
| findet das eigene Terminal | nie: das eigene ist ausgeschlossen. Leere Felder heißen eigenes Terminal |
