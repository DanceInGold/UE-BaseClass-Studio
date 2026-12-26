# 🪟 Terminal-Inhalt · Nur bestimmte Actors

← [Terminal-Inhalt](../README.md)

Mit *Only These Actors* zeigt ein Inhalt nur die Actors, die du auswählst. `Source` reicht dafür nicht, wenn zwei Blueprints dieselben Komponenten haben.

```mermaid
flowchart LR
    A[✈️ BP_CargoPlane] --> F{Only These Actors<br/>= BP_CargoPlane}
    B[✈️ BP_PatrolPlane] --> F
    F -- BP_CargoPlane --> L[🪟 Flugzeugliste]
    F -. "BP_PatrolPlane fällt weg" .-> X[nicht gezeigt]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class L,F self
    class A,B partner
    class X optional
```

## Einrichten

| Schritt | Wo | Was |
|:-:|---|---|
| 1 | App | Terminal und **alle** Terminal-Inhalte neu schreiben, Projekt bauen |
| 2 | Terminal › `Windows` › `Contents` | beim Eintrag der Flugzeugliste *Only These Actors (Classes)* › **+** › `BP_CargoPlane` |
| 3 | Play | beide Flugzeuge starten, nur `BP_CargoPlane` steht in der Liste |

| Feld | Trifft | Wann |
|---|---|---|
| *Only These Actors (Classes)* `OnlyActorClasses` | die Klasse und ihre Kindklassen | verschiedene Blueprints, auch erst im Spiel gespawnte |
| *Only These Actors (Names or Tags)* `OnlyActors` | Teil des Actor-Namens oder ein Tag, mehrere mit Komma | einzelne Actors derselben Klasse |

Sind beide gefüllt, reicht ein Treffer. Sind beide leer, gibt es keine Grenze. Ohne Terminal stehen dieselben Felder am Inhalt unter *Content*.

## Wirkung je Inhalt

| Inhalt | Mit *Only These Actors* |
|---|---|
| [Flugzeugliste](flugzeugliste.md) | nur diese Flugzeuge, auch bei Auswahl über Kanal, Karte und Konsole |
| [Kontaktkarte](kontaktkarte.md) | nur diese Kontakte. Das Erfassungssystem des eigenen Schiffs bleibt die Quelle |
| Live-Status, [Werteliste](werteliste.md), [Anzeigen](anzeigen.md), [Kamerasicht](kamerasicht.md), [Steuerung](steuerung.md) | liest genau diese Actors **statt** des Terminal-Actors, `SourceActors` ist nicht nötig. `Source` filtert weiter nach Komponenten |
| [HELM](helm.md), Lageanzeige | Werte der Komponenten von diesen Actors, Ort und Kurs weiter vom Terminal-Actor |
| [Tower](tower.md), [Aufgaben](aufgaben.md) | keine Wirkung |

Kommt ein Actor über den Kanal `Actor` ([Datenaustausch](datenaustausch.md)), zeigt der Inhalt seine Werte nur, wenn er erlaubt ist.

## Blueprint und Konsole

| Funktion oder Befehl | Wirkung |
|---|---|
| `SetOnlyActors(Classes, Names)` | Grenze zur Laufzeit setzen, beides leer hebt sie auf |
| `HasActorFilter`, `IsActorAllowed(Actor)`, `GetOnlyActorList` | Grenze abfragen |
| `bcs.TerminalAircraft.OnlyActors` | Grenze und gefundene Actors |
| `bcs.TerminalAircraft.OnlyActors BP_CargoPlane` | ausprobieren, ersetzt auch die Klassen. `clear` hebt die Grenze auf |

## Fehlersuche

| Zeichen | Ursache |
|---|---|
| Felder fehlen im Fenster-Eintrag | Terminal-Klasse ist älter: neu schreiben und bauen |
| Inhalt bleibt leer | `bcs.<Inhalt>.List` zeigt *only these actors … none in the world right now*: Klasse oder Name passt nicht, oder der Actor ist noch nicht gespawnt |
| beide Flugzeuge erscheinen | gemeinsame Elternklasse eingetragen, oder ein Name trifft beide (`BP_Plane` trifft auch `BP_Plane2`) |
| neuer Actor kommt verzögert | gesucht wird einmal pro Sekunde |
