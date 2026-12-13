# 🧩 Preset-Name

> Ein Satz: was das Preset macht und wofür man es nimmt.

<!--
  VORLAGE für die Hauptseite eines Presets.
  1. Ordner kopieren nach docs/presets/<preset-id>/ (Ordnername = "id" aus presets/themes/<id>.preset.json).
  2. Alles in <spitzen Klammern> ersetzen, diesen Kommentar löschen.
  3. Die Überschriften (##) bleiben genau so stehen, in dieser Reihenfolge. Der Test
     scripts/test/preset-docs.test.mjs prüft das, ebenso dass jeder Baustein des Presets
     mit seiner ID (z. B. `xx_core`) auf dieser Seite steht.
  4. Zeile in der Übersicht docs/presets/README.md ergänzen.
  Stil: Tabellen und Diagramme statt Fließtext, höchstens zwei Sätze am Stück.
  Lange Abschnitte (Setup im Beispielprojekt, eine einzelne Funktion im Detail) gehören nach details/.
-->

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `<id>` | <Actor Component> | `<BeispielComponent>` | `<Beispiel>` | 🟢 | – |

## Was es macht

- **<Fähigkeit 1>:** ein kurzer Satz.
- **<Fähigkeit 2>:** ein kurzer Satz.
- **Wofür:** typische Einsätze.

## So funktioniert es

```mermaid
flowchart LR
    A[Eingang] --> B[<Verarbeitung>] --> C[(Data)]
    C --> D[Leser]
```

Ein bis drei Sätze, die das Diagramm ergänzen.

## Kompatible Presets

```mermaid
flowchart LR
    me((🧩 <Preset>))
    a[<Preset A>] -- <was fließt> --> me
    me -- <was fließt> --> b[<Preset B>]
    me -. <optional> .-> c[<Preset C>]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class a,b partner
    class c optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [<Preset A>](../<id-a>/README.md) | <was fließt in welche Richtung> | `<Property>` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **<Name>** `<xx_core>` | ✓ | <kurz> |
| **Debug und Konsolenbefehle** `<xx_debug>` | ✓ | `Log<Kurzname>()`, Befehle unten, CVar `bcs.<Kurzname>.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| <Ziel in Worten> | `<Property>` (<Standard>) | Details-Panel › <Kategorie> |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.<Kurzname>.List [Filter]` | Zustand ins Output Log |
| `bcs.<Kurzname>.Debug 1` | Anzeige im Viewport, `0` aus |

Pro Instanz `bDrawDebug`, aus Blueprints `Log<Kurzname>()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Setup im Beispielprojekt](details/setup-beispiel.md) | Schritt für Schritt einbauen und testen |

<details>
<summary>💡 Ideen für später</summary>

- <Idee>

</details>
