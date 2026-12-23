# 0009 Weltsystem mit Kacheln zur Laufzeit

- **Status:** vorgeschlagen, wartet auf den Test in Unreal
- **Datum:** 2026-12-22

## Kontext

Die ganze Erde soll in einem Level befahrbar sein, im Maßstab 1:1, ohne Ladebildschirm und ohne sichtbare Naht bei 180°. Dieselbe Küste soll draußen stehen, auf der Seekarte liegen und Echos geben. Die Welt ist 40.075 km breit, von Hand oder als Landscape lässt sich das nicht bauen.

## Entscheidung

- **Küsten aus einem eigenen Kachelpaket** (`.bcsmap`), das ein Node-Skript offline baut. Das Spiel lädt nur Kacheln um das Schiff und baut daraus Meshes.
- **World Partition nur für Handgebautes.** Beide benutzen dasselbe Raster von 611,5 m, wissen aber nichts voneinander.
- **Naht durch Versatz.** 50 km hinter 180° wandert alles Bewegliche im selben Bild um eine Weltbreite. Klassen mit gemerkten Orten erfüllen `IBcsWorldShift`.
- **Zonen als eigene Datei** (`WorldZones.json`), angelegt in der App, gelesen vom Spiel.
- **Weltkarte in der App**, nicht als zweite Oberfläche im Editor. Das Plugin hat dafür einen Knopf ([ADR 0001](0001-plugin-plus-app.md)).

## Folgen

- **Eine Quelle für alles.** Karte, Echo und Küste können nicht auseinanderlaufen.
- **Klein im Repo.** Nur die Grundkarte (10 MB mit Höhen, siehe [ADR 0010](0010-gelaende-aus-groben-hoehen.md)) liegt bei, genaue Pakete baut jeder selbst.
- **Neue Pflicht für Klassen mit gemerkten Orten.** Ohne `IBcsWorldShift` zeigen sie nach dem Versatz auf die andere Seite der Welt.
- **Verlass auf große Koordinaten** (Large World Coordinates) bis 20.000 km. Das ist erst nach dem Test in Unreal sicher.
- **OpenStreetMap verpflichtet** zur Nennung im Spiel.

## Alternativen

| Alternative | Für | Gegen |
|---|---|---|
| Welt als Landscape in World Partition | Werkzeuge der Engine | Millionen Zellen, für die ganze Erde nicht machbar |
| Ursprung verschieben (*World Origin Rebasing*) | kleine Zahlen überall | mit Large World Coordinates nicht mehr nötig, löst die Naht nicht |
| Cesium for Unreal | fertige Weltkugel | gekrümmte Welt, Internet im Spiel, neue Abhängigkeit |
| fertiges Format (PMTiles, MVT) | bekannte Werkzeuge | Dekoder in C++ nötig, Dreiecke müssten im Spiel entstehen |
