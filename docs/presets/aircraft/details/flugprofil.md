# Flugprofil im Graphen

[← Flugzeug](../README.md)

Im Schritt *Funktionen* zeigt die App beim Baustein *Flugzeug: Flugphasen* den Graphen **Flugprofil**. Dort legst du die Etappen und die Tempo-Punkte des Flugs fest.

## Aufbau

| Bereich | Was du tust | Wert |
|---|---|---|
| unten: Balken | Pin ziehen (vor dem Reiseflug rechts, danach links) | Länge der Etappe |
| unten: **+** | an einer Kante klicken | neue Etappe an dieser Stelle |
| Mitte: Tempo | grünen Punkt frei ziehen, ins Feld klicken = neuer Punkt, Doppelklick = löschen | Tempo an genau dieser Stelle |
| oben: Höhe | Punkt hoch oder runter | Höhe am Ende der Etappe |
| Tabelle *Etappe* | Name, Lenkung, Boden, Zahlen, Glättung, ↑ ↓ + ✕ | alles genau, Reihenfolge, löschen |
| Tabelle *Tempo-Punkt* | Etappe, Stelle in %, Tempo, ✕, **+ Tempo-Punkt** | Tempo-Punkte genau setzen |

Farbe der Balken: hellblau *Geradeaus*, blau *Zum Ziel*, orange *Bahnachse*, grau *Boden*, gestrichelt der Reiseflug. Die Linien zeigen die Kurven, denen das Flugzeug folgt.

## Wie das Flugzeug fliegt

Höhe und Tempo sind glatte Kurven über die ganze Strecke. Das Flugzeug folgt ihnen genau, es gibt keine Grenzwerte, die dazwischenfunken.

