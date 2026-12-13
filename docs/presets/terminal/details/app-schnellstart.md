# 🖥️ Terminal · Schnellstart in der App

← [Terminal](../README.md)

Wer in der App beim Preset **Terminal** im Schritt *Klasse* ist, sieht zwei zusätzliche Karten.

## Terminal mit Standardinhalten

Ein Klick legt alle Inhaltsklassen an, und das Terminal dazu, falls es noch keins gibt.

| Klasse | Inhalt | Standard |
|---|---|:-:|
| `TerminalMapContent` | Kontaktkarte | ✓ |
| `TerminalNavContent` | Lageanzeige | ✓ |
| `TerminalStatusContent` | Live-Status | ✓ |
| `TerminalCameraContent` | Kamerasicht | ✓ |
| `TerminalValuesContent` | Werteliste | ✓ |
| `TerminalHelmContent` | HELM | auf Wunsch |

Jeder Typ ist abwählbar, Typen, die das Projekt schon hat, werden übersprungen. Danach ist jede Klasse eine normale Klasse und lässt sich vor dem Schreiben ändern oder entfernen.

## Fenster-Vorschau

Raster wählen, die Vorschau verteilt die Inhalte des Projekts auf die Standardpositionen:

| Raster | Fenster |
|---|---|
| *Groß links, zwei rechts* | `Left`, `TopRight`, `BottomRight` |
| *2 × 2* | `TopLeft`, `TopRight`, `BottomLeft`, `BottomRight` |
| *Links und rechts* | `Left`, `Right` |
| *Oben und unten* | `Top`, `Bottom` |
| *Ein Fenster* | `Full` |

Jedes Fenster bekommt einen eigenen Standardinhalt und eine Taste `F1`, `F2`, …, übrige Inhalte kommen als weitere Reiter dazu. Darunter steht, was im Widget-Blueprint unter `Windows` einzutragen ist ([Fenster](fenster.md)).
