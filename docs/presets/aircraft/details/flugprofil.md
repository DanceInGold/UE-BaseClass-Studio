# Flugprofil im Graphen

[← Flugzeug](../README.md)

Im Schritt *Funktionen* zeigt die App beim Baustein *Flugzeug: Flugphasen* den Graphen **Flugprofil**. Dort legst du die Etappen des Flugs fest: wie viele, wie lang, wie hoch, wie schnell und wie das Flugzeug darin lenkt.

## Aufbau

| Bereich | Was du tust | Wert |
|---|---|---|
| unten: Balken | Pin ziehen (vor dem Reiseflug rechts, danach links) | Länge der Etappe |
| unten: **+** | an einer Kante klicken | neue Etappe an dieser Stelle |
| Mitte: Tempo | Punkt hoch oder runter | Tempo am Ende der Etappe |
| oben: Höhe | Punkt hoch oder runter | Höhe am Ende der Etappe |
| Tabelle | Name, Lenkung, Boden, Zahlen, ↑ ↓ + ✕ | alles genau, Reihenfolge, löschen |

Farbe der Balken: hellblau *Geradeaus*, blau *Zum Ziel*, orange *Bahnachse*, grau *Boden*, gestrichelt der Reiseflug.

## Was eine Etappe tut

| Einstellung | Wirkung |
|---|---|
| **Lenkung** *Geradeaus* | behält den Kurs, den das Flugzeug zu Beginn der Etappe hat, egal wo Bahn und Ziel liegen |
| **Lenkung** *Zum Ziel* | dreht Richtung Ziel (nach dem Reiseflug: Richtung Anflugpunkt) |
| **Lenkung** *Bahnachse* | vor dem Reiseflug entlang der Startbahn, danach auf der verlängerten Achse der Zielbahn bis zum Aufsetzen |
| **Boden** | rollt auf der Bahn, gleichmäßig beschleunigen oder bremsen. Gilt nur für Etappen ganz am Anfang oder ganz am Ende |
| **Länge** | vor dem Reiseflug ab Beginn der Etappe geflogen, danach bis zum Ziel gezählt |
| **Höhe am Ende** | vor dem Reiseflug über der Startbahn, danach über der Zielbahn, Reiseflug über der höheren |
| **Tempo am Ende** | die Etappe beginnt mit dem Tempo, mit dem die vorige endet |

```mermaid
flowchart LR
    A[Etappen vor dem Reiseflug<br/>ab Start gezählt] --> R[Reiseflug<br/>Rest der Strecke] --> B[Etappen danach<br/>bis Ziel gezählt]
    B --> X{erste Etappe<br/>mit Bahnachse}
    X --> L[gerade auf die Bahn,<br/>Aufsetzen am Socket]
```

Der Reiseflug bleibt immer drin und hat keine feste Länge. Ist die Strecke zu kurz, springt das Flugzeug aus einer *Zum Ziel*-Etappe direkt in die Etappen nach dem Reiseflug. Etappen mit *Geradeaus* fliegt es immer zu Ende.

## Grenzen und Glättung

Unter dem Graphen steht, was das Profil braucht: höchste Steig- und Sinkrate und höchster Tempowechsel.

| Einstellung | Wirkung |
|---|---|
| `bLimitsFromProfile` an (Standard) | hebt `ClimbRate`, `DescentRate` und `AirAcceleration` beim Start jedes Flugs auf diesen Bedarf plus ein Viertel, nie darunter |
| `bLimitsFromProfile` aus | die Werte unter *Aircraft › Limits* gelten genau so, auch wenn das Profil mehr braucht |
| `TurnAcceleration` (8 °/s²) | wie schnell eine Kurve auf `TurnRate` anwächst und vor dem neuen Kurs wieder ausläuft. Kleiner = weicher. 0 = sofort volle Drehrate |
| `PitchRate` (5 °/s), `PitchAcceleration` (5 °/s²) | höchste Drehrate der **Flugbahn** nach oben oder unten und wie schnell sie anwächst und ausläuft, z. B. von der Bahn in den Steigflug. Die Nase folgt der Bahn. 0 = sofort |
| `VerticalAcceleration` (400 cm/s²) | wie sanft die Bahn auf der Höhe einer Etappe ausläuft. Kleiner = früher abflachen. 0 = kein Auslaufen |

Beispiel: Kurs 160° → 280° mit `TurnRate` 20 und `TurnAcceleration` 8 dauert etwa 10 s, die Drehrate wächst in 2,5 s an und läuft vor 280° sanft aus.

