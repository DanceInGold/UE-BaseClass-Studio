# 07 Workspace-Analyse

Die Workspace-Analyse macht aus dem Tool mehr als einen Code-Generator: Sie weiß, was es im Projekt schon gibt, schlägt Tags und Quellen vor, zeigt, wohin ein Component gehängt werden kann, und warnt vor Annahmen, die nicht stimmen.

## Was gefunden wird

| Daten | Quelle in Unreal | Kosten | Wann |
|---|---|---|---|
| Blueprints mit Elternklasse | Asset Registry (Tags `ParentClass`, `NativeParentClass`) | gering, kein Laden | sofort beim Start |
| Widget-Blueprints | Asset Registry, Klasse `WidgetBlueprint` | gering | sofort |
| Level | Asset Registry, Klasse `World` | gering | sofort |
| C++-Klassen und Blueprint-lesbare Properties | Reflection (`TObjectIterator<UClass>`, `TFieldIterator<FProperty>`) | gering, Klassen sind geladen | sofort |
| Component-Baum eines Blueprints | Blueprint laden, `USubobjectDataSubsystem` | hoch | im Hintergrund, bei Bedarf zuerst |
| Blueprint-Variablen | Blueprint laden, `NewVariables` | hoch | mit dem Component-Baum |
| Actor-Tags auf Klassen | Class Default Object nach dem Laden | mittel | mit dem Component-Baum |
| Actor-Tags und Actors pro Level | Level laden, oder bei World Partition Actor-Deskriptoren | hoch | nur wenn der Level-Filter genutzt wird |

## Ablauf

```mermaid
flowchart TB
    Start([Editor startet / Plugin lädt]) --> Wait[Warten bis Asset Registry fertig]
    Wait --> Fast[Schneller Scan:<br/>Blueprints, Widgets, Level, C++]
    Fast --> Cache{Cache vorhanden<br/>und aktuell?}
    Cache -- ja --> Use[Cache-Daten für Komponenten,<br/>Variablen, Tags nutzen]
    Cache -- nein --> Q[Warteschlange: Blueprints<br/>für tiefen Scan]
    Use --> Ready([Schnappschuss bereit])
    Q --> Deep[Tiefer Scan im Hintergrund<br/>in kleinen Paketen pro Frame]
    Deep --> Save[(Cache in Saved/BaseClassStudio/index.json)]
    Deep --> Ev[Event workspace.changed an App]
    Save --> Ready
    Reg[[Asset-Registry-Events:<br/>hinzugefügt, entfernt, umbenannt, gespeichert]] --> Inv[betroffene Einträge ungültig] --> Q
    Hot[[Build / Hot Reload fertig]] --> Fast
```

- **Kein Blockieren:** Tiefe Scans laufen über einen Ticker in kleinen Paketen. Das Laden von Blueprints muss auf dem Game Thread passieren, deshalb wird die Zeit pro Frame begrenzt.
- **Priorität:** Fragt die App nach einem bestimmten Blueprint (Nutzer hat ihn gerade als Ziel gewählt), rückt er in der Warteschlange nach vorn.
- **Cache-Schlüssel:** Paketpfad plus Speicherstand des Pakets. Ändert sich die Datei, wird neu gescannt.

## Datenmodell des Schnappschusses

```mermaid
erDiagram
    SNAPSHOT ||--o{ BLUEPRINT : enthaelt
    SNAPSHOT ||--o{ WIDGET : enthaelt
    SNAPSHOT ||--o{ LEVEL : enthaelt
    SNAPSHOT ||--o{ CPP_CLASS : enthaelt
    BLUEPRINT ||--o{ COMPONENT : hat
    BLUEPRINT ||--o{ BP_VARIABLE : hat
    BLUEPRINT }o--o{ TAG : traegt
    BLUEPRINT }o--o{ LEVEL : platziert_in
    COMPONENT ||--o{ COMPONENT : elternteil_von
    CPP_CLASS ||--o{ PROPERTY : hat
    COMPONENT }o--|| CPP_CLASS : ist_instanz_von

    SNAPSHOT {
        string projekt
        string engineVersion
        string[] module
        datetime erstellt
    }
    BLUEPRINT {
        string pfad
        string name
        string elternklasse
        bool tiefGescannt
    }
    COMPONENT {
        string name
        string klasse
        string elternteil
        bool istScene
    }
    CPP_CLASS {
        string name
        string modul
        string header
        string art
    }
    PROPERTY {
        string name
        string typ
        bool blueprintLesbar
        bool public
    }
    LEVEL {
        string pfad
        bool worldPartition
    }
```

## Level-Filter

Ein Filter wie „zeige nur, was in `L_Sector01` vorkommt“ ist teuer, weil Level nicht im Voraus indiziert sind:

```mermaid
flowchart LR
    L[Level gewählt] --> WP{World Partition?}
    WP -- nein --> Load[Level-Paket laden<br/>ohne es zu öffnen] --> It[Actors iterieren:<br/>Klasse, Tags]
    WP -- ja --> Desc[Actor-Deskriptoren lesen<br/>aus External-Actor-Paketen] --> It2[Klasse, Tags aus Deskriptor]
    It --> F[Blueprint-Liste filtern]
    It2 --> F
```

Deshalb ist der Level-Filter eine Kann-Anforderung (FR-W05). Ob Tags im Deskriptor verlässlich verfügbar sind, klärt ein Spike vor der Umsetzung.

## Prüfungen

Die Analyse vergleicht die Klassen-Beschreibung mit dem Projekt und meldet:

| Prüfung | Beispiel-Meldung |
|---|---|
| Tag existiert nicht | „Tag `Enemy` ist auf keinem Blueprint gesetzt. Ziele mit Tag finden würde nichts finden.“ |
| Ziel-Blueprint hat kein passendes Eltern-Component | „`TurretMount_L` existiert in `BP_PlayerShip` nicht mehr.“ |
| Klassenname belegt | „`URadarComponent` gibt es schon in Modul `SpaceGame`.“ |
| Quelle nicht erreichbar | „`URadarComponent` sitzt nicht auf demselben Actor wie das Widget. Modus ‚Gleicher Actor‘ findet nichts.“ |
| Modul-Abhängigkeit fehlt | „Für `UHealthComponent` muss `HealthSystem` in `SpaceGame.Build.cs` stehen.“ |
| Blueprint-Variable als Quelle | „`ShieldStrength` existiert nur im Blueprint. Vorschlag: in C++-Basis verschieben oder Interface.“ |

## Grenzen

- `.uasset`-Dateien sind binär und versionsabhängig. Die Analyse funktioniert deshalb nur im laufenden Editor, nicht aus der App heraus ([ADR 0001](adr/0001-plugin-plus-app.md)). Die App kann aber einen gespeicherten Schnappschuss offline verwenden.
- Tags, die erst zur Laufzeit gesetzt werden, sieht die Analyse nicht.
- Sehr große Projekte (zehntausende Blueprints): Der tiefe Scan kann beim ersten Mal Minuten dauern. Danach hilft der Cache.
