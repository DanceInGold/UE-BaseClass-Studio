# 0003 Generierte Base plus eigene Klasse

- **Status:** angenommen
- **Datum:** 2026-12-08

## Kontext

Nutzer generieren, schreiben eigene Logik und wollen später Funktionen dazuschalten. Würde das Tool dieselbe Datei neu schreiben, wäre die eigene Logik weg.

## Entscheidung

Pro Klasse zwei Ebenen:

- `…Base` (z. B. `URadarComponentBase`) unter `Generated/`, gehört dem Tool, `UCLASS(Abstract)`, darf jederzeit überschrieben werden.
- Eigene Klasse (z. B. `URadarComponent`), wird nur angelegt, wenn sie fehlt, und nie überschrieben.

Erzeugte Dateien tragen einen Hash. Weicht der Inhalt ab, warnt das Tool vor dem Überschreiben.

## Alternativen

| Alternative | Warum nicht |
|---|---|
| Geschützte Bereiche in einer Datei (`// BEGIN USER CODE`) | Fehleranfällig, Merge-Konflikte, IDEs formatieren über Grenzen hinweg |
| Nur einmal generieren, danach nie wieder | Funktionen nachträglich zuschalten wäre unmöglich, der Hauptnutzen fiele weg |
| Partielle Klassen | Gibt es in C++ nicht |

## Folgen

- Eine Vererbungsebene mehr. In Unreal üblich und ohne Laufzeitkosten.
- Nutzer überschreiben virtuelle Funktionen der Base in ihrer Klasse. Der Generator muss Erweiterungspunkte bewusst `virtual` machen und Blueprint-Events anbieten.
- Entfernt der Nutzer im Tool einen Baustein, den die eigene Klasse benutzt, bricht der Build. Das Tool warnt vor dem Generieren, wenn Properties oder Funktionen wegfallen.