Beispiel Steigflug: von 0° auf der Bahn auf 23° Steigwinkel mit `PitchRate` 5 und `PitchAcceleration` 5 dauert etwa 5 s, die Bahn biegt sich in 1 s an und läuft vor 23° aus.

`bcs.Aircraft.List` zeigt die Grenzen des laufenden Flugs.

## Senkrecht starten und landen

Ist Start- oder Zielbahn ein [senkrechter Landeplatz](../../airport/details/einrichtung.md#senkrechte-landeplätze-helikopter), gelten die Boden-Etappen dort senkrecht.

| Etappe | am senkrechten Platz |
|---|---|
| Boden am Anfang | steigt senkrecht, Länge = Höhe, Tempo = Steiggeschwindigkeit |
| Etappen nach dem Reiseflug | fliegen zum Punkt über dem Platz, *Bahnachse* wirkt wie *Zum Ziel* |
| Boden am Ende | sinkt senkrecht auf den Platz, Länge = Höhe des Punkts darüber |

Neigung: Mit `bPitchWithFlightPath` an (Standard) zeigt die Nase entlang der Flugbahn, am senkrechten Platz also nach oben bzw. unten. Aus: Das Flugzeug bleibt den ganzen Flug waagrecht, passend für Helikopter.

Beispiel Helikopter: `bPitchWithFlightPath` aus, *Takeoff* Länge 30 m, Tempo 5 m/s. *Rollout* Länge 30 m, Tempo 0. Die Etappe davor endet mit wenig Tempo, z. B. 3 m/s, damit er über dem Platz anhält.

## Werte auf 0

Jeder Wert darf 0 sein. Das Flugzeug macht dann genau das, auch wenn es seltsam aussieht.

| Wert 0 | Folge |
|---|---|
| Länge | Etappe ist sofort vorbei, Höhe springt so schnell, wie `ClimbRate` bzw. `DescentRate` erlauben |
| Tempo | das Flugzeug wird in dieser Etappe langsamer bis zum Stillstand, auch in der Luft |
| `ClimbRate`, `DescentRate` | steigt bzw. sinkt nicht |
| `TurnRate` | dreht nicht |
| `AirAcceleration`, `TurnAcceleration`, `PitchRate`, `PitchAcceleration`, `VerticalAcceleration` | keine Grenze, Wechsel sofort |

## Werte in bestehende Klassen übernehmen

| Schritt | Wo |
|---|---|
| 1. Etappen im Graphen einstellen | App, *Funktionen* |
| 2. Klasse neu schreiben, Projekt kompilieren | App, *Schreiben* |
| 3. Im Blueprint des Flugzeugs bei *Aircraft › Profile* an `FlightStages` den gelben Pfeil **Reset to default** klicken | Details-Panel |

Meldet die App beim Flugzeug *veraltete Parameter* (die Einzelwerte des alten Profils wie `takeoffRoll`), entfernt sie der Button **Veraltete Parameter entfernen** im Schritt *Funktionen*.

`FlightStages` im Details-Panel ist dieselbe Liste zum Feintuning. Änderungen dort überschreiben den Graphen, bis du zurücksetzt.

## Fehlersuche

| Problem | Prüfen |
|---|---|
| Blueprint fliegt nicht wie der Graph | `FlightStages` auf Standard zurücksetzen |
| Welche Etappe läuft gerade? | `bcs.Aircraft.Debug 1` zeigt den Namen über dem Flugzeug, `bcs.Aircraft.List` im Log |
| Kurve flacher als im Graphen | `bLimitsFromProfile` an, oder `ClimbRate` bzw. `DescentRate` erhöhen |
| Bahn knickt beim Etappenwechsel | `PitchAcceleration` kleiner, z. B. 2, und `PitchRate` kleiner |
| Flugzeug schießt über die Höhe einer Etappe | `VerticalAcceleration` kleiner, z. B. 200 |
| beim Start falsch ausgerichtet oder geneigt | *Ausrichtung am Start* (`StartHeading`) auf die Socket-Achse stellen, entlang der die Nase zeigen soll (X, −X, Y, −Y, Z, −Z), oder *zum Ziel*. Die Neigung der Achse gilt beim Start, danach folgt die Nase der Flugbahn. Zeigt die Nase danach im Flug falsch, liegt das Mesh nicht mit der Nase entlang X unter `FlightRoot` |
| Boden-Häkchen wirkt nicht | Boden gilt nur für Etappen ganz am Anfang oder ganz am Ende |
| Warnung *no flexible stage* | in `FlightStages` fehlt der Reiseflug, das Flugzeug hängt einen an |
