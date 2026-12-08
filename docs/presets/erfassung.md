# Preset: Erfassungssystem

Führt eine Liste der Actors in Reichweite, gefiltert nach Gameplay-Tag oder Klasse und nach Entfernung sortiert, wählt einen davon aus und gibt Liste, Auswahl und Status aus. Anzeigen, ein Terminal oder das [Turmsystem](turm.md) lesen diese Ausgabe. Das Preset zeichnet nichts außer der optionalen Debug-Anzeige.

- **Standard-Grundtyp:** Scene Component (hat eine Position, z. B. am Mast des Schiffs)
- **Empfohlene Bausteine:** Ziele finden
- **Multiplayer:** 🟢 ja. Suche und Auswahl laufen auf dem Server, `FDetectionData` wird repliziert. Clients lesen Liste, Auswahl und Status aus der Struct. Der Abtastwinkel ist rein optisch und läuft auf jedem Rechner selbst.
- **Typische Leser:** Turmsystem (zielt auf `SelectedTarget`), Anzeige, ein späteres Terminal (Status und Liste), Navigation (Kollisionsvermeidung)

## Funktionen

| Baustein | Std. | Benötigt | Properties | Funktionen | Ausgaben |
|---|---|---|---|---|---|
| **Kontakte erfassen** `e_contacts` | ✓ | Ziele finden | | `GetNearestDistance` | `ContactCount`, `NearestDistance` |
| **Erfassungsliste und Auswahl** `e_list` | ✓ | Ziele finden | `MaxEntries`, `bAutoSelect` | `GetDetectedActors`, `GetSelectedTarget`, `GetSelectedDistance`, `GetStatus`, `SelectTarget`, `SelectNext`, `ClearSelection`, Event `OnSelectedTargetChanged` | `DetectionStatus`, `SelectedTarget`, `SelectedDistance`, `DetectedActors`, `ScanRadius` |
| **Freund-Feind-Kennung** `e_iff` | | Ziele finden | `FriendlyTag` | `CountHostiles` | `HostileCount` |
| **Abtastwinkel** `e_sweep` | | | `SweepSpeed` (°/s), `SweepAngle` | im Tick | `SweepAngle` |
| **Störbarkeit** `e_jam` | | | `JammingResistance` (0 bis 1), `bJammed` | `ApplyJamming` | `bJammed`. Gestört meldet `ContactCount` 0, eine leere Liste und keine Auswahl |
| **Debug und Konsolenbefehle** `e_debug` | ✓ | Erfassungsliste | `bDrawDebug` | `LogDetection`, Konsolenbefehle `bcs.<Kurzname>.*` | ersetzt die allgemeine Debug-Anzeige. Nicht in Shipping-Builds |

Die Zielsuche selbst ist der allgemeine Baustein **Ziele finden** (`finder`). Er filtert nach Tag (`TargetTag`), nach Klasse (`TargetClass`, im Details-Panel gewählt, mit Unterklassen), nach beidem (Tag **und** Klasse) oder gar nicht, sortiert nach Entfernung und nimmt den Besitzer selbst aus. Welche Filter gelten, wählt man in der App mit „Nach Tag filtern“ und „Nach Klasse filtern“. Ohne Klasse im Details-Panel findet der Klassenfilter nichts.

## Datenfluss

```mermaid
flowchart LR
    W((Welt: Actors)) --> F["Ziele finden<br/>Tag und/oder Klasse,<br/>Radius, nach Entfernung sortiert"]
    F --> L["Erfassungsliste und Auswahl<br/>nächster automatisch<br/>oder von Hand gewählt"]
    F --> C[Kontakte erfassen]
    F --> I[Freund-Feind-Kennung]
    J[Störbarkeit] -. "gestört: leer, keine Auswahl" .-> L
    S[Zustand] -. "offline: leer, keine Auswahl" .-> L
    L --> D[(FDetectionData)]
    C --> D
    I --> D
    D --> E{{OnDetectionDataChanged}}
    E --> Turm[Turmsystem<br/>dreht sich zu SelectedTarget]
    E --> Display[Anzeige]
    E --> Terminal[spätere Terminal-Klasse<br/>Status und Liste]
```

## Ausgabe für Terminal und Turmsystem

Die Ausgaben von `e_list` stehen als Felder in `FDetectionData` (Name der Struct hängt vom Klassennamen ab, bei `ShipDetectionComponent` ist es `FShipDetectionData`). Die Liste ist so gebaut, dass ein Terminal sie ohne Umweg anzeigen kann.

| Feld | Typ | Inhalt |
|---|---|---|
| `DetectionStatus` | `EDetectionStatus` | `Offline`, `Jammed`, `Searching` (nichts in Reichweite), `Detected` (etwas in Reichweite, nichts gewählt), `Tracking` (ein Actor gewählt) |
| `SelectedTarget` | `TObjectPtr<AActor>` | der gewählte Actor oder leer |
| `SelectedDistance` | `float` (cm) | Abstand zum gewählten Actor, -1 ohne Auswahl |
| `DetectedActors` | `TArray<FDetectedActor>` | Liste, nächster zuerst, höchstens `MaxEntries` Einträge |
| `ScanRadius` | `float` (cm) | Reichweite der Suche |
| `bOnline` | `bool` | nur mit der Systembasis „Zustand“ |

Ein Eintrag der Liste (`FDetectedActor`) enthält `Actor`, `Name` (Name des Actors), `Distance` (cm) und `bSelected`. Abstände gelten ab 10 cm Unterschied als geändert, damit die Struct nicht bei jeder kleinen Bewegung neu gesendet wird. Ein Terminal liest also alles aus einem einzigen Event: Statuszeile aus `DetectionStatus`, Zeilen aus `DetectedActors`, markierte Zeile über `bSelected`.

