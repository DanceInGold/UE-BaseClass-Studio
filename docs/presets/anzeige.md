# Preset: Anzeige

Basisklasse für Widgets, die Werte anderer Systeme darstellen: Erfassungs-Anzeige, Turm-HUD, Cockpit-Instrumente. Die generierte Klasse wird Elternklasse eines Widget-Blueprints, das Layout baust du im UMG-Designer.

- **Standard-Grundtyp:** User Widget (`UCLASS(Abstract)`)
- **Empfohlene Bausteine:** Werte lesen von …
- **Multiplayer:** ⚪ lokal. Widgets laufen nur auf dem eigenen Rechner und lesen die replizierten Daten der Quelle. Funktioniert damit auch im Multiplayer.
- **Systembasis:** nicht verfügbar (Widgets sind keine Schiffssysteme)

## Funktionen

| Baustein | Std. | Benötigt | Erzeugt |
|---|---|---|---|
| **Gelesene Werte anzeigen** `ui_bind` | ✓ | Werte lesen | Ein optionales Textfeld pro gelesenem Wert (`meta=(BindWidgetOptional)`), Name = Wert + `Text`, z. B. `ContactCountText`. `RefreshDisplay` beim Datenempfang |
| **Statuszeile** `ui_status` | | | Textfeld `StatusText`, Setter `SetStatus` für Blueprints |
| **Warn-Animation** `ui_warn` | | | Animation `WarningAnim` (`BindWidgetAnimOptional`), `SetWarning(bool)` spielt sie in Schleife |

## So kommen Werte ins Widget

```mermaid
sequenceDiagram
    participant R as UDetectionComponent
    participant W as UDetectionScreenWidget
    participant BP as WBP_DetectionScreen
    W->>W: NativeConstruct: Quelle finden (Owning Pawn)
    W->>R: OnDetectionDataChanged.AddDynamic
    R-->>W: FDetectionData
    W->>W: LastDetectionData speichern
    W->>W: RefreshDisplay → ContactCountText
    W->>BP: OnDetectionDataReceived (Blueprint-Event)
```

`BindWidgetOptional` bedeutet: Gibt es im Widget-Blueprint ein Textfeld mit genau dem Namen, wird es befüllt. Fehlt es, passiert nichts und nichts bricht.

## Ideen für später

- Fortschrittsbalken für alle `…Ratio`-Werte (`UProgressBar`).
- Farbwechsel nach Schwellen (grün, gelb, rot).
- Anzeige mit Kontakt-Icons aus `DetectedActors` des Erfassungssystems.
- Formatierung pro Wert (Einheit, Nachkommastellen) als Parameter.
- Common UI als alternative Basis.
