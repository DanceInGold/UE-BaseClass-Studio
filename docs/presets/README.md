# Presets auf einen Blick

Ein Preset ist eine Vorlage für eine Unreal-Klasse. Du wählst es in der App, schaltest Bausteine an oder aus und schreibst die Klasse ins Projekt. Alle Werte stellst du danach im **Details-Panel** des Blueprints ein.

**Weiterlesen:** [Einrichtung und Verbindungen](setup.md) · [Kurzreferenz](kurzreferenz.md) (alle Properties, Funktionen, Konsolenbefehle) · [Systembasis und allgemeine Bausteine](bausteine.md) · [Multiplayer](multiplayer.md)

## So hängt alles zusammen

```mermaid
flowchart LR
    Figur[Spielfigur] -- E --> Platz[Terminal-Platz]
    Platz -- Tasten --> Bewegung[Schiffsbewegung]
    Erfassung[Erfassungssystem] -- Kontakte --> Terminal
    Terminal -- Auswahl --> Erfassung
    Terminal -- Ziel --> Turm[Turmsystem]
    Erfassung -- Liste --> Turm
    Bewegung -- Fahrt, Kurs --> Terminal
    Drohne[Drohnenkamera] -- Zustand --> Terminal
    Health[Lebenspunkte] -- Zustand --> Terminal
```

Klassen kennen sich nicht direkt. Sie lesen Werte **per Name** aus der `Data`-Struct der anderen Klasse. Darum kann man jede Klasse weglassen oder durch eine eigene ersetzen.

## Für jede Klasse gleich

- **An/Aus (Components):** `bStartEnabled` im Editor, `bcs.<Kurzname>.Enable 0|1` in der Konsole.
- **Debug:** CVar `bcs.<Kurzname>.Debug 1` zeichnet Infos im Viewport, `bcs.<Kurzname>.List` schreibt den Zustand ins Log. Nicht in Shipping-Builds.
- **Tasten:** Klassen mit Eingaben legen ihre Input Actions selbst an (Knopf *Create Input Assets*).

---

## Schiff und Steuerung

### Schiffsbewegung · [Details](schiff-und-figur.md#schiffsbewegung)

Fährt und lenkt ein Schiff mit Maschine, Ruder und Krängung.

- **Wofür:** jedes fahrbare Wasserfahrzeug, mit Water-Plugin oder ohne.
- **Im Editor:** `MaxSpeedKnots` Höchstfahrt · `AccelerationTime` wie träge es anfährt · `TurningCircleDiameter` wie eng es dreht · `MaxHeelAngle` Schräglage in der Kurve · `MoveMode` Physik oder kinematisch · `RollDamping`/`PitchDamping` gegen Schaukeln.
- **Verbindung:** bekommt Tasten vom Terminal-Platz, liefert Fahrt, Kurs, Ruder und Krängung an HELM.

### Terminal-Platz · [Details](schiff-und-figur.md#terminal-platz-possessbar)

Ein Sitzplatz an einer Konsole. Die Figur drückt E, die Kamera fährt an den Platz.

- **Wofür:** Brücke, Steuerstand, jede Konsole, an der man etwas bedient.
- **Im Editor:** Lage der Komponente = Kameraposition · `ControlFilter` welche Komponenten gesteuert werden · `LookYawLimit`/`LookPitchLimit` Umsehen begrenzen · `ExitOffset` wo man beim Verlassen landet.
- **Verbindung:** gibt die Tasten an alle Komponenten mit `IBcsControllable` weiter (z. B. Schiffsbewegung). Die Spielfigur findet ihn über `IBcsInteractable`.

### Drohnenkamera · [Details](schiff-und-figur.md#drohnenkamera)

Kamera, die vom Schiff aufsteigt, es umkreist oder frei fliegt.

- **Wofür:** Außenansicht des eigenen Schiffs.
- **Im Editor:** Lage der Komponente = Startpunkt · `OrbitDistance`, `MinDistance`, `MaxDistance` Zoom · `bFollowShipYaw` dreht mit dem Schiff · `FreeAreaExtent` Bereich im freien Flug.
- **Verbindung:** HELM zeigt ihren Zustand und kann sie starten (`ToggleDrone`).

### Spielfigur · [Details](schiff-und-figur.md#spielfigur-ego-perspektive)

Ego-Figur, die ruhig auf einem fahrenden Deck läuft.

- **Wofür:** Crew an Bord, Erkunden des Schiffs.
- **Im Editor:** `WalkSpeed`/`SprintSpeed` · `InteractDistance` Reichweite für E · `bCameraFollowsDeckTilt` Kamera neigt sich mit dem Deck.
- **Verbindung:** benutzt alles mit `IBcsInteractable`, z. B. den Terminal-Platz.

## Systeme

### Erfassungssystem · [Details](erfassung.md)

Findet Actors in Reichweite, sortiert nach Entfernung, und hält eine Auswahl.

- **Wofür:** Kontakte für Terminal und Turmsystem liefern.
- **Im Editor:** `ScanRadius` Reichweite · `TargetTag` oder `TargetClass` was erfasst wird · `ScanInterval` wie oft gesucht wird · `bAutoSelect` nächsten Kontakt automatisch wählen.
- **Verbindung:** liefert `DetectedActors` und `SelectedTarget` an Turmsystem und Terminal. Das Terminal setzt die Auswahl zurück.

