# 🪑 Terminal-Platz · Mausradzoom

← [Terminal-Platz](../README.md)

Baustein `ts_zoom`. Das Mausrad holt den Bildschirm näher heran, ohne dass sich die Kamera bewegt.

> **Klasse gab es schon vorher?** Neue Bausteine bleiben beim Aktualisieren aus. In der App an der Terminal-Platz-Klasse *Mausradzoom am Platz* einschalten, dann schreiben, bauen und `bcs.TerminalStation.CreateInput`.

| Lage | Mausrad |
|---|---|
| Umsehen | zoomt die Sicht |
| Mauszeiger an, Zeiger **auf** einem Bildschirm | gehört dem Bildschirm, z. B. Kartenzoom oder [Zoomstärke der Kamerasicht](../../terminal_content/details/kamerasicht.md) |
| Mauszeiger an, Zeiger **neben** dem Bildschirm | zoomt die Sicht |
| [Steuern mit der Maus](maussteuerung.md) | zoomt die gesteuerte Kamera |

## Einstellungen (*Station › Zoom*)

| Einstellung | Standard | Wirkung |
|---|---|---|
| `MaxStationZoom` | 4 | größte Vergrößerung, 1 = kein Zoom |
| `StationZoomStep` | 1,25 | Faktor je Raste |
| `StationZoomTime` | 0,15 s | wie weich |
| `bZoomOverScreens` | aus | Mausrad zoomt die Sicht auch über Bildschirmen |

Herangezoomt wird das Umsehen feiner. Beim Einsteigen beginnt der Platz ohne Zoom. Gruppe *StationZoom* (Priorität 3), Assets mit `bcs.TerminalStation.CreateInput`.

Blueprint: `SetStationZoom`, `StepStationZoom`, `ResetStationZoom`, `GetStationZoom`. Testen: `bcs.TerminalStation.Zoom <in|out|Faktor> [Name]`.