| Kurve | läuft durch | Eigenschaft |
|---|---|---|
| Höhe | Start und das Ende jeder Etappe, genau | zwischen den Punkten gerade, um jeden Punkt eine Biegung so breit wie die [Glättung](#glättung) der Etappe; schießt nie über einen Punkt hinaus, flach an Hoch- und Tiefpunkten |
| Tempo | die Tempo-Punkte, unabhängig von den Etappen | zwischen zwei Punkten gleichmäßig beschleunigen oder bremsen, auch aus dem Stand; vor dem ersten und nach dem letzten Punkt bleibt das Tempo |
| Kurs | Steuerpunkt der Etappe | Drehrate wächst mit `TurnAcceleration` an und läuft vor dem neuen Kurs aus, auch am Boden |
| Neigung | Richtung der Flugbahn | folgt der Höhenkurve, springt nie |

```mermaid
flowchart LR
    G[Graph: Höhenpunkte und Tempo-Punkte] --> K[glatte Kurven über die Strecke]
    K --> F[Flugzeug fliegt sie genau ab]
    D[restliche Strecke zum Ziel] --> R[Reiseflug wird länger oder kürzer]
    R --> K
```

Der Reiseflug hat keine feste Länge. Er wächst oder schrumpft mit der Strecke, die noch zu fliegen ist, damit die letzte Etappe in der Luft genau an der Bahn endet. Ein Tempo-Punkt im Reiseflug sitzt bei seinem Anteil an dessen Länge.

## Was eine Etappe tut

| Einstellung | Wirkung |
|---|---|
| **Lenkung** *Geradeaus* | behält den Kurs, den das Flugzeug zu Beginn der Etappe hat, egal wo Bahn und Ziel liegen |
| **Lenkung** *Zum Ziel* | dreht Richtung Ziel (nach dem Reiseflug: Richtung Anflugpunkt) |
| **Lenkung** *Bahnachse* | vor dem Reiseflug entlang der Startbahn, danach auf der verlängerten Achse der Zielbahn bis zum Aufsetzen |
| **Boden** | rollt auf der Bahn. Gilt nur für Etappen ganz am Anfang oder ganz am Ende |
| **Länge** | Strecke der Etappe |
| **Höhe am Ende** | vor dem Reiseflug über der Startbahn, danach über der Zielbahn, Reiseflug über der höheren |
| **Glättung** | wie rund die Höhenkurve am Ende der Etappe biegt, siehe [Glättung](#glättung) |

Kurze Strecke: Passen die festen Etappen nicht hinein, kürzt das Flugzeug beim Start alle Etappen in der Luft samt Höhen im gleichen Verhältnis. Steig- und Sinkwinkel bleiben dabei gleich, der Reiseflug wird niedriger.

## Glättung

Die Höhenkurve läuft immer genau durch jeden Höhenpunkt. Die Glättung der Etappe bestimmt, wie breit die Biegung um ihren Endpunkt ist.

| Glättung | Biegung um den Punkt | passt für |
|---|---|---|
| 100 % (Standard) | über die halbe kürzere Nachbar-Etappe, dazwischen nahtlos | weiche Übergänge, lange Etappen |
| 30–60 % | kurz vor und nach dem Punkt, sonst gerade Strecke mit festem Steig- oder Sinkwinkel | starke Knicke im Graphen, die trotzdem sauber aussehen sollen |
| 0 % | keine, scharfer Knick | bewusst harte Wechsel |

```mermaid
flowchart LR
    A[Punkt davor] -- gerade --> B((Biegung<br/>Breite = Glättung)) -- gerade --> C[Punkt danach]
```

Im Details-Panel ist es `Smoothness` (0 bis 1) in jeder Etappe von `FlightStages`. Der Graph in der App zeigt die Kurve genau so, wie das Flugzeug sie fliegt.

## Tempo-Punkte

| Beispiel | Punkte |
|---|---|
| Standard | 0 am Beginn von *Takeoff*, 40 m/s am Ende, 90 m/s nach *InitialClimb*, 150 m/s nach *Climb* und am Ende von *Cruise*, 70 m/s nach *Descent*, 45 m/s nach *FinalApproach*, 0 am Ende von *Rollout* |
| erst im Steigflug beschleunigen | Punkt 90 m/s von der Grenze *InitialClimb › Climb* in die Mitte von *Climb* ziehen |
| früher verlangsamen | Punkt *Cruise* 100 % auf z. B. 80 % ziehen |

Im Details-Panel ist es die Liste `FlightSpeeds` unter *Aircraft › Profile*: pro Punkt `Stage` (Index in `FlightStages`), `At` (0 bis 1) und `Speed` (cm/s).

## Kurs

| Einstellung | Wirkung |
|---|---|
| `TurnRate` (20 °/s) | höchste Drehrate. 0 = dreht sofort auf den neuen Kurs |
| `TurnAcceleration` (8 °/s²) | wie schnell eine Kurve anwächst und vor dem neuen Kurs ausläuft. Kleiner = weicher. 0 = sofort volle Drehrate |
| `MaxBankAngle` (30°) | Schräglage bei voller Drehrate, nur fürs Aussehen |

Beispiel: Kurs 160° → 280° mit `TurnRate` 20 und `TurnAcceleration` 8 dauert etwa 10 s, die Drehrate wächst in 2,5 s an und läuft vor 280° sanft aus.

Kurz vor dem Anflugpunkt fädelt das Flugzeug auf die verlängerte Bahnachse ein. Nach dem Durchstarten fliegt es zum Anflugpunkt zurück und erreicht dessen Höhe und Tempo bis dahin weich.

## Senkrecht starten und landen

Ist Start- oder Zielbahn ein [senkrechter Landeplatz](../../airport/details/einrichtung.md#senkrechte-landeplätze-helikopter), steigt oder sinkt das Flugzeug dort senkrecht um `VerticalHeight`. Die Länge jeder Etappe bleibt immer die Strecke über Grund, auch am senkrechten Platz.

| Teil | am senkrechten Platz |
|---|---|
| Start | steigt senkrecht auf `VerticalHeight` (3000 cm), weich mit `VerticalRate` (500 cm/s) und `VerticalAcceleration` (200 cm/s²) |
| Übergang | ab der Hälfte des Steigens beginnt der Flug nach vorne mit dem Tempo des Graphen, das Steigen läuft dabei aus |
| Boden-Etappen am Anfang | fliegen waagrecht in `VerticalHeight` über ihre Länge, Tempo-Punkte darin = Tempo nach vorne |
| Etappen in der Luft | nie tiefer als `VerticalHeight` über dem Platz |
| Etappen nach dem Reiseflug | fliegen zum Punkt `VerticalHeight` über dem Platz, *Bahnachse* wirkt wie *Zum Ziel* |
| Landung | über dem Punkt sinkt es senkrecht auf den Platz, Rest daneben und Tempo laufen dabei weich aus. Die Boden-Etappen am Ende zeigen nur den Namen |

```mermaid
flowchart LR
    P[Platz] -- "senkrecht<br/>VerticalHeight" --> H[Höhe erreicht]
    H -- "Boden-Etappen:<br/>Länge = Strecke" --> I[InitialClimb ...]
```

Neigung: Mit `bPitchWithFlightPath` an (Standard) zeigt die Nase entlang der Flugbahn, beim senkrechten Steigen also nach oben bzw. unten. Aus: Das Flugzeug bleibt den ganzen Flug waagrecht, passend für Helikopter.

Beispiel Helikopter: `bPitchWithFlightPath` aus, `VerticalHeight` 30 m, *Takeoff* Länge 50 m mit Tempo-Punkten 0 am Beginn und 10 m/s am Ende. Die letzte Etappe in der Luft endet mit einem Tempo-Punkt nahe 0, damit es über dem Platz anhält.

## Werte auf 0

Jeder Wert darf 0 sein. Das Flugzeug macht dann genau das, auch wenn es seltsam aussieht.

| Wert 0 | Folge |
|---|---|
| Länge | Etappe ist sofort vorbei, ihr Höhenpunkt ersetzt den davor (Sprung in der Kurve) |
| Tempo-Punkt | das Flugzeug wird bis dorthin langsamer bis zum Stillstand und kriecht dann weiter, auch in der Luft |
| `TurnRate` | dreht sofort auf den neuen Kurs |
| `TurnAcceleration` | volle Drehrate sofort |

## Werte in bestehende Klassen übernehmen

| Schritt | Wo |
|---|---|
| 1. Etappen im Graphen einstellen | App, *Funktionen* |
| 2. Klasse neu schreiben, Projekt kompilieren | App, *Schreiben* |
| 3. Im Blueprint des Flugzeugs bei *Aircraft › Profile* an `FlightStages` und `FlightSpeeds` den gelben Pfeil **Reset to default** klicken | Details-Panel |

Meldet die App beim Flugzeug *veraltete Parameter* (z. B. `limitsFromProfile` oder die Einzelwerte des alten Profils wie `takeoffRoll`), entfernt sie der Button **Veraltete Parameter entfernen** im Schritt *Funktionen*. Ein Profil aus der Zeit mit *Tempo am Ende* jeder Etappe liest die App als Tempo-Punkte am Ende jeder Etappe ein.

`FlightStages` und `FlightSpeeds` im Details-Panel sind dieselben Listen zum Feintuning. Änderungen dort überschreiben den Graphen, bis du zurücksetzt.

## Fehlersuche

| Problem | Prüfen |
|---|---|
| Blueprint fliegt nicht wie der Graph | `FlightStages` und `FlightSpeeds` auf Standard zurücksetzen |
| Welche Etappe läuft gerade? | `bcs.Aircraft.Debug 1` zeigt über dem Flugzeug *Etappe (Phase)*, z. B. `InitialClimb (Climb)`. Die [Phase](flugphasen.md#wann-welche-phase-beginnt) ist gröber: alle Etappen in der Luft vor dem Reiseflug heißen `Climb`, auch eine, die sinkt. `bcs.Aircraft.List` nennt Etappe, Profilposition und Länge des Reiseflugs |
| Höhenpunkte werden nicht erreicht | Log auf *short trip, stages in the air shortened* prüfen: bei kurzer Strecke schrumpfen Etappen und Höhen. Sonst Glättung der Etappe kleiner stellen, die Kurve läuft aber immer durch die Punkte |
| Flugzeug rührt sich kaum | `FlightSpeeds` leer (Warnung im Log) oder alle Punkte auf 0 |
| Beschleunigung zu heftig | Tempo-Punkte weiter auseinander ziehen, z. B. Punkt am Ende von *InitialClimb* in die Mitte von *Climb* |
| Kurve zu ruckartig | `TurnAcceleration` kleiner, z. B. 4 |
| steigt am senkrechten Platz zu lange gerade nach oben | `VerticalHeight` kleiner. Die Länge der *Takeoff*-Etappe ist dort Strecke nach vorne, keine Höhe |
| Übergang vom Senkrechtflug zu ruckartig | `VerticalAcceleration` kleiner, erster Tempo-Punkt von *Takeoff* auf 0 |
| beim Start falsch ausgerichtet oder geneigt | *Ausrichtung am Start* (`StartHeading`) auf die Socket-Achse stellen, entlang der die Nase zeigen soll (X, −X, Y, −Y, Z, −Z), oder *zum Ziel*. Von der Neigung der Achse dreht die Nase in 3 s weich zur Flugbahn. Zeigt die Nase danach im Flug falsch, liegt das Mesh nicht mit der Nase entlang X unter `FlightRoot` |
| Boden-Häkchen wirkt nicht | Boden gilt nur für Etappen ganz am Anfang oder ganz am Ende |
| Warnung *no flexible stage* | in `FlightStages` fehlt der Reiseflug, das Flugzeug hängt einen an |
