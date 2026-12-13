# 🪟 Terminal-Inhalt · Werteliste

← [Terminal-Inhalt](../README.md)

Baustein `tc_values`. Zeigt beliebige Ausgaben als Liste, ganz ohne Code pro Preset.

```text
┌──────────────────────────────┐
│ Ammo              24         │
│ Heat              0.4        │
│ Nearest contact   312.5 m    │
│ State             Online     │
│ Contacts          3          │
└──────────────────────────────┘
```

## Eine Zeile in `Rows`

| Feld | Bedeutung |
|---|---|
| `Value` | Dropdown mit allen Ausgaben aller generierten Klassen im Projekt, z. B. `Ammo`, `Heat`, `NearestDistance`. Jeder andere Eigenschaftsname einer Komponente geht auch, dann von Hand |
| `Source` | optional, nur Komponenten, deren Name den Text enthält (z. B. `Front`). Leer: die erste mit dem Wert. Der `Source` des Fensters gilt zusätzlich |
| `Label`, `Unit` | werden beim Auswählen aus der Ausgabe übernommen, solange `Label` leer ist. Zentimeter werden Meter (`Scale` 0,01), Grad bekommt ° |
| `Scale` | Faktor vor der Anzeige, z. B. 100 für Prozent |

Das Dropdown kennt die Ausgaben, weil die App die Data-Struct jeder Klasse mit `BcsData` markiert und Anzeigename und Einheit dazuschreibt.

## Anzeige nach Typ

| Typ | Anzeige |
|---|---|
| Zahl | `Decimals` Nachkommastellen und Einheit |
| Wahrheitswert | *Yes* / *No* |
| Aufzählung | Name, z. B. *Online* |
| Liste | Länge, z. B. Zahl der Kontakte |
| Objekt | Name |
| nicht gefunden | `MissingText` („-“) |

## Einstellungen (*Values*)

| Einstellung | Standard | |
|---|---|---|
| `Rows` | leer | die Zeilen |
| `Decimals` | 1 | Nachkommastellen |
| `MissingText` | „-“ | wenn kein Wert da ist |
| `ValueFont`, `ValueSize` | | Schrift. Ohne Schrift füllt der Inhalt nur `ValueListText` im Layout |
| `LabelColor`, `ValueColor` | | Farben |

Eigene Liste in Blueprints: `GetValueLines` oder Event `OnValuesUpdated`. Zeilen zur Laufzeit: `AddValueRow`, `ClearValueRows`. Die zeigen den Feldnamen, bis du `Label` setzt.

## Testen

`bcs.TerminalValues.List` zeigt jede Zeile mit Name, Feld, Quellfilter, Wert und Komponente, oder `NOT FOUND in any source`.