### Turmsystem · [Details](turm.md)

Richtet bewegliche Teile auf ein Ziel aus und löst aus, mit Munition und Überhitzung.

- **Wofür:** drehbare Aufbauten mit Gier- und Nickachse, Rückstoß, Klappen, Effekten.
- **Im Editor:** `Sockets` (Knopf *Create Sockets From Meshes*) mit Drehbereich und Tempo pro Achse · `FireRate`, `FirePattern` · `MaxAmmo`, `ReloadTime` · `BlockZones` Bereiche ohne Auslösen · `bFollowDetectionSelection` folgt der Auswahl.
- **Verbindung:** nimmt nur Ziele aus der Liste eines Erfassungssystems (`DetectionSource`). Bekommt sein Ziel vom Terminal.

### Lebenspunkte und Schaden · [Details](health.md)

Trefferzonen pro Mesh mit Panzerung, Schadensstufen und Zerstörung.

- **Wofür:** alles, was beschädigt werden kann.
- **Im Editor:** `Zones` (Knopf *Create Zones From Meshes*) · pro Zone `MaxHealth`, `bCritical`, `Stages` (Ersatz-Mesh, Rauch) · `DestroyOwnerAfter` an der Komponente.
- **Verbindung:** liefert `HealthRatio` und `bDead`, die HELM und Live-Status anzeigen. Nimmt auch normalen Unreal-Schaden an (`ApplyPointDamage`, `ApplyRadialDamage`).

### Energie · [Details](energie.md)

Energiekern mit Leistung, Last und Überlast-Abschaltung.

- **Wofür:** ein einfaches Energienetz an Bord.
- **Im Editor:** `MaxOutput` Leistung · `OverloadFactor` ab wann abgeschaltet wird.
- **Verbindung:** Verbraucher melden ihre Last mit `RegisterLoad` an. Jedes System hat dafür `PowerDraw`.

### Navigation · [Details](navigation.md)

Wegpunkte, Kurs, Autopilot-Schalter und Kollisionswarnung.

- **Wofür:** Kursinfo für Anzeige, KI oder Autopilot. Bewegt selbst nichts.
- **Im Editor:** `Waypoints` · `AcceptRadius` ab wann ein Wegpunkt erreicht ist · `WarnDistance`.
- **Verbindung:** andere Klassen lesen `CurrentWaypoint`, `Heading` und `bCollisionWarning`.

### Antrieb · [Details](antrieb.md)

Einfacher Schub mit Treibstoff und Boost.

- **Wofür:** Fahrzeuge ohne Wasserphysik, schnelle Prototypen.
- **Im Editor:** `MaxSpeed` · `Acceleration` · `FuelCapacity`, `BurnRate`.
- **Verbindung:** liefert `CurrentSpeed`, `Throttle`, `FuelRatio` für Anzeigen. Für Schiffe besser die Schiffsbewegung.

## Bedienung (Widgets)

### Terminal · [Details](terminal.md)

Bedienpult mit festen Fenstern, deren Inhalt per Reiter oder Taste wechselt.

- **Wofür:** Konsolen, Cockpits, Steuerstände.
- **Im Editor:** `Windows` (pro Fenster Position, Inhalte, Taste) · `TargetActor`/`TargetActorTag` welches Schiff · `bAutoHandOver` Auswahl ans Turmsystem geben · `FrameColor`.
- **Verbindung:** hält die gemeinsame Auswahl für alle Fenster, gibt sie an Erfassungs- und Turmsystem weiter.

### Terminal-Inhalt · [Details](terminal.md#inhalte)

Ein Inhalt für ein Terminal-Fenster. Pro Klasse ein Typ: **Kontaktkarte**, **Lageanzeige**, **Live-Status** oder **HELM**.

- **Wofür:** Karte mit Kontakten, Kurs und Fahrt, Zustand aller Systeme, Steuerstand.
- **Im Editor:** `Label` Name im Reiter · Karte: `MapRange`, `bHeadingUp` · HELM: *Helm › Parts* Teile an/aus, Farben · Status: `DamagedBelow`.
- **Verbindung:** liest über das Terminal. Karte nutzt das Erfassungssystem, HELM die Schiffsbewegung und Drohnenkamera, Status alle Systeme.

### Anzeige · [Details](anzeige.md)

Widget-Basis, die Werte einer anderen Klasse in Textfelder schreibt.

- **Wofür:** einfache HUD-Elemente und Instrumente.
- **Im Editor:** Quelle und Felder im Baustein *Werte lesen von …* (in der App) · Layout im UMG-Designer.
- **Verbindung:** liest die `Data` einer beliebigen Klasse. Textfeld `<Wert>Text` wird automatisch befüllt.

## Sonstiges

### Leer · [Details](leer.md)

Keine Themen-Funktionen, nur Systembasis und [allgemeine Bausteine](bausteine.md).

- **Wofür:** eigene Objekte und Prototypen für neue Presets.
- **Verbindung:** frei über *Werte lesen von …* und *Ziele finden*.
