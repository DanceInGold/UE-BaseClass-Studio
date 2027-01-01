# 🖥️ Terminal

> Bildschirm wie ein Computer: feste Fenster, deren Inhalt per Reiter, Taste oder Blueprint wechselt. Hält die gemeinsame Auswahl und gibt sie an Erfassungs- und Turmsystem weiter.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `terminal` | User Widget (`Abstract`) | `TerminalWidget` | `Terminal` | 🟡 | `UMG`, `Slate`, `SlateCore`, `InputCore` |

🟡 Anzeige lokal, Auswahl und Übergabe nur mit Authority (Standalone, Listen-Server).

## Was es macht

- **Fenster:** fest positioniert (Standardposition oder eigener Bereich im Layout), nicht schließbar.
- **Wechselbare Inhalte:** pro Fenster eine Liste von [Terminal-Inhalten](../terminal_content/README.md), der erste ist Standard.
- **Schiff finden:** `TargetActor`, sonst Actor mit `TargetActorTag` (der eigene Pawn hat Vorrang, sonst der erste nach Name), sonst eigener Pawn.
- **Gemeinsame Auswahl:** ein Kontakt, den alle Fenster, das Erfassungssystem und das Turmsystem sehen.
- **Aufgaben-Warteschlange:** mehrere Einträge mit je einer Anzahl Aktivierungen, die das Turmsystem nacheinander abarbeitet.
- **Helligkeit:** gegen überstrahlte Bildschirme in dunklen Räumen.
- **Schnellstart in der App:** Terminal mit allen Standardinhalten und Fenster-Vorschau mit einem Klick.

## So funktioniert es

```mermaid
flowchart LR
    subgraph Actor["Schiff (ohne Possession)"]
        E[📡 Erfassungssystem]
        T[🗼 Turmsystem]
        X[weitere Komponenten]
    end
    subgraph Terminal["🖥️ TerminalWidget"]
        K["Kern: Actor, Takt,<br/>Auswahl, Übergabe"]
        F1["Fenster Left<br/>HELM"]
        F2["Fenster Right<br/>Status | Karte | Kamera"]
    end
    K --> F1 & F2
    E -. Liste .-> F2
    X -. Werte .-> F1
    F2 -- Klick auf Kontakt --> K
    K -- SelectTarget --> E
    K -- SetAimTarget --> T

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef core fill:#2563eb,stroke:#1e40af,color:#ffffff
    class E,T,X,F1,F2 s
    class K core
    classDef grp fill:#f8fafc,stroke:#cbd5e1,color:#0f172a
    class Actor,Terminal grp
```

Inhalt und Terminal kennen sich nur über `IBcsTerminalHost` und `IBcsTerminalContent`. Werte werden per Name gelesen. Im Takt werden nur **sichtbare** Inhalte aufgefrischt, unsichtbare sind pausiert und behalten ihren Zustand.

## Kompatible Presets