**Auswahl:** Mit `bAutoSelect` (Standard) ist immer der nächste Actor gewählt. `SelectTarget(Actor)` und `SelectNext()` wählen von Hand. Die Handauswahl bleibt, bis der Actor die Reichweite verlässt. `ClearSelection()` gibt sie frei, danach gilt wieder die automatische Wahl. Ohne `bAutoSelect` ist nur gewählt, was von Hand gewählt wurde. `OnSelectedTargetChanged` meldet jeden Wechsel an Blueprints.

```mermaid
stateDiagram-v2
    direction LR
    [*] --> Searching
    Searching --> Detected: Actor in Reichweite, Auto-Auswahl aus
    Searching --> Tracking: Actor in Reichweite, Auto-Auswahl an
    Detected --> Tracking: SelectTarget / SelectNext
    Tracking --> Searching: Ziel verlässt die Reichweite
    Tracking --> Tracking: nächstes Ziel, SelectNext
    Searching --> Jammed: gestört
    Detected --> Jammed: gestört
    Tracking --> Jammed: gestört
    Jammed --> Searching: Störung vorbei
    Searching --> Offline: System aus
    Jammed --> Offline: System aus
```

## Debuggen und Testen zur Laufzeit

Mit `e_debug` (Standard an) lässt sich alles im laufenden Spiel über die Konsole (Taste `^` bzw. `` ` ``) prüfen, ohne Blueprint-Code. `<Kurzname>` ist der Klassenname ohne `Component`, bei `ShipDetectionComponent` also `ShipDetection`. Der optionale Filter schränkt auf Besitzer ein, deren Name den Text enthält.

| Befehl | Wirkung |
|---|---|
| `bcs.ShipDetection.List [Filter]` | schreibt Status, Auswahl und die Liste mit Abständen ins Output Log |
| `bcs.ShipDetection.Select <Name> [Filter]` | wählt den erfassten Actor, dessen Name den Text enthält |
| `bcs.ShipDetection.Next [Filter]` | wählt den nächsten Eintrag der Liste |
| `bcs.ShipDetection.Clear [Filter]` | gibt die Handauswahl frei |
| `bcs.ShipDetection.Jam <Stärke> [Filter]` | stört das System, `0` hebt die Störung auf (nur mit *Störbarkeit*) |
| `bcs.ShipDetection.Debug 1` | zeichnet für alle Reichweite, eine Linie zu jedem erfassten Actor mit Name und Abstand, der gewählte ist rot. `0` schaltet ab |

Pro Instanz gibt es die Anzeige über das Häkchen `bDrawDebug` im Details-Panel und das Loggen aus Blueprints über `LogDetection`. Befehle, CVar und Anzeige werden in Shipping-Builds nicht mitgebaut, die Funktion `LogDetection` bleibt für Blueprints erhalten und macht dort nichts. Auswahl und Störung wirken nur, wo der Rechner Authority hat (Standalone, Listen-Server).

Wer statt `e_debug` die allgemeine **Debug-Anzeige** `debug` nimmt, bekommt `List` (nur die Zielliste), `Debug` und `LogTargets`. Beide gleichzeitig gehen nicht, weil sie denselben Befehl anlegen.

## Einrichten im Unreal-Editor

1. Klasse mit dem Preset erzeugen, Projekt bauen, Component an einen Blueprint hängen (z. B. an den Mast).
2. Im Details-Panel unter *Targeting* den Radius, den Tag oder die Klasse einstellen. Bei Klassenfilter muss `TargetClass` gesetzt sein.
3. Im Spiel `bcs.<Kurzname>.List` prüfen, bei Bedarf `bcs.<Kurzname>.Debug 1`.

## Grenzen

- Die Suche prüft alle Actors mit dem Tag bzw. der Klasse in festem Abstand (`ScanInterval`, Standard 0,5 s). Für sehr große Szenen später durch eine Overlap-Abfrage oder ein Register ersetzen.
- Der Klassenfilter prüft die Klasse des Actors und ihre Unterklassen, nicht Interfaces.
- Die Auswahl liegt auf dem Server. `SelectTarget` und `SelectNext` vom Client aus brauchen einen Server-RPC, den es noch nicht als Baustein gibt (siehe [Multiplayer-Tauglichkeit](README.md#multiplayer-tauglichkeit)).
- Wie alle Generator-Klassen ist das noch nicht in einem echten Unreal 5.8 gebaut. Generator, Snapshots und die Syntaxprüfung gegen die Stubs laufen in CI.

## Ideen für später

- Terminal-Klasse (User Widget), die `DetectionStatus` und `DetectedActors` anzeigt und per Eingabe `SelectNext` auslöst.
- Mehr Daten pro Eintrag: Richtung, Geschwindigkeit, Klasse, Freund oder Feind.
- Erfassungskegel statt Kugel (Öffnungswinkel, Ausrichtung am Mast).
- Signatur der Ziele: große Schiffe früher sichtbar, Tarnung.
- Aktiv/Passiv-Modus: aktiv sieht weiter, wird aber selbst entdeckt.
- Verlauf: letzte bekannte Position eines verlorenen Kontakts.
- Mehrere Erfassungssysteme auf einem Schiff zusammenführen.
- Reichweite abhängig von verfügbarer Energie.
- Server-RPC für Auswahl vom Client aus.
