# 09 Grenzen und Risiken

## Was geht, was nicht

| Wunsch | Wie | Urteil |
|---|---|---|
| Themen-Presets mit vielen abschaltbaren Funktionen | Bausteine mit Slots und Regeln, Generator fügt nur Aktives zusammen | ✅ gut machbar |
| Schnittstellen zwischen Klassen (Radar → Display) | Daten-Struct, Event und Getter pro Anbieter, Leser bindet sich an | ✅ gut machbar |
| Alle Blueprints, Widgets, Level kennen | Asset Registry, ohne Laden | ✅ gut machbar |
| Components in einem Blueprint sehen | Blueprint laden, Subobject Data Subsystem, Hintergrund-Scan mit Cache | ✅ machbar, mit Cache |
| Actor-Tags und Filter nach Level | Klassen-Defaults und platzierte Instanzen, bei World Partition Deskriptoren | ⚠️ machbar, mehr Aufwand |
| Werte aus vorhandenem C++ lesen | Reflection nach dem Build | ✅ gut machbar |
| Werte, die nur als Blueprint-Variable existieren | C++ kennt sie nicht. Umweg: Variable in C++-Basis verschieben oder Interface | ⚠️ nur über Umweg |
| Generiertes Component in einen Blueprint hängen | Subobject Data Subsystem, erst nach erfolgreichem Build | ✅ machbar |
| Kompilieren auf Knopfdruck | Neue UCLASS-Typen brauchen echten Build, meist mit Editor-Neustart. App steuert den Ablauf | ⚠️ Einschränkung |
| Beliebige Logik zusammenklicken | Wäre ein zweites Blueprint-System | ❌ bewusst nicht |
| Eigenständige App ohne Plugin | `.uasset` ist binär und versionsabhängig | ❌ nur App + Plugin zusammen |

## Was „so gut wie alles“ heißt

„Dreh dich zu Actors mit Tag X“, „lies Werte aus einem anderen Actor“, „entscheide danach“: das sind genau die Dinge, die als allgemeine Bausteine sinnvoll sind, weil sie in vielen Klassen gleich aussehen. Die Grenze liegt bei spielspezifischem Verhalten mit vielen Verzweigungen. Dafür gibt es Blueprint-Events an allen wichtigen Stellen (`OnFired`, `OnModeChanged`, `On…DataReceived`) und die eigene Unterklasse.

```mermaid
quadrantChart
    title Was gehört in einen Baustein?
    x-axis Selten gebraucht --> Oft gebraucht
    y-axis Spielspezifisch --> Allgemein
    quadrant-1 Allgemeiner Baustein
    quadrant-2 Baustein in einem Preset
    quadrant-3 Blueprint oder eigene Klasse
    quadrant-4 Blueprint-Event anbieten
    Ziele finden: [0.85, 0.85]
    Ausrichten: [0.7, 0.75]
    Werte lesen: [0.9, 0.9]
    Replikation: [0.6, 0.8]
    Munition: [0.65, 0.4]
    Überhitzung: [0.4, 0.35]
    Quest-Logik: [0.2, 0.1]
    Treffer-Effekte: [0.75, 0.2]
```

## Risiken

| # | Risiko | Wahrscheinlichkeit | Auswirkung | Gegenmaßnahme |
|---|---|---|---|---|
| R1 | Kombinationen von Bausteinen kompilieren nicht | hoch | hoch | Build-Testmatrix mit paarweiser Abdeckung, Snapshot-Tests, Regeln „schließt aus“ |
| R2 | Unreal-APIs ändern sich zwischen Versionen (Subobject Data, World Partition) | mittel | mittel | Dünne Adapter-Schicht im Plugin, Zielversion UE 5.8 festgelegt, neue Versionen gezielt nachziehen |
| R3 | Neu-Generieren zerstört Nutzer-Code | mittel | hoch | Base plus eigene Klasse, Hash-Prüfung, Plan mit Bestätigung |
| R4 | Tiefer Scan macht den Editor langsam | mittel | mittel | Zeitbudget pro Frame, Cache, Priorität nach Bedarf |
| R5 | Oberfläche wird unübersichtlich (Feedback zur Preview) | hoch | mittel | Schrittweiser Aufbau, Graph als eigene Ansicht, Nutzertests mit dem Mock |
| R6 | Preset-Katalog wächst unkontrolliert, Bausteine überschneiden sich | mittel | mittel | Schema, Review-Regeln in CONTRIBUTING, Kategorien |
| R7 | Lokaler Port wird von Fremden angesprochen | niedrig | hoch | Nur `127.0.0.1`, Token, Origin-Prüfung, keine Befehlsausführung |
| R8 | Build-Ablauf mit Editor-Neustart ist für Nutzer verwirrend | mittel | mittel | Klare Statusanzeige in App und Editor-Fenster, Live Coding wo möglich |
| R9 | Die Matrix braucht eine Unreal-Installation in CI | sicher | mittel | Selbst gehosteter Runner oder lokales Skript vor Releases |

## Spikes vor der Umsetzung

Kurze technische Versuche, bevor die betroffenen Meilensteine starten:

1. **Component anhängen per Subobject Data Subsystem** in UE 5.8, inklusive Undo und Kompilieren des Blueprints.
2. **Tags aus World-Partition-Deskriptoren** lesen, ohne das Level zu laden.
3. **WebSocket-Server im Editor-Modul**: Modul `WebSocketNetworking` nutzen oder eigene Implementierung.
4. **Build-Ablauf**: Editor schließen, UBT starten, Editor mit Projekt neu öffnen, unter Windows und macOS, jeweils mit installierter Engine und mit Source-Build.