```mermaid
flowchart LR
    me((🖥️ Terminal))
    me === cont[🪟 Terminal-Inhalt]
    det[📡 Erfassungssystem] -- DetectedActors --> me
    me -- SelectTarget --> det
    me -- "SetAimTarget,<br/>Fire (Aufgaben)" --> tur[🗼 Turmsystem]
    tur -- "OnShotReport,<br/>Activations" --> me
    st[🪑 Terminal-Platz] -- "Klick, Mausrad" --> me
    sm[🚢 Schiffsbewegung] -. "über die Inhalte" .-> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class cont,det,tur,st partner
    class sm optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🪟 Terminal-Inhalt](../terminal_content/README.md) | **Pflicht**: die Inhalte der Fenster | `Windows` › `Contents` |
| [📡 Erfassungssystem](../detection/README.md) | liefert Kontakte, bekommt die Auswahl | `ContactListField`, `bSyncDetection` |
| [🗼 Turmsystem](../turret/README.md) | bekommt den gewählten Kontakt, meldet jeden Treffer und Fehlschuss zurück (mit `tu_shot`), arbeitet die Aufgaben ab und zählt `Activations` | `bAutoHandOver`, `TurretFilter`, `ShotReportEvent`, `bQueueTriggers` |
| [🪑 Terminal-Platz](../terminal_station/README.md) | bedient das Terminal auf einer Widget Component mit dem Mauszeiger | `CursorReach` am Platz |
| alle Systeme | Werte für die Inhalte, über das Terminal | `Source` pro Inhalt |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Terminal-Grundgerüst mit Fenstern** `tm_core` | ✓ | `TargetActor`, `TargetActorTag`, `Windows`, `Brightness`, Auswahl (`SelectContact`, `SelectNextContact`, `ClearContactSelection`), Fensterfunktionen, `HandleTerminalKey`, `PressTerminalAction`, `GetTerminalKeys`, `IBcsTerminalHost` |
| **Kontakt an Turmsystem übergeben, Treffer melden** `tm_aim` | ✓ | `bAutoHandOver`, `TurretFilter`, `HandOverSelectedContact`, `ClearTurretAim`, Event `OnContactHandedOver`. Rückmeldung: `ShotReportEvent`, `GetLastShotReport`, `GetReportedHits`, `GetReportedMisses`, `BindTurretReports`, Event `OnTurretShotReported` |
| **Aufgaben-Warteschlange** `tm_queue` | ✓ | `bQueueTriggers`, `DefaultActivations`, `LostEntryTimeout`, `AddQueueTask`, `MoveQueueTask`, `RemoveQueueTask`, `SetQueueTaskActivations`, `RunQueue`, `StopQueue`, `ClearQueue`, `GetQueueStatus`, `LogQueue`, Events `OnQueueChanged`, `OnQueueTaskStarted`, `OnQueueTaskFinished`, `OnQueueFinished`. Bedienung im Inhalt [Aufgaben](../terminal_content/details/aufgaben.md) |
| **Debug und Konsolenbefehle** `tm_debug` | ✓ | Statuszeile pro Terminal. `LogTerminal` |

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| welches Schiff angezeigt wird | `TargetActor` oder `TargetActorTag`, im Schiff `SetTerminalActor(Self)` | *Terminal* |
| Tasten (`SwitchKey`, *C* der Kamerasicht) auf einer Widget Component | Baustein `ts_terminal` am [Terminal-Platz](../terminal_station/details/terminal-tasten.md) desselben Actors ([mehr](details/fenster.md#tasten-ohne-fokus)) | Terminal-Platz |
| Fenster und Inhalte | `Windows`: `Slot`, `Contents` (`Content`, `Source`, `SourceActors`, `OnlyActorClasses`, `OnlyActors`), `SwitchKey`, `bShowTabs` | *Terminal › Windows* |
| Inhalt liest auch andere Actors, z. B. deren Kameras | Fenster-Eintrag `SourceActors`: Actor-Namen oder Tags mit Komma ([mehr](../camera/details/im-terminal.md)) | *Terminal › Windows* |
| Inhalt zeigt nur bestimmte Actors, z. B. einen von zwei Flugzeug-Blueprints | Fenster-Eintrag *Only These Actors*: Klassen, Namen oder Tags ([mehr](../terminal_content/details/nur-diese-actors.md)) | *Terminal › Windows* |
| Rahmen und Reiter | `FrameColor`, `ActiveTabColor`, `WindowGap` (8) | *Terminal › Windows* |
| ganzes Terminal dunkler | `Brightness` (1, z. B. 0,3 auf dunkler Brücke) | *Terminal* |
| schneller auffrischen | `RefreshInterval` (0,1 s) | *Terminal* |
| Auswahl nicht ans Turmsystem | `bAutoHandOver` aus | *Terminal › Turret* |
| nur bestimmte Turmsysteme | `TurretFilter` (Name enthält Text) | *Terminal › Turret* |
| auf Treffer und Fehlschüsse reagieren | Event `OnTurretShotReported`, `ShotReportEvent` (`OnShotReport`) | *Terminal › Turret* (Erweitert) |
| Auswahl nicht ans Erfassungssystem | `bSyncDetection` aus | *Terminal* (Erweitert) |
| Anzahl Aktivierungen einer neuen Aufgabe | `DefaultActivations` (5) | *Terminal › Queue* |
| Turmsystem löst bei Aufgaben selbst aus | `bQueueTriggers` aus, am Turm `bAutoFire` an | *Terminal › Queue* |
| verlorene Einträge schneller überspringen | `LostEntryTimeout` (3 s) | *Terminal › Queue* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Terminal.List [Filter]` | Actor, Quellen, Kontakte, Auswahl, Übergabe, Fenster |
| `bcs.Terminal.Key [Taste] [Filter]` | ohne Taste: Tasten der Fenster und sichtbaren Inhalte. Mit Taste: drücken wie mit Fokus, z. B. `C` |
| `bcs.Terminal.Action <Aktion> [Filter]` | wie die Taste am Terminal-Platz, z. B. `NextCamera` oder `NextContent` |
| `bcs.Terminal.Windows [Filter]` | jedes Fenster: Platz oder `NO PLACE`, Taste, Reiter, Inhalte (`NOT CREATED` ohne Klasse) |
| `bcs.Terminal.Show <Slot> <Name\|Index\|next\|default>` | Inhalt eines Fensters wechseln |
| `bcs.Terminal.Contents [Filter]` | Zustand aller Inhalte |
| `bcs.Terminal.Refresh [Filter]` | sichtbare Inhalte sofort neu lesen |
| `bcs.Terminal.Select <Kontakt>` / `.Next` / `.Clear` | Auswahl für alle Fenster |
| `bcs.Terminal.HandOver` / `.AimClear` | Übergabe ans Turmsystem / freigeben |
| `bcs.Terminal.Shots [Filter]` | welche Turmsysteme Schüsse melden, Treffer, Fehlschüsse, letzter Bericht |
| `bcs.Terminal.Queue [Filter]` | Aufgaben mit Zählung und Zustand, Zähler und Sperrgrund jedes Turmsystems |
| `bcs.Terminal.QueueAdd <Eintrag\|selected> [Anzahl]` | Aufgabe anhängen |
| `bcs.Terminal.QueueRun` / `.QueueStop` | abarbeiten / anhalten, Zählung bleibt |
| `bcs.Terminal.QueueMove <Index> <up\|down>` / `.QueueSet <Index> <Anzahl>` / `.QueueRemove <Index>` | bearbeiten |
| `bcs.Terminal.QueueClear [done\|all]` | fertige / alle Aufgaben entfernen |
| `bcs.Terminal.Brightness <Wert>` | Helligkeit ausprobieren |
| `bcs.Terminal.Cameras [Filter]` | alle Kameras am Actor, wer gerade aufnimmt |
| `bcs.Terminal.Debug 1` | Statuszeile pro Terminal: Actor, Auswahl, Inhalt jedes Fensters |

