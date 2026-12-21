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
| oben: rote Raute | Doppelklick in die Höhe setzt einen [Kurven-Pin](#kurven-pin), frei ziehen, Doppelklick entfernt | Bogen der Etappe |
| Tabelle *Etappe* | Name, Lenkung, Boden, Zahlen, Glättung, Kurve, ↑ ↓ + ✕ | alles genau, Reihenfolge, löschen |
| Tabelle *Tempo-Punkt* | Etappe, Stelle in %, Tempo, ✕, **+ Tempo-Punkt** | Tempo-Punkte genau setzen |

Farbe der Balken: hellblau *Geradeaus*, blau *Zum Ziel*, orange *Bahnachse*, grau *Boden*, gestrichelt der Reiseflug. Die Linien zeigen die Kurven, denen das Flugzeug folgt.

## Wie das Flugzeug fliegt

Die Höhenpunkte ergeben eine Flugbahn, das Flugzeug fliegt sie genau ab und zeigt mit der Nase immer entlang der Bahn. Es gibt keine Grenzwerte und keine eigene Start-Logik, die dazwischenfunken.

| Kurve | läuft durch | Eigenschaft |
|---|---|---|
| Flugbahn | Start und das Ende jeder Etappe, genau | ohne Knick durch jeden Punkt, Bogen pro Etappe nach [Glättung](#glättung) und [Kurven-Pin](#kurven-pin), bei Länge 0 senkrecht |
| Tempo | die Tempo-Punkte, unabhängig von den Etappen, gemessen entlang der Flugbahn | zwischen zwei Punkten gleichmäßig beschleunigen oder bremsen, auch aus dem Stand; vor dem ersten und nach dem letzten Punkt bleibt das Tempo |
| Kurs | Steuerpunkt der Etappe | Drehrate wächst mit `TurnAcceleration` an und läuft vor dem neuen Kurs aus, auch am Boden |
| Neigung | Richtung der Flugbahn | von Anfang an entlang der Bahn, senkrecht bei einer Etappe ohne Länge |

```mermaid
flowchart LR
    G[Graph: Höhenpunkte und Tempo-Punkte] --> K[Flugbahn und Tempo-Kurve]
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
| **Glättung** | Länge der Anfasser am Ende der Etappe, siehe [Glättung](#glättung) |
| **Länge 0** mit anderer Höhe | senkrecht steigen oder sinken um den Höhenunterschied, Tempo-Punkte darin gelten entlang dieser Strecke |

Kurze Strecke: Passen die festen Etappen nicht hinein, kürzt das Flugzeug beim Start alle Etappen in der Luft samt Höhen im gleichen Verhältnis. Steig- und Sinkwinkel bleiben dabei gleich, der Reiseflug wird niedriger.

## Glättung

Jeder Etappen-Punkt ist ein glatter Ankerpunkt wie im Pfad-Editor: Die Bahn läuft genau durch ihn und geht ohne Knick in die nächste Etappe über. Die Glättung bestimmt, wie lang die Anfasser am Punkt sind, also wie weit die Biegung in die Etappen reicht.

| Glättung | Biegung | passt für |
|---|---|---|
| 100 % (Standard) | Anfasser je ein Drittel der Etappe, ganze Etappe ein Bogen | weiche Übergänge |
| 20–50 % | kurz vor und nach dem Punkt, dazwischen fast gerade | Knicke, die nah am Punkt sauber umlenken |
| 0 % | keine, scharfer Knick genau im Punkt | exakt senkrecht bis zur Höhe, dann sofort weiter |

| Richtung durch den Punkt | wann |
|---|---|
| vom [Kurven-Pin](#kurven-pin) der Etappe davor oder danach, bei beiden ihr Mittel | Etappe mit Kurven-Pin daneben |
| senkrecht | neben einer Etappe mit Länge 0 |
| waagrecht | an Hoch- und Tiefpunkten und neben flachen Etappen wie dem Reiseflug |
| Mitte der beiden Etappen | sonst |

Automatische Richtungen schießen nie über die Höhe eines Punkts hinaus, und die Bahn läuft über Grund nie rückwärts.

```mermaid
flowchart LR
    A[Punkt davor] -- Bogen --> B((Etappen-Punkt<br/>Anfasser = Glättung)) -- Bogen ohne Knick --> C[Punkt danach]
```

Im Details-Panel ist es `Smoothness` (0 bis 1) in jeder Etappe von `FlightStages`. Der Graph in der App zeigt die Bahn genau so, wie das Flugzeug sie fliegt.

Beispiel senkrechter Start: erste Etappe Länge 0, Höhe am Ende 10 m, Tempo-Punkt 0 an ihrem Beginn. Das Flugzeug steigt 10 m senkrecht, Nase nach oben, und biegt dann in die nächste Etappe.

## Kurven-Pin

Statt kurz vor dem Punkt einzulenken und dann gerade zu fliegen, macht ein Kurven-Pin aus der ganzen Etappe einen Bogen. Er wirkt wie ein Anfasser im Pfad-Editor: Der Bogen beginnt in Richtung des Pins und kommt aus seiner Richtung am Endpunkt an.

| Aktion | Wo |
|---|---|
| Pin setzen | Doppelklick in die Höhe über der Etappe, oder Häkchen *Kurve* in der Tabelle (Pin in der Mitte) |
| Bogen formen | rote Raute frei ziehen, gestrichelte Linien zeigen die Richtungen an Anfang und Ende |
| Pin entfernen | Doppelklick auf die Raute, oder Häkchen *Kurve* aus |

```mermaid
flowchart LR
    A((Punkt davor)) -. Richtung .-> P{{Kurven-Pin}}
    P -. Richtung .-> B((Endpunkt))
    A == Bogen ==> B
```

| Beispiel | Pin |
|---|---|
| senkrecht hoch, oben waagrecht ankommen | über dem Anfang der Etappe, auf Höhe des Endpunkts |
| waagrecht los, dann sinken | am Anfang der Etappe auf Höhe des Anfangs |

Der Bogen läuft immer durch beide Punkte der Etappe. Die Nachbar-Etappen übernehmen die Richtung des Pins am gemeinsamen Punkt, der Übergang hat also keinen Knick, auch in den Reiseflug. Im Details-Panel: `bCurve`, `CurveAt` (0 bis 1) und `CurveHeight` (cm, wie *Höhe am Ende*) in `FlightStages`.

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

## Start: nur der Graph

Start-Flughafen und -Bahn legen nur fest, wo das Flugzeug erscheint und wohin die Nase zeigt (`StartHeading`). Danach fliegt es sofort und nur nach dem Graphen.

| Am Start | Verhalten |
|---|---|
| Position | Socket der Startbahn, plus `GroundOffset` |
| Kurs | `StartHeading`: entlang der Bahn, zum Ziel oder waagrechte Richtung einer Socket-Achse |
| Neigung | von Anfang an entlang der Flugbahn des Graphen, keine Neigung aus dem Socket |
| senkrechter Platz | wie jede andere Bahn: kein Senkrechtsteigen, der Graph bestimmt Höhe und Steigwinkel |

Senkrecht starten: erste Etappe mit Länge 0 und der gewünschten Höhe am Ende, siehe [Glättung](#glättung).

## Senkrecht landen

Ist die Zielbahn ein [senkrechter Landeplatz](../../airport/details/einrichtung.md#senkrechte-landeplätze-helikopter), sinkt das Flugzeug dort senkrecht.

| Teil | am senkrechten Zielplatz |
|---|---|
| Etappen nach dem Reiseflug | fliegen zum Punkt `VerticalHeight` (3000 cm) über dem Platz, nie tiefer, *Bahnachse* wirkt wie *Zum Ziel* |
| Landung | sinkt von dort senkrecht, weich mit `VerticalRate` (500 cm/s) und `VerticalAcceleration` (200 cm/s²). Rest daneben und Tempo laufen dabei aus |
| Boden-Etappen am Ende | zeigen nur den Namen, ihre Länge zählt nicht |

Neigung: Mit `bPitchWithFlightPath` an (Standard) zeigt die Nase entlang der Flugbahn. Aus: Das Flugzeug bleibt den ganzen Flug waagrecht, passend für Helikopter.

## Werte auf 0

Jeder Wert darf 0 sein. Das Flugzeug macht dann genau das, auch wenn es seltsam aussieht.

| Wert 0 | Folge |
|---|---|
| Länge | senkrecht steigen oder sinken bis zur Höhe am Ende; bei gleicher Höhe ist die Etappe sofort vorbei |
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
| Höhenpunkte werden nicht erreicht | Log auf *short trip, stages in the air shortened* prüfen: bei kurzer Strecke schrumpfen Etappen und Höhen. Die Bahn läuft immer genau durch die Punkte |
| Flugzeug rührt sich kaum | `FlightSpeeds` leer (Warnung im Log) oder alle Punkte auf 0 |
| Beschleunigung zu heftig | Tempo-Punkte weiter auseinander ziehen, z. B. Punkt am Ende von *InitialClimb* in die Mitte von *Climb* |
| Kurve zu ruckartig | `TurnAcceleration` kleiner, z. B. 4 |
| beim Start in die falsche Richtung | *Ausrichtung am Start* (`StartHeading`): entlang der Bahn, *zum Ziel* oder eine Socket-Achse (X, −X, Y, −Y). Zeigt die Nase im Flug falsch, liegt das Mesh nicht mit der Nase entlang X unter `FlightRoot` |
| Boden-Häkchen wirkt nicht | Boden gilt nur für Etappen ganz am Anfang oder ganz am Ende |
| Warnung *no flexible stage* | in `FlightStages` fehlt der Reiseflug, das Flugzeug hängt einen an |
