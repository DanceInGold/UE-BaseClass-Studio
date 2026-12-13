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
| Ablehnung | das Turmsystem nimmt nur Kontakte aus seiner Erfassungsliste, eine Ablehnung zählt nicht als Übergabe |
| freigeben | `ClearTurretAim` bzw. `bcs.Terminal.AimClear` |

## Blueprint

| Funktion / Event | |
|---|---|
| `GetContactActors`, `GetSelectedContact` | Liste und Auswahl |
| `SelectContact`, `SelectNextContact`, `ClearContactSelection` | wählen |
| `HandOverToTurret`, `HandOverSelectedContact`, `GetHandedOverContact`, `GetTurretSystems` | Übergabe |
| `OnContactSelected`, `OnContactHandedOver` | Events |

## Testen

```text
bcs.Terminal.Select <Name>     Kontakt für alle Fenster wählen
bcs.Terminal.HandOver          an die Turmsysteme geben
bcs.Turret.Targets             welche Kontakte der Turm annimmt
bcs.Terminal.List              Auswahl und Übergabe
```
