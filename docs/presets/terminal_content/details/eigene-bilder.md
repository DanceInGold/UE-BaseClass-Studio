# 🪟 Terminal-Inhalt · Eigene Bilder

← [Terminal-Inhalt](../README.md)

Die gezeichneten Symbole sind der Standard. Jedes lässt sich durch ein eigenes Bild (Textur oder Material) ersetzen. Leer heißt: gezeichnetes Symbol.

| Inhalt | Bild | Ersetzt | So muss das Bild aussehen |
|---|---|---|---|
| HELM | `HullImage` | Rumpf im Querschnitt der Krängung | von hinten, Kiel unten, Rollachse in der Bildmitte. Breite folgt der Anzeige, Höhe dem Seitenverhältnis von *Image Size* |
| HELM | `ShipImage` | Pfeil auf der Kompassrose | von oben, Bug oben, quadratisch |
| HELM | `RoseImage` | Kompassrose mit Strichen und Buchstaben | Norden oben, quadratisch, füllt das Bild |
| Kontaktkarte | `ShipImage` | eigenes Schiff in der Mitte | von oben, Bug oben, quadratisch |
| Kontaktkarte | `ContactImage` | Rauten der Kontakte | weiß zeichnen, wird mit `ContactColor` bzw. `SelectedColor` eingefärbt |

Wo: im Details-Panel des Inhalts unter *Helm › Images* bzw. *Map › Images*.

Die Bilder drehen sich wie die Symbole (Rumpf mit der Krängung, Schiff mit dem Kurs, Rose bei *Kurs oben*) und werden mit der [Helligkeit](../../terminal/details/helligkeit.md) verrechnet. PNG mit Transparenz eignet sich am besten.

| Problem | Abhilfe |
|---|---|
| Bild erscheint nicht | im richtigen Feld des **Inhalts** eingetragen, nicht im Terminal? |
| Material bleibt leer | *Material Domain* muss *User Interface* sein |
