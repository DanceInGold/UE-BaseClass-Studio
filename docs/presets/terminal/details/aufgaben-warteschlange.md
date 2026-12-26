# 🖥️ Terminal · Aufgaben-Warteschlange

← [Terminal](../README.md)

Baustein `tm_queue`. Das Turmsystem arbeitet mehrere Einträge des Erfassungssystems nacheinander ab, jeden mit einer eigenen Anzahl Aktivierungen. Bedient wird die Warteschlange im Fenster mit dem Inhalt [Aufgaben](../../terminal_content/details/aufgaben.md) (`tc_queue`), per Blueprint oder Konsole. Den Eintrag kann der Inhalt auch auf der Karte eines [anderen Terminals](../../terminal_content/details/aufgaben-auswahl-anderes-terminal.md) nehmen.

## Ablauf für den Spieler

```mermaid
flowchart LR
    S["Eintrag wählen<br/>(Karte, Liste)"] --> T["Take entry"]
    T --> N["Anzahl<br/>- / +"]
    N --> C["Confirm"]
    C --> Q{weitere<br/>Aufgabe?}
    Q -- ja --> S
    Q -- nein --> R["Run"]
    R --> W["Aufgaben<br/>nacheinander"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef go fill:#2563eb,stroke:#1e40af,color:#ffffff
    class S,T,N,C,Q s
    class R,W go
```

Während die Warteschlange läuft, kann der Spieler weiter Einträge wählen und Aufgaben anhängen. Die Auswahl geht dann **nicht** ans Turmsystem, das bleibt bei der laufenden Aufgabe.

## Was beim Abarbeiten passiert

```mermaid
sequenceDiagram
    participant W as 🖥️ Terminal
    participant T as 🗼 Turmsystem
    W->>T: SetAimTarget(Eintrag der Aufgabe)
    loop bis Aktivierungen erreicht
        W->>T: GetFireBlockReason
        alt frei
            W->>T: Fire
        else z. B. reloading
            W-->>W: warten, Zählung bleibt
        end
        T-->>W: Zähler Activations steigt
    end
    W->>T: SetAimTarget(nächster Eintrag)
    W->>T: ClearAimTarget (nach der letzten Aufgabe)
```

| Regel | |
|---|---|
| Reihenfolge | die erste wartende Aufgabe von oben. Verschieben wirkt sofort auf die nächste Wahl |
| Zählung | über die Ausgabe `Activations` des Turmsystems (`tu_fire` ab v9). Zählt jede Aktivierung auf den Eintrag der Aufgabe, auch aus `bAutoFire`. Schüsse auf andere Ziele zählen nicht |
| ohne Zähler | ältere Turmsysteme: das Terminal zählt seine eigenen erfolgreichen `Fire` |
| Nachladen, Hitze | `Fire` geht nicht, die Zählung bleibt stehen und läuft danach weiter. Der Grund steht in der Statuszeile |
| mehrere Turmsysteme | alle aus `TurretFilter`, die gerade auf den Eintrag zielen, lösen aus und zählen zusammen. Nur einer soll die Aufgabe übernehmen: `TurretFilter` setzen |
| Eintrag verloren | nicht mehr in der Liste oder kein Turmsystem nimmt ihn: nach `LostEntryTimeout` übersprungen (*Skipped*) |
| Stopp | die laufende Aufgabe wartet wieder und behält ihre Zählung, *Run* macht dort weiter |
| ändern im Lauf | Anzahl ändern, verschieben, entfernen geht jederzeit. Entfernen der laufenden Aufgabe startet die nächste |

## Zustände einer Aufgabe

```mermaid
stateDiagram-v2
    [*] --> Waiting: Confirm / AddQueueTask
    Waiting --> Running: Run
    Running --> Waiting: Stop
    Running --> Done: Aktivierungen erreicht
    Running --> Skipped: Eintrag verloren
    Done --> Waiting: Anzahl erhöht
    Skipped --> Waiting: Anzahl geändert
    Done --> [*]: Clear done
    Skipped --> [*]: Clear done
```

## Einstellungen (*Terminal › Queue*)

| Einstellung | Standard | |
|---|---|---|
| `bQueueTriggers` | an | Terminal löst selbst aus. Aus: Turmsystem mit `bAutoFire`, die Warteschlange zählt nur |
| `DefaultActivations` | 5 | Anzahl, wenn keine angegeben ist |
| `MaxActivations` | 999 | Obergrenze pro Aufgabe |
| `MaxTasks` | 20 | höchstens so viele Aufgaben, 0 = unbegrenzt |
| `LostEntryTimeout` | 3 s | Wartezeit, bevor eine Aufgabe ohne Eintrag übersprungen wird |
| `bRemoveFinishedTasks` | aus | fertige Aufgaben sofort aus der Liste nehmen |
| `bReleaseAimWhenDone` | an | nach der letzten Aufgabe und bei Stopp `ClearAimTarget` |
| `TriggerFunction`, `BlockReasonFunction`, `ActivationCountField`, `CurrentTargetFunction` | `Fire`, `GetFireBlockReason`, `Activations`, `GetCurrentTarget` | Namen im Turmsystem (Erweitert) |

## Blueprint

| Funktion / Event | |
|---|---|
| `AddQueueTask(Entry, Activations)`, `AddSelectedToQueue` | Aufgabe anhängen, Anzahl 0 = `DefaultActivations` |
| `MoveQueueTask`, `MoveQueueTaskUp`, `MoveQueueTaskDown`, `RemoveQueueTask`, `SetQueueTaskActivations` | bearbeiten |
| `RunQueue`, `StopQueue`, `ClearQueue(bOnlyFinished)` | steuern |
| `GetQueueTasks`, `IsQueueRunning`, `GetCurrentQueueIndex`, `GetQueueStatus` | lesen |
| `OnQueueChanged`, `OnQueueTaskStarted`, `OnQueueTaskFinished`, `OnQueueFinished` | Events |
| `LogQueue` | alles ins Output Log |

`FBcsQueueTask`: `Entry`, `EntryName`, `Activations`, `Done`, `State`, `Note`, `Id`.

## Testen

```text
bcs.Terminal.Select <Name>           Eintrag wählen
bcs.Terminal.QueueAdd selected 3     Aufgabe mit 3 Aktivierungen
bcs.Terminal.QueueAdd <Name> 5       weitere Aufgabe direkt per Name
bcs.Terminal.QueueMove 1 up          zweite Aufgabe nach oben
bcs.Terminal.QueueRun                abarbeiten
bcs.Terminal.Queue                   Aufgaben, Zähler und Sperrgrund jedes Turmsystems
bcs.Terminal.Debug 1                 Statuszeile mit laufender Aufgabe
```

| Problem | Ursache |
|---|---|
| `QueueAdd` failed | Eintrag nicht in der Liste des Erfassungssystems, oder `MaxTasks` erreicht |
| Aufgabe sofort *Skipped* | `SetAimTarget` lehnt ab: Eintrag nicht in der Liste des Turmsystems, siehe `bcs.Turret.Targets` |
| zählt nicht | `bcs.Terminal.Queue` zeigt pro Turmsystem den Zähler und den Sperrgrund, z. B. `out of range` |
| sofort *Done*, obwohl der Turm noch nicht ausgelöst hat | ein zweites Turmsystem, z. B. das Nahbereichssystem, hat auf eigene Ziele geschossen und mitgezählt. Behoben ab `tm_queue` v2, Klasse neu erzeugen. Ältere Klassen: `TurretFilter` setzen |
| zählt doppelt so schnell | zwei Turmsysteme lösen aus, `TurretFilter` setzen |
