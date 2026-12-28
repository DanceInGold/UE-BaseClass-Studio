# 🌍 Weltsystem · Zonen

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Baustein `ws_zones`. Eine Zone ist ein Gebiet auf See, das einer Seite gehört: **freundlich**, **neutral** oder **feindlich**. Du legst sie in der App auf der Weltkarte an, das Spiel meldet, wenn das Schiff hineinfährt.

Eine Zone kann auch Wetter bringen, etwas spawnen oder Orte und Häfen bauen: [Zonen mit Typ](zonen-mit-typ.md).

## In der App anlegen

Öffnen: im Editor *Tools › BaseClass Studio › Weltkarte öffnen* oder in der App links **Weltkarte**.

| Ich will … | So geht's |
|---|---|
| ein echtes Seegebiet nehmen, z. B. Nordsee | auf der Karte anklicken oder suchen, dann *Freundlich*, *Neutral* oder *Feindlich*. Noch einmal dieselbe Seite nimmt es wieder heraus |
| ein eigenes Gebiet | **Eigene Zone zeichnen**, Punkte klicken, mit Enter oder Klick auf den ersten Punkt schließen |
| Zonen zufällig verteilen | unter **Zufällig verteilen** *Einzelne Zonen* oder *Ganze Karte* und die Zahl je Seite wählen, **Verteilen** ([mehr](#zufällig-verteilen)) |
| Ecken ändern | Zone wählen, weiße Punkte ziehen, kleine Punkte fügen neue ein, Doppelklick entfernt |
| übereinander liegende Zonen wählen | mehrmals auf dieselbe Stelle klicken |
| in Häfen genau zeichnen | mit dem Editor verbinden, dann zeigt die App dieselben Küsten wie das Spiel ([mehr](#genaue-küsten)) |
| speichern | **Im Projekt speichern**, landet in `Content/WorldMap/WorldZones.json` |

Im laufenden Spiel übernimmt `bcs.WorldSystem.Zone reload` den neuen Stand.

## Genaue Küsten

Die App zeichnet mit derselben Karte wie das Spiel, bis zu einzelnen Hafenbecken. Sie lädt nur, was gerade zu sehen ist.

| Lage | Karte in der App |
|---|---|
| mit dem Editor verbunden, [Karte installiert](kartendaten.md) | `World.bcsmap` aus dem Projekt, von selbst |
| ohne Verbindung | die grobe. **Kartenpaket öffnen** nimmt `Content/WorldMap/World.bcsmap` von Hand, jede Größe |
| Plugin im Projekt ist älter | die grobe, unten steht ein Hinweis. Plugin `BaseClassStudio` aktualisieren |

Unten in der Seitenleiste steht, welche Karte gilt.

## Zufällig verteilen

Legt freundliche, neutrale und feindliche Zonen an, zum Beispiel zum Ausprobieren. Umschalten zwischen zwei Arten:

| | *Einzelne Zonen* | *Ganze Karte* |
|---|---|---|
| Wo | im sichtbaren Ausschnitt | alles Wasser der Welt bis 80° Nord und Süd |
| Dazwischen | bleibt frei, das zählt als neutral | nichts frei, die Zonen schließen aneinander an |
| Neutral | eigene Zonen, die Lücken sind es auch | alles, was weder freundlich noch feindlich ist |
| Größe | *Klein*, *Mittel*, *Groß* | ergibt sich aus der Zahl der Zonen |

**Neu verteilen** ersetzt in beiden Arten nur Zufallszonen. Sobald du eine umbenennst, verschiebst oder ihre Seite änderst, bleibt sie.

**Einzelne Zonen**

| Regel | |
|---|---|
| Grenze | höchstens bis 75° Nord und Süd |
| Auf See | die Mitte immer, vom Rest mindestens 60 % |
| Überschneidung | nie untereinander und nie mit eigenen Zonen. Seegebiete dürfen darunter liegen, dort gilt die kleinere Zone |
| Größe | *Klein*, *Mittel*, *Groß* im Verhältnis zum Ausschnitt: weiter hineinzoomen macht die Zonen kleiner |

**Ganze Karte**

| Regel | |
|---|---|
| Küste | auf der Karte endet jede Zone am Ufer. Gespeichert ist sie etwas ins Land hinein, damit auch Buchten, Häfen und Flüsse wie die Elbe dazugehören |
| Verteilung | gleiche Seiten liegen möglichst nicht nebeneinander |
| Eigene Gebiete und Seegebiete | behalten ihren Platz, die neuen Zonen schließen an sie an |
| Im Spiel | nichts neu zu bauen: speichern, dann `bcs.WorldSystem.Zone reload` |

## Events im Blueprint anschließen

`OnZoneEntered` und `OnZoneLeft` sind Event Dispatcher des Weltsystems. Direkt findest du sie darum nur in **`BP_WorldSystem`**, und sie melden erst etwas, wenn sie gebunden sind.

```mermaid
flowchart LR
    B[Event BeginPlay] --> E["Bind Event to<br/>On Zone Entered"] --> L["Bind Event to<br/>On Zone Left"]
    C1["Custom Event<br/>Actor, Zone"] -. rot .-> E
    C1 --> P1["Print String<br/>Zone › Name"]
    C2["Custom Event<br/>Actor, Zone"] -. rot .-> L
    C2 --> P2["Print String<br/>Zone › Name"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class B,E,L,C1,C2,P1,P2 s
```

1. `BP_WorldSystem` öffnen, im *Event Graph* Rechtsklick auf eine leere Stelle, nach `zone entered` suchen, **Assign On Zone Entered** wählen.
2. Den neuen Bind-Node mit **Event BeginPlay** verbinden.
3. Am roten Custom Event weiterbauen. `Zone` mit *Break* öffnen: `Id`, `Name`, `Side`, `Kind`. Die Events kommen für Zonen jeder Art.
4. Dasselbe mit **Assign On Zone Left**.

Liegt die C++-Klasse selbst im Level: Actor markieren, im *Level Blueprint* Rechtsklick › *Create a Reference to …*, vom Pin ziehen und dort **Assign On Zone Entered** suchen.

## Schiffe spawnen

Am einfachsten mit dem Preset [Spawner für Actors](../../spawner/README.md): ins Level setzen, Klasse eintragen, fertig. Er startet in feindlichen Zonen, hält Abstand zur Küste und räumt beim Verlassen auf.

```mermaid
flowchart LR
    Z[🌍 Zone betreten] --> S[🎯 Spawner] --> G[Schiffe erscheinen<br/>in der Zone, auf See]
    L[Zone verlassen] --> S
    S --> D[Schiffe entfernen]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class Z,S,G,L,D s
```

Selbst bauen geht mit `FindPlaceInZone(Id, Min, Max, ShoreDistance)`: ein zufälliger Ort **auf See** in der Zone, zwischen Mindest- und Höchstabstand zum Schiff und mindestens `ShoreDistance` (50.000 cm = 500 m) von der Küste.

Findet es keinen, gibt es `false` zurück. Dicht an der Küste kann auch die Karte noch laden, dann kurz darauf noch einmal aufrufen.

| Funktion | Wofür |
|---|---|
| `GetSideAt(Ort)` | Seite an einem Ort. Liegen Gebiete übereinander, gilt das kleinste. Ohne Gebiet *Neutral* |
| `GetZonesAt(Ort)` | alle Zonen dort, die kleinste zuerst |
| `SetZoneSide(Id, Seite)` | Gebiet wechselt im Spiel die Seite, gilt bis zum Neustart |
| `WatchActor(Actor)` | Events auch für andere Schiffe. Das eigene wird immer beobachtet |
| Ausgaben `Zone`, `ZoneSide` | für Terminal, Werteliste und eigene Klassen |

Die Id steht in der App unter dem Namen der Zone. Sie bleibt gleich, auch wenn du die Zone umbenennst.

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| `OnZoneEntered` ist nicht zu finden | falsches Blueprint offen: nur in `BP_WorldSystem`, siehe [oben](#events-im-blueprint-anschließen). Fehlt es auch dort, ist der Baustein *Zonen* aus oder das Projekt nicht neu gebaut |
| kein Event | Bind-Node hängt nicht an *BeginPlay*, oder `bcs.WorldSystem.List`: Zahl der Zonen und Zone des Schiffs prüfen. 0 Zonen: Datei fehlt im Projekt |
| Event kommt nach dem Start nicht | es kommt beim ersten Prüfen nach `ZoneCheckInterval`. Binde es in *BeginPlay* |
| Zone in der App geändert, im Spiel nicht | `bcs.WorldSystem.Zone reload` |
| „Im Projekt liegen andere Zonen“ | jemand hat die Datei geändert. Einen der beiden Stände wählen |
