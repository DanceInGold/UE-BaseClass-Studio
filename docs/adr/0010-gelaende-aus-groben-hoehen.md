# 0010 Gelände aus groben Höhen und Rauschen

- **Status:** vorgeschlagen, wartet auf den Test in Unreal
- **Datum:** 2026-12-23

## Kontext

Das Land war überall 15 m hoch und endete mit einer senkrechten Kante. Es soll echte Berge, flache Strände und steile Klippen bekommen, ohne die Bildrate zu drücken und ohne riesige Pakete.

## Entscheidung

- **Höhen im selben Kartenpaket**, als zweites Verzeichnis. Alte Programme lesen das Paket weiter, alte Pakete laufen weiter, dann ohne Höhen.
- **Drei Werte je Punkt:** Höhe, Rauheit, Steilheit der Küste. Aus Rauheit wird im Spiel Rauschen, aus Steilheit Strand oder Klippe.
- **Die Küstenlinie bleibt die Wahrheit.** Höhe 0 liegt genau auf ihr, Seekarte und Bild passen zusammen.
- **Weltweit grob im Repo**, alle 9,8 km ein Punkt. Feine Höhen bis 150 m je Revier zum Nachladen.
- **Quelle Terrain Tiles** (AWS Open Data): weltweit, ohne Anmeldung, gleiches Kachelraster wie die Karte.
- **Zwei Netze:** ein sichtbares für Bild und Füße, einfache Blöcke für Schiffe. Zwei Dreiecksnetze können in der Physik nicht zusammenstoßen.

## Folgen

- **Grundkarte wächst** von 3,9 auf 10 MB.
- **Nennung der Quellen** im Spiel ist Pflicht, der Text steht im Paket.
- **Bergformen sind erfunden**, solange nur grobe Höhen da sind.
- **Offen für später:** `GetGroundAt` liefert, was eine Erkennung von Bereichen braucht.

## Alternativen

| Alternative | Für | Gegen |
|---|---|---|
| nur feine Höhen, ohne Rauschen | genau | weltweit viele GB, aus der Nähe trotzdem glatt |
| Landscape in World Partition | Werkzeuge der Engine | nicht für die ganze Erde, nicht zur Laufzeit erzeugbar |
| Copernicus DEM direkt | genauer, eine einzige Quelle | anderes Raster, GeoTIFF, viel mehr Daten |
| Nanite oder Virtual Heightfield Mesh | viele Dreiecke | nicht für Netze, die erst im Spiel entstehen |
