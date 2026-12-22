# 🖥️ Terminal · Kontakt-Übergabe

← [Terminal](../README.md)

Das Terminal hält **eine** Auswahl für alle Fenster. Wer irgendwo einen Kontakt wählt, wählt ihn überall.

```mermaid
sequenceDiagram
    participant U as Spieler
    participant M as 🪟 Karte
    participant W as 🖥️ Terminal
    participant E as 📡 Erfassungssystem
    participant T as 🗼 Turmsystem
    U->>M: Klick auf Kontakt
    M->>W: SetHostSelection(Kontakt)
    W->>E: SelectTarget (bSyncDetection)
    W->>T: SetAimTarget (bAutoHandOver)
    W-->>M: OnTerminalSelectionChanged (alle Inhalte)
```

| Regel | |
|---|---|
| welche Komponenten | alle am Actor mit einer Funktion `SetAimTarget` (Name über `AimFunction`) |
| nur bestimmte | `TurretFilter`: Name enthält Text |
| ohne Automatik | `bAutoHandOver` aus, dann übergibt erst `HandOverSelectedContact`, z. B. von einem Knopf |
| Auswahl von einem anderen Terminal | ein abgeglichener Inhalt (`bSyncSameTag`, [mehr](../../terminal_content/details/datenaustausch.md#mehrere-bildschirme-mit-demselben-tag)) zeigt die Wahl nur an. Übergeben wird sie hier nicht, auch mit `bAutoHandOver` |
| Ablehnung | das Turmsystem nimmt nur Kontakte aus seiner Erfassungsliste, eine Ablehnung zählt nicht als Übergabe |
| freigeben | `ClearTurretAim` bzw. `bcs.Terminal.AimClear` |

## Blueprint

| Funktion / Event | |
|---|---|
| `GetContactActors`, `GetSelectedContact` | Liste und Auswahl |
| `SelectContact`, `SelectNextContact`, `ClearContactSelection` | wählen |
| `HandOverToTurret`, `HandOverSelectedContact`, `GetHandedOverContact`, `GetTurretSystems` | Übergabe |
| `OnContactSelected`, `OnContactHandedOver` | Events |

## Rückmeldung: Treffer und Fehlschuss

Hat das Turmsystem den Baustein `tu_shot`, meldet es jedes angekommene Projektil zurück. Das Terminal hängt sich selbst an, beim Start, bei jeder Übergabe und jede Sekunde.

```mermaid
sequenceDiagram
    participant T as 🗼 Turmsystem
    participant W as 🖥️ Terminal
    W->>T: SetAimTarget(Kontakt)
    T->>T: Fire, Projektil fliegt
    T-->>W: OnShotReport(Treffer oder Fehlschuss)
    W-->>W: OnTurretShotReported, Zähler
```

| Regel | |
|---|---|
| welches Event | `ShotReportEvent` (Standard `OnShotReport`), leer = keine Rückmeldung |
| welche Turmsysteme | dieselben wie bei der Übergabe (`TurretFilter`) |
| Inhalt | `FBcsShotReport`: Turm, Kontakt, `bHit`, Ort, Chance, Schuss-Nummer, siehe [Projektil und Trefferchance](../../turret/details/projektil-und-trefferchance.md#rückmeldung-an-das-terminal) |
| Werte im Fenster | Werteliste und Live-Status lesen `HitChance`, `ShotsHit`, `ShotsMissed` direkt vom Turm |

| Funktion / Event | |
|---|---|
| `OnTurretShotReported(Report)` | Event pro Treffer oder Fehlschuss, z. B. Meldung einblenden |
| `GetLastShotReport`, `GetReportedHits`, `GetReportedMisses` | letzter Bericht, Zähler |
| `BindTurretReports`, `GetReportingTurretCount` | sofort anhängen, wie viele melden |

## Testen

```text
bcs.Terminal.Select <Name>     Kontakt für alle Fenster wählen
bcs.Terminal.HandOver          an die Turmsysteme geben
bcs.Turret.Targets             welche Kontakte der Turm annimmt
bcs.Terminal.List              Auswahl und Übergabe
bcs.Terminal.Shots             Treffer und Fehlschüsse der Turmsysteme
```
