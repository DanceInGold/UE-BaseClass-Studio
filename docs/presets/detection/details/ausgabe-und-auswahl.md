# 📡 Erfassungssystem · Ausgabe und Auswahl

← [Erfassungssystem](../README.md)

## Felder der Daten

Die Struct heißt nach der Klasse, bei `ShipDetectionComponent` z. B. `FShipDetectionData`. Ein Terminal liest alles aus einem Event: Statuszeile aus `DetectionStatus`, Zeilen aus `DetectedActors`, markierte Zeile über `bSelected`.

| Feld | Typ | Inhalt |
|---|---|---|
| `DetectionStatus` | `EDetectionStatus` | `Offline`, `Jammed`, `Searching` (nichts da), `Detected` (etwas da, nichts gewählt), `Tracking` (gewählt) |
| `SelectedTarget` | `AActor` | gewählter Actor oder leer |
| `SelectedDistance` | `float` (cm) | Abstand zur Auswahl, −1 ohne |
| `DetectedActors` | `TArray<FDetectedActor>` | Liste, nächster zuerst, höchstens `MaxEntries` |
| `ScanRadius` | `float` (cm) | Reichweite |
| `ContactCount`, `NearestDistance` | | mit *Kontakte erfassen* |
| `HostileCount` | | mit *Freund-Feind-Kennung* |
| `SweepAngle` | | mit *Abtastwinkel* |
| `bJammed` | | mit *Störbarkeit* |
| `bOnline` | `bool` | mit Systembasis *Zustand* |

Ein Eintrag `FDetectedActor` hat `Actor`, `Name`, `Distance` (cm) und `bSelected`. Abstände gelten ab 10 cm als geändert, damit die Struct nicht bei jeder kleinen Bewegung neu gesendet wird.

## Auswahl

| Fall | Verhalten |
|---|---|
| `bAutoSelect` an (Standard) | immer der nächste gewählt |
| `SelectTarget(Actor)`, `SelectNext()` | Handauswahl, bleibt bis der Actor die Reichweite verlässt oder zerstört ist |
| `ClearSelection()` | Handauswahl frei, danach wieder automatisch |
| `bAutoSelect` aus | nur gewählt, was von Hand gewählt wurde |
| jeder Wechsel | Event `OnSelectedTargetChanged` |

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Searching
    Searching --> Detected: Actor da, Auto aus
    Searching --> Tracking: Actor da, Auto an
    Detected --> Tracking: SelectTarget / SelectNext
    Tracking --> Searching: Ziel verlässt Reichweite oder ist zerstört
    Searching --> Jammed: gestört
    Detected --> Jammed: gestört
    Tracking --> Jammed: gestört
    Jammed --> Searching: Störung vorbei
    Searching --> Offline: System aus
    Jammed --> Offline: System aus
```

## Filter der Zielsuche

Der allgemeine Baustein *Ziele finden* filtert nach Tag (`TargetTag`), Klasse (`TargetClass`, mit Unterklassen), beidem (Tag **und** Klasse) oder gar nicht. Welche Filter gelten, wählst du in der App mit *Nach Tag filtern* und *Nach Klasse filtern*. Ohne Klasse im Details-Panel findet der Klassenfilter nichts.

## Zerstörte Actors

```mermaid
flowchart LR
    Z["Kritische Zone oder<br/>alle Zonen zerstört"] -- bDead --> S["nächste Suche<br/>(ScanInterval)"]
    S --> W["Actor fällt aus Liste<br/>und Auswahl"]
    W --> T["Turmsystem, Terminal und<br/>Kontaktkarte verlieren ihn"]
```

| Fall | Verhalten |
|---|---|
| Ziel wird zerstört | weg mit der nächsten Suche, also nach höchstens `ScanInterval` (0,5 s) |
| Handauswahl wird zerstört | Auswahl frei, mit `bAutoSelect` wird der nächste gewählt |
| nur eine nicht kritische Zone zerstört | bleibt erfasst |
| repariert (`bDead` wieder falsch) | wird wieder erfasst |
| Actor ohne Lebenspunkte | bleibt erfasst |
| `bIgnoreDestroyed` aus | Zerstörte bleiben in der Liste |

Testen: am Ziel `bcs.Health.Kill`, dann `bcs.Detection.List`. Eigene Actors ohne das Preset fallen auch weg, wenn sie eine Bool-Variable `bDead` haben (`DestroyedField`).

## Einrichten

| # | Schritt |
|:-:|---|
| 1 | Klasse erzeugen, bauen, Komponente an den Blueprint hängen, z. B. an den Mast |
| 2 | Unter *Targeting* Radius und Tag oder Klasse einstellen |
| 3 | Im Spiel `bcs.<Kurzname>.List`, bei Bedarf `bcs.<Kurzname>.Debug 1` |

## Grenzen

| Thema | Was gilt |
|---|---|
| große Szenen | Suche prüft alle Actors mit Tag bzw. Klasse alle `ScanInterval`. Später Overlap-Abfrage oder Register |
| Klassenfilter | Klasse und Unterklassen, keine Interfaces |
| Auswahl vom Client | braucht einen Server-RPC, den es noch nicht gibt ([Multiplayer](../../_gemeinsam/multiplayer.md)) |
| Unreal | noch nicht in einem echten UE 5.8 gebaut. Generator, Snapshots und Syntaxprüfung laufen in CI |
