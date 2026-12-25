# 📡 Erfassungssystem

> Führt eine Liste der Actors in Reichweite, nach Entfernung sortiert, hält eine Auswahl und gibt beides an Terminal und Turmsystem.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `detection` | Scene Component | `DetectionComponent` | `Detection` | 🟢 | – |

🟢 Suche und Auswahl laufen auf dem Server, die Daten werden repliziert. Der Abtastwinkel ist rein optisch und läuft lokal.

## Was es macht

- **Erfassen:** Actors im `ScanRadius`, gefiltert nach Tag, Klasse oder beidem, ohne den eigenen Besitzer.
- **Zerstörte fallen weg:** Meldet die Lebenspunkte-Component eines Actors `bDead`, wird er nicht mehr erfasst, auch wenn er gewählt war ([mehr](details/ausgabe-und-auswahl.md#zerstörte-actors)).
- **Liste:** nächster zuerst, höchstens `MaxEntries`, fertig zum Anzeigen.
- **Auswahl:** automatisch der nächste oder von Hand gewählt, bis er die Reichweite verlässt.
- **Extras:** Freund-Feind-Kennung, Abtastwinkel, Störbarkeit.
- **Wofür:** Kontakte für [Terminal](../terminal/README.md), [Turmsystem](../turret/README.md) und Anzeigen. Zeichnet selbst nichts außer Debug.

## So funktioniert es

```mermaid
flowchart LR
    W((Welt)) --> F["Ziele finden<br/>Tag / Klasse, Radius"]
    F --> L["Liste und Auswahl<br/>nächster zuerst"]
    X[Zerstört, bDead] -. fällt weg .-> F
    F --> C[Kontakte zählen]
    F --> I[Freund-Feind]
    J[Störung] -. leer .-> L
    S[Offline] -. leer .-> L
    L & C & I --> D[(Data)]
    D --> E{{OnDetectionDataChanged}}

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef out fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef warn fill:#fef3c7,stroke:#f59e0b,color:#78350f
    class F,L,C,I s
    class D,E out
    class J,S,X warn
```

`DetectionStatus` ist `Offline`, `Jammed`, `Searching`, `Detected` oder `Tracking`. Felder, Auswahlregeln und Zustände: [Ausgabe und Auswahl](details/ausgabe-und-auswahl.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((📡 Erfassungssystem))
    me -- "DetectedActors,<br/>SelectedTarget" --> tur[🗼 Turmsystem]
    me -- DetectedActors --> term[🖥️ Terminal]
    term -- SelectTarget --> me
    me -- DetectedActors --> map[🪟 Kontaktkarte]
    me -. "ContactCount …" .-> disp[📟 Anzeige]
    me -. Werte .-> val[🪟 Werteliste]
    pow[⚡ Energie] -. PowerDraw .-> me
    hp[❤️ Lebenspunkte] -- "bDead: fällt weg" --> me

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class tur,term,map,hp partner
    class disp,val,pow optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [🗼 Turmsystem](../turret/README.md) | nimmt nur Ziele aus dieser Liste, folgt der Auswahl | `DetectionSource`, `bFollowDetectionSelection` am Turm |
| [🧠 KI für Schiffe](../ship_ai/README.md) | nimmt die Auswahl als Ziel | `TargetTag`, `ScanRadius` am Gegner ([mehr](../ship_ai/details/einrichten.md#5-gegner-sollen-auslösen)) |
| [🖥️ Terminal](../terminal/README.md) | zeigt die Liste, setzt die Auswahl zurück | `bSyncDetection`, `ContactListField` |
| [🪟 Terminal-Inhalt](../terminal_content/README.md) | Kontaktkarte zeichnet die Liste, Werteliste zeigt Zahlen | – |
| [❤️ Lebenspunkte](../health/README.md) | Component am Ziel. Meldet es `bDead`, wird der Actor nicht mehr erfasst | `bCritical` an der Zone, `bIgnoreDestroyed` hier |
| [📟 Anzeige](../display/README.md) | Werte in Textfelder | Quelle in der App |
| [⚡ Energie](../power/README.md) | Last über `PowerDraw` der Systembasis | `PowerDraw` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Ziele finden** `finder` | ✓ | allgemeiner Baustein: `TargetTag` und/oder `TargetClass`, `ScanRadius`, `ScanInterval`, `bIgnoreDestroyed`, `IsTargetDestroyed` |
| **Kontakte erfassen** `e_contacts` | ✓ | `ContactCount`, `NearestDistance` |
| **Erfassungsliste und Auswahl** `e_list` | ✓ | `DetectedActors`, `SelectedTarget`, `DetectionStatus`, `SelectTarget`, `SelectNext`, `ClearSelection`, Event `OnSelectedTargetChanged` |
| **Freund-Feind-Kennung** `e_iff` | | `FriendlyTag`, `HostileCount` |
| **Abtastwinkel** `e_sweep` | | `SweepSpeed`, `SweepAngle` für Anzeigen |
| **Störbarkeit** `e_jam` | | `JammingResistance`, `ApplyJamming`. Gestört: leere Liste, keine Auswahl |
| **Debug und Konsolenbefehle** `e_debug` | ✓ | Reichweite und Linien zu jedem Kontakt. `LogDetection` |

Dazu in der Standardauswahl die Systembasis *Zustand* und *Energiebedarf* ([Bausteine](../_gemeinsam/bausteine.md)).

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Reichweite | `ScanRadius` (8000 cm) | *Targeting* |
| was erfasst wird | `TargetTag` („Enemy“) am Ziel, oder `TargetClass` (Haken *Nach Klasse filtern* in der App) | *Targeting* |
| wie oft gesucht wird | `ScanInterval` (0,5 s) | *Targeting* |
| Zerstörte Actors trotzdem erfassen | `bIgnoreDestroyed` aus (Standard: an) | *Targeting* |
| Länge der Liste | `MaxEntries` (16) | *Detection* |
| nicht automatisch den nächsten wählen | `bAutoSelect` aus | *Detection* |
| eigene Actors als freundlich | `FriendlyTag` („Friendly“) | *Detection* |
| Abtastgeschwindigkeit | `SweepSpeed` (180 °/s) | *Detection* |
| schwerer zu stören | `JammingResistance` (0,5) | *Detection* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.Detection.List [Filter]` | Status, Auswahl, Liste mit Abständen, Zahl der weggelassenen zerstörten Actors |
| `bcs.Detection.Select <Name> [Filter]` | Kontakt wählen, dessen Name den Text enthält |
| `bcs.Detection.Next [Filter]` | nächster Eintrag |
| `bcs.Detection.Clear [Filter]` | Handauswahl frei |
| `bcs.Detection.Jam <Stärke> [Filter]` | stören, `0` hebt auf (mit *Störbarkeit*) |
| `bcs.Detection.Debug 1` | Reichweite, Linie zu jedem Kontakt mit Name und Abstand, gewählter rot |

Pro Instanz `bDrawDebug`, aus Blueprints `LogDetection()`. Nicht in Shipping-Builds. Auswahl und Störung wirken nur mit Authority. Statt `e_debug` geht auch der allgemeine `debug`, aber nicht beide.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Ausgabe und Auswahl](details/ausgabe-und-auswahl.md) | alle Felder der Daten, Auswahlregeln, Zustände, Einrichten, Grenzen |

<details>
<summary>💡 Ideen für später</summary>

- Mehr Daten pro Eintrag: Richtung, Geschwindigkeit, Klasse, Freund oder Feind.
- Erfassungskegel statt Kugel, Signatur und Tarnung, Aktiv/Passiv-Modus.
- Letzte bekannte Position verlorener Kontakte, mehrere Systeme zusammenführen.
- Reichweite abhängig von Energie, Server-RPC für die Auswahl vom Client.

</details>