Pro Instanz `bDrawDebug`, aus Blueprints `LogTerminal()` und `LogQueue()`. Nicht in Shipping-Builds. Befehle der Inhalte: [Terminal-Inhalt › Konsole](../terminal_content/README.md#konsole-und-debug).

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Setup im ShipTest](details/setup-shiptest.md) | Bildschirm mit HELM und Live-Status an der Brücke, Schritt für Schritt |
| [Fenster](details/fenster.md) | Standardpositionen, eigenes Layout, Wechseln per Reiter, Taste, Blueprint |
| [Kontakt-Übergabe](details/kontakt-uebergabe.md) | gemeinsame Auswahl, Erfassungssystem, Turmsystem, Rückmeldung von Treffern |
| [Aufgaben-Warteschlange](details/aufgaben-warteschlange.md) | Ablauf, Zählung über Nachladepausen, Einstellungen, Testen |
| [Helligkeit](details/helligkeit.md) | überstrahlte Bildschirme, Terminal und Inhalt einzeln |
| [Schnellstart in der App](details/app-schnellstart.md) | Terminal mit Standardinhalten, Fenster-Vorschau |
| [Konzept](../../konzepte/terminal-fenster-und-kamera.md) | Hintergrund und Entscheidungen zu Fenstern und Kamera |

<details>
<summary>💡 Ideen für später</summary>

Siehe [Konzept, Abschnitt 10](../../konzepte/terminal-fenster-und-kamera.md#10-ideen-für-später).

</details>
