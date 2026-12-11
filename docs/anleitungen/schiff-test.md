# Anleitung: Terminal, Erfassungs- und Turmsystem im eigenen Schiff testen

Diese Anleitung zeigt Schritt für Schritt, wie du die drei Klassen in ein **bestehendes** Unreal-Projekt (UE 5.8) mit einem **bestehenden Schiff-Blueprint** einbaust und im Spiel prüfst. Sie geht davon aus, dass der Spieler als eigene Figur auf dem Schiff herumläuft und das Schiff dabei **nicht** steuert (nicht possessed).

Die Schritte sind auf Windows und macOS gleich. Wo sich etwas unterscheidet, steht es dabei.

## Das Wichtigste vorab: Nichts davon braucht Possession

| Klasse | Läuft ohne Spieler am Schiff? | Warum |
|---|---|---|
| Erfassungssystem (`DetectionComponent`) | Ja | Eine Scene Component am Schiff. Sie sucht im eigenen Takt um ihre Position herum und fragt nie nach Controller oder Spieler |
| Turmsystem (`TurretComponent`) | Ja | Eine Scene Component am Schiff. Sie liest im Tick die Liste des Erfassungssystems und richtet ihre Teile aus, egal wer das Schiff steuert |
| Terminal (`TerminalWidget`) | Ja, wenn es weiß, welches Schiff es zeigt | Es liest die Komponenten eines Actors. Welcher Actor das ist, legst du fest: `TargetActor`, oder `TargetActorTag`, oder als letzte Möglichkeit der eigene Pawn |

Nur die **Bedienung** im Terminal (Klick auf einen Kontakt, Mausrad zum Zoomen) braucht Eingaben eines Spielers. Alles andere läuft auch, wenn niemand hinschaut.

```mermaid
flowchart LR
    subgraph Schiff["BP_Schiff (nicht possessed)"]
        E[Erfassungssystem<br/>sucht Actors mit Tag]
        T[Turmsystem<br/>nur Ziele aus der Erfassung]
    end
    P[Spielfigur<br/>läuft auf dem Deck] -- Klick, Mausrad --> W[Terminal]
    W -- liest Kontakte --> E
    W -- SetAimTarget --> T
    E -- Liste und Auswahl --> T
    W -. TargetActor oder TargetActorTag .-> Schiff
```

> **Neu in dieser Version:** `TargetActorTag`. Bisher fiel das Terminal ohne `TargetActor` auf den eigenen Pawn zurück. Läuft der Spieler als Figur herum, ist das die Figur und nicht das Schiff, und das Terminal blieb leer. Jetzt reicht ein Tag am Schiff, z. B. `Ship`.

## 1. Vorbereitung

1. Unreal-Editor schließen.
2. Im Repo-Ordner den aktuellen Stand holen und die Pakete installieren:

   ```bash
   git pull
   pnpm install
   ```

3. Das Plugin ins Projekt legen (Pfad zu deiner `.uproject`-Datei anpassen):

   ```bash
   pnpm build:plugin --install "<Pfad>/DeinProjekt.uproject"
   ```

   Vor dem Build prüft das Skript jetzt selbst, ob die Plugin-Quellen den Unity-Build von Unreal überstehen. Liegt die Engine nicht am Standardort, hängst du `--engine "<Ordner der Engine>"` an.

4. Die App starten (`pnpm dev`), den Editor öffnen und unter **Tools > BaseClass Studio** verbinden. Im Plugin-Fenster steht, wie die App sich verbindet (Browser: Entwicklermodus und Link kopieren, Desktop-App: Projektordner eintragen und Verbinden).

## 2. Die drei Klassen anlegen und schreiben

In der App diese Klassen anlegen. Die Namen sind Vorschläge, die Konsolenbefehle unten richten sich danach.

| Klasse | Preset | Grundtyp | Bausteine, die an sein müssen |
|---|---|---|---|
| `DetectionComponent` | Erfassungssystem | Scene Component | *Ziele finden* (Tag `Enemy`), *Erfassungsliste und Auswahl*, *Debug und Konsolenbefehle* |
| `TurretComponent` | Turmsystem | Scene Component | Standardauswahl: *Teile, Sockets und Ausrichtung*, *Auslösen*, *Munition und Nachladen*, *Sperrzonen*, *Debug und Konsolenbefehle* |
| `TerminalWidget` | Terminal | User Widget | *Terminal-Grundgerüst mit Fenstern*, *Kontakt an Turmsystem übergeben*, *Debug und Konsolenbefehle* (alle Standard) |
| `TerminalMapContent` | Terminal-Inhalt | User Widget | Standard: *Inhalt-Grundgerüst*, *Inhalt: Kontaktkarte*, *Debug* |
| `TerminalStatusContent` | Terminal-Inhalt | User Widget | *Inhalt: Kontaktkarte* aus, *Inhalt: Live-Status* an |
| `TerminalNavContent` | Terminal-Inhalt | User Widget | *Inhalt: Kontaktkarte* aus, *Inhalt: Lageanzeige* an (optional) |
| `TerminalHelmContent` | Terminal-Inhalt | User Widget | *Inhalt: Kontaktkarte* aus, *Inhalt: HELM* an (Steuerstand, optional) |

Dann **In Projekt schreiben**. Die `.Build.cs` deines Moduls braucht für das Terminal diese Module, die App zeigt das auch an:

```csharp
PublicDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore", "InputCore", "Niagara" });
```

`Niagara` braucht das Turmsystem für die Effekte an den Sockets. Volumen-Effekte (VDB) und Actor-Effekte brauchen kein weiteres Modul.

Editor schließen und das Projekt bauen: unter Windows in Visual Studio oder Rider (*Development Editor*), unter macOS in Xcode oder Rider. Danach den Editor wieder öffnen.

> Schlägt der Build fehl, schick die Fehlermeldungen aus dem Ausgabefenster der IDE oder die Datei `Saved/Logs/<Projekt>.log`.

## 3. Komponenten an dein Schiff hängen

Öffne deinen bestehenden Schiff-Blueprint (unten `BP_Schiff` genannt).

1. **Tag am Schiff:** Im Blueprint *Class Defaults* öffnen, unter **Actor > Tags** einen Eintrag `Ship` anlegen. Das Terminal findet das Schiff darüber.
2. **Erfassungssystem:** *Add* > `DetectionComponent`. An einen Mast oder die Brücke hängen, damit die Position stimmt. Im Details-Panel:
   - `TargetTag` = `Enemy`
   - `ScanRadius` = z. B. `8000` (80 m), für den ersten Test lieber großzügig
3. **Turmsystem:** Erst *Add* > `TurretComponent` dort, wo der Turm sitzen soll. Dann die Teile des Turms als eigene Static Meshes **unter die `TurretComponent`** ziehen und so verschachteln wie in Blender, z. B. `SM_Sockel` direkt unter der Komponente, `SM_Drehkranz` unter `SM_Sockel`, `SM_Rohr` unter `SM_Drehkranz`. Alle auf *Movable*.

   ```text
   BP_Schiff
    ├─ ... (Rumpf und Rest, taucht in den Listen nicht auf)
    └─ TurretComponent
        └─ SM_Sockel
            └─ SM_Drehkranz
                └─ SM_Rohr
   ```

   - In den Details der Komponente **Create Sockets From Meshes** drücken. Jeder `SOCKET_`-Empty der Meshes unter dem Turm wird ein Eintrag, der Typ ist aus dem Namen geraten.
   - Pro Eintrag den **Typ** prüfen und das **bewegliche Teil** wählen: an der Gierachse den Drehkranz, an der Nickachse das Rohr oder die Wiege. Die Dropdowns zeigen nur die Meshes und Sockets unter der `TurretComponent`, nicht die des ganzen Schiffs.
   - Am Austrittspunkt die **Effektart** wählen (`EffectType`): *Niagara system*, *Volume* für eine VDB-Sequenz als Sparse Volume Texture oder *Actor* für andere gebackene Simulationen wie einen Geometry Cache aus Alembic. Wie das Volumen-Material aussieht, steht in [Preset Turmsystem](../presets/turm.md#effekte-niagara-volumen-vdb-oder-actor).
   - Für einen ersten Test reichen eine Gierachse (`MinAngle` −120, `MaxAngle` 120) und eine Nickachse (`MinAngle` −5, `MaxAngle` 60). Die Ruhelage ist die Stellung im Blueprint.
   - Wie die Meshes und Sockets in Blender aussehen müssen und was jeder Socket-Typ kann, steht in [Preset Turmsystem](../presets/turm.md).
   - Noch keine Meshes aus Blender? Zwei Würfel aus dem Editor gehen auch. Dann fehlen die Sockets, und du legst die Einträge von Hand an, sobald die Meshes Sockets haben (Static-Mesh-Editor, *Socket Manager*).
4. **Auto Possess** am Schiff bleibt, wie es ist. Für diesen Test darf es *Disabled* sein.
5. Kompilieren und speichern.

Das Schiff braucht keinen Controller. Erfassungs- und Turmsystem ticken als Komponenten von selbst, sobald das Schiff in der Welt steht.

## 4. Ziele in die Welt stellen

Stell drei oder vier beliebige Actors (z. B. Würfel) im Umkreis von 30 bis 70 m um das Schiff. Jeder bekommt unter **Actor > Tags** den Eintrag `Enemy`. Gib ihnen sprechende Namen im Outliner, z. B. `Ziel_Nord`, `Ziel_Ost`, damit die Konsolenbefehle sie leicht finden.

## 5. Erst ohne Terminal prüfen

Spiel starten (*Play in Editor*), als deine normale Spielfigur, nicht im Schiff. Konsole mit `^` (deutsche Tastatur) bzw. `` ` `` öffnen.

| Befehl | Was du sehen solltest |
|---|---|
| `bcs.Detection.Debug 1` | Kreis für die Reichweite, Linien zu allen erfassten Zielen, das gewählte rot |
| `bcs.Detection.List` | Im Output Log: Status `Detected` oder `Tracking` und die Liste der Ziele mit Abstand |
| `bcs.Detection.Select Nord` | Das Ziel mit `Nord` im Namen wird gewählt (Status `Tracking`) |
| `bcs.Turret.Sockets` | Oben die Meshes unter der `TurretComponent`, dann jeder Socket mit Typ, `socket found 1` und `pivot 1` bei den Achsen. Eine 0 heißt: Name oder bewegliches Teil stimmt nicht |
| `bcs.Turret.Targets` | Das genutzte Erfassungssystem und genau die Ziele, die auch `bcs.Detection.List` zeigt |
| `bcs.Turret.Debug 1` | Achsgrenzen, Blickrichtung, Austrittspunkte, Sperrzonen und eine Linie zum Ziel |
| `bcs.Turret.Aim Ost` | Drehkranz und Rohr richten sich auf `Ziel_Ost` aus |
| `bcs.Turret.Aim Wuerfel` | Ein Actor **ohne** Tag `Enemy` wird abgelehnt: `no detected actor matches` |
| `bcs.Turret.List` | Im Output Log: Ziel, Winkel, ausgerichtet, Ruhelage, Munition, Grund für eine Auslösesperre |
| `bcs.Turret.AimClear` | Ziel frei, das Turmsystem fährt **sofort** in die Ruhelage und bleibt dort, bis ein neues Ziel kommt |
| `bcs.Turret.Effect all` | Effekt und Sound an allen Austrittspunkten und Auswürfen, ohne auszulösen. So prüfst du Niagara, Volumen und Actor getrennt vom Rest |
| `bcs.Turret.Fire` | Einmal auslösen mit Effekt, Rückstoß und Hülse, sonst steht der Grund im Log |

Wenn das klappt, ist bewiesen, dass beide Komponenten ohne Possession laufen.

> Das Turmsystem folgt standardmäßig auch der Auswahl des Erfassungssystems (`bFollowDetectionSelection`). Nach `bcs.Detection.Select Nord` richtet es sich also von selbst auf `Ziel_Nord` aus. Soll es nur Ziele vom Terminal nehmen, schalte das aus.

## 6. Terminal anlegen

Das Terminal besteht aus **Fenstern**, die fest sitzen und sich nicht schließen lassen. Jedes Fenster zeigt einen von mehreren **Inhalten** und wechselt per Reiter, Taste, Blueprint oder Konsole. Die Inhalte sind eigene kleine Widgets.

1. **Inhalte anlegen.** *Content Browser* > *Add* > *User Interface* > *Widget Blueprint*:
   - `WBP_Map` mit Elternklasse `TerminalMapContent`. Mehr braucht es nicht: Ohne Layout zeichnet die Karte über den ganzen Inhalt. Wer eine Liste daneben möchte, legt eine *Horizontal Box* mit einem Border `ContactMap` (Fill 2) und einem Text `ContactListText` (Fill 1) an.
   - `WBP_Status` mit Elternklasse `TerminalStatusContent`, darin ein *Text* namens `StatusListText` (Schriftgröße etwa 18 bis 24, *Auto Wrap Text*).
   - Optional `WBP_Nav` mit Elternklasse `TerminalNavContent` und Texten `HeadingText`, `SpeedText`, `PositionText`.
   - Optional `WBP_Helm` mit Elternklasse `TerminalHelmContent`. Das Layout darf leer bleiben, der Steuerstand zeichnet Kompass, Krängung, Ruder, Fahrhebel und Status selbst. Knöpfe für die Drohne rufen `ToggleDrone` bzw. `SwitchDroneMode`.
   - Bei `WBP_Map` in den *Class Defaults* `LabelFont` = z. B. `Roboto` setzen, sonst stehen auf der Karte keine Namen.
2. **Terminal anlegen.** Widget Blueprint `WBP_Terminal` mit Elternklasse `TerminalWidget`. Das Layout darf **leer bleiben**: Für Standardpositionen legt das Terminal die Fenster selbst an. Vorschaugröße im Designer auf **Custom 1024 × 1024** stellen (für Weg B).
3. Im Details-Panel von `WBP_Terminal` (*Class Defaults*):
   - `TargetActorTag` = `Ship`.
   - Unter **Windows** zwei Einträge anlegen:

   ```text
   Windows
    ├─ [0] Slot: Left        Contents: [WBP_Map]                SwitchKey: F1   Show Tabs: ✓
    └─ [1] Slot: Right       Contents: [WBP_Status], [WBP_Map]  SwitchKey: F2   Show Tabs: ✓
   ```

   - *Slot* ist ein Dropdown: Standardpositionen (`Full`, `Left`, `Right`, `Top`, `Bottom`, `TopLeft`, `TopRight`, `BottomLeft`, `BottomRight`, `Center`) und alle benannten Bereiche deines Layouts.
   - Der erste Inhalt eines Fensters ist der Standard. Das rechte Fenster zeigt also erst den Status und wechselt per Reiter oder `F2` auf eine zweite Karte.
   - *Source* bleibt leer. Damit liest der Inhalt alle Komponenten des Schiffs. Mit z. B. `Front` liest er nur Komponenten, deren Name `Front` enthält.
4. `WBP_Terminal` auf *Visible* stellen, sonst kommen Klicks auf die Reiter nicht an.

> **Eigenes Layout statt Standardpositionen:** Im Designer Bereiche anlegen (z. B. ein Border `Win_Radar` in einem Canvas Panel, Größe über den Slot) und den Namen als *Slot* eintragen. Das Fenster füllt den Bereich. Standardpositionen und eigene Bereiche lassen sich mischen.

Jetzt gibt es zwei Wege, das Terminal anzuzeigen. Für den ersten Test ist **A** einfacher.

### A. Terminal auf dem Bildschirm (zum Testen)

In deiner Spielfigur oder im Level Blueprint bei *BeginPlay*:

1. *Create Widget* mit Klasse `WBP_Terminal`, *Owning Player* = *Get Player Controller (0)*.
   - Optional direkt am Knoten `Target Actor` mit einer Referenz auf das Schiff belegen. Dann brauchst du den Tag nicht.
2. *Add to Viewport*.
3. *Set Show Mouse Cursor* = an und *Set Input Mode Game And UI*, damit du weiter laufen und trotzdem klicken kannst.

### B. Terminal als Bildschirm auf dem Schiff (wie im fertigen Spiel)

1. Im `BP_Schiff` eine **Widget Component** an die Konsole auf der Brücke hängen und einstellen:

   | Einstellung | Wert | Warum |
   |---|---|---|
   | *Widget Class* | `WBP_Terminal` | |
   | *Space* | *World* | Bildschirm im Raum statt über dem HUD |
   | *Draw Size* | **1024 × 1024** | Auflösung in **Pixeln**. Mehr Pixel = schärfer |
   | *Draw at Desired Size* | aus | sonst ignoriert die Komponente die Draw Size |
   | *Scale* (Transform) | **0,08** in X, Y und Z | macht aus 1024 Pixeln rund 82 cm |
   | *Blend Mode* | *Opaque* oder *Masked* | schärfer und günstiger als *Transparent* |
   | *Tick When Offscreen* | an | sonst friert das Bild ein, wenn du wegschaust |

   **Draw Size und Scale gehören zusammen:** Unreal setzt ein Pixel der Draw Size gleich einem Zentimeter in der Welt. 800 × 800 bei Scale 1 ergibt also einen 8 m großen Bildschirm, das ist das „zehnmal zu groß“. Über die Scale machst du ihn klein, die Draw Size bestimmt nur die Schärfe. Faustregel: **Scale = gewünschte Breite in cm ÷ Draw Size**, also für 60 cm bei 1024 Pixeln 0,06, für 1,2 m bei 2048 Pixeln 0,06.

   Unscharf oder grob wirkt es, wenn wenige Pixel auf eine große Fläche gestreckt werden (kleine Draw Size, große Scale) oder wenn im Widget *Fill Screen* eingestellt war und Texte für einen Monitor mit 1920 Pixeln gedacht sind. Darum oben die Vorschau auf 1024 × 1024 stellen und die Schriftgrößen danach wählen.
2. Im Event Graph des Schiffs bei *BeginPlay*: Widget Component > *Get User Widget Object* > *Cast To TerminalWidget* > **Set Terminal Actor** (Self). Damit zeigt jeder Bildschirm immer sein eigenes Schiff, auch bei mehreren Schiffen. Alternativ reicht der Tag aus Schritt 6.3, wenn es nur ein Schiff mit dem Tag gibt.
3. In deiner Spielfigur eine **Widget Interaction Component** an die Kamera hängen (*Interaction Source* = *World*, *Interaction Distance* z. B. 300). Bei linker Maustaste *Press Pointer Key* / *Release Pointer Key* mit *Left Mouse Button* aufrufen, für das Mausrad *Scroll Wheel* mit dem Achsenwert.
4. **Tasten zum Wechseln (F1, F2):** Ein Bildschirm im Raum hat keinen Tastaturfokus. Darum in der Spielfigur bei *F1* bzw. *F2*: Widget Component > *Get User Widget Object* > *Cast To TerminalWidget* > **Handle Terminal Key** mit der Taste. Reiter funktionieren auch ohne das per Klick.

So bekommt das Terminal Klicks, Zoom und Tasten von der Figur, die davorsteht, während das Schiff selbst von niemandem gesteuert wird.

## 7. Terminal prüfen

| Was | Erwartung |
|---|---|
| Fenster | Links die Karte, rechts der Status, jeweils mit Rahmen und einer Reiterleiste. Der aktive Reiter ist heller |
| Klick auf den Reiter *Map* rechts oder `F2` | Das rechte Fenster zeigt jetzt auch eine Karte. Zoom und Ansicht der beiden Karten sind unabhängig |
| Karte | Ringe mit Kreuz, das Schiff als cyan Kreis in der Mitte, die Ziele als orange Rauten |
| Mausrad über der Karte oder `bcs.TerminalMap.Zoom 40` | Kartenradius ändert sich (hier auf 40 m) |
| Klick auf eine Raute | Sie wird rot, **in beiden Karten**, weil die Auswahl dem ganzen Terminal gehört. Das Erfassungssystem wählt dasselbe Ziel (`bcs.Detection.List` zeigt `Tracking`) |
| Übergabe ans Turmsystem | Ein Ring um die gewählte Raute, das Turmsystem richtet sich auf das Ziel aus. Ein Actor ohne Tag `Enemy` taucht gar nicht erst auf der Karte auf |
| `bcs.Turret.AimClear` | Das Turmsystem fährt sofort in die Ruhelage. Der Ring bleibt, bis du einen anderen Kontakt wählst |
| Status | Live-Status der Komponenten des Schiffs, z. B. online, überhitzt, beschädigt |
| Herumlaufen | Alles läuft weiter, auch wenn du dich vom Terminal entfernst |

Helfer in der Konsole:

| Befehl | Wirkung |
|---|---|
| `bcs.Terminal.Debug 1` | Statuszeile pro Terminal: Actor, Auswahl und welcher Inhalt in welchem Fenster zu sehen ist |
| `bcs.Terminal.Windows` | Jedes Fenster: Platz gefunden oder `NO PLACE`, Standardposition oder Layout, alle Inhalte |
| `bcs.Terminal.Show Right Map` | Wechselt das Fenster `Right` auf den Inhalt *Map* (auch `next`, `default` oder eine Nummer) |
| `bcs.Terminal.Contents` | Zustand aller Inhalte: Quelle, sichtbar, Werte |
| `bcs.Terminal.List` | Welcher Actor angezeigt wird, alle Quellen, Auswahl und Fenster ins Output Log |
| `bcs.Terminal.Select Nord` | Wählt einen Kontakt für alle Fenster |
| `bcs.Terminal.HandOver` | Übergibt die Auswahl an die Turmsysteme und meldet, wie viele sie angenommen haben |
| `bcs.TerminalMap.List` | Alle Kontakte der Karte mit Entfernung, Peilung und Kartenposition |
| `bcs.TerminalMap.Debug 1` | Statuszeile der Karte und grüne Klickkreise um jede Raute |

## 8. Fehlersuche

| Problem | Ursache und Abhilfe |
|---|---|
| Fenster fehlt, `bcs.Terminal.Windows` zeigt `NO PLACE` | *Slot* ist weder eine Standardposition noch der Name eines Bereichs im Layout. Oder das Layout hat als Wurzel ein Element, das kein weiteres Kind aufnimmt (z. B. ein Border mit Inhalt): dann eine Overlay oder ein Canvas Panel als Wurzel nehmen |
| Fenster da, aber leer, `NOT CREATED` | Beim Inhalt ist keine Klasse eingetragen |
| Reiter reagieren nicht | `WBP_Terminal` nicht *Visible*, oder (Weg B) keine Widget Interaction Component |
| Terminal leer, `bcs.Terminal.List` zeigt keinen Actor oder deine Spielfigur | Weder `TargetActor` noch `TargetActorTag` gesetzt, oder der Tag am Schiff fehlt bzw. ist anders geschrieben. Tag prüfen oder *Set Terminal Actor* aufrufen |
| Karte zeigt das Schiff, aber keine Kontakte | `bcs.Detection.List` prüfen. Leer: Tag der Ziele stimmt nicht mit `TargetTag` überein oder `ScanRadius` zu klein |
| Klick tut nichts | Widget nicht *Visible*, kein Eingabemodus für UI (Weg A) oder keine Widget Interaction Component (Weg B) |
| Dropdowns am Turmsystem leer oder Log `is not attached below the turret component` | Die Turm-Meshes hängen nicht unter der `TurretComponent`. Im Blueprint darunter ziehen |
| Volumen-Effekt nicht zu sehen | `bcs.Turret.Effect all` und das Output Log prüfen. Material muss *Material Domain* Volume haben, `VolumeEndFrame` größer als `VolumeStartFrame`, Größe über `VolumeTransform` |
| Turmsystem dreht sich nicht | `bcs.Turret.Sockets`: ein Socket nicht gefunden oder `pivot 0` (kein bewegliches Teil gewählt). `bcs.Turret.Targets`: Ziel nicht in der Liste des Erfassungssystems. Oder das Ziel liegt außerhalb von `MinAngle`/`MaxAngle` bzw. in einer Sperrzone |
| `bcs.Terminal.HandOver` meldet 0 angenommen | Das Turmsystem lehnt Ziele ab, die nicht in der Liste seines Erfassungssystems stehen. Hat der Turm ein eigenes Erfassungssystem, zählt nur dessen Liste |
| Dreht sich um die falsche Achse | Empty in Blender nicht mit X nach vorn und Z nach oben. *Axis* und *Forward* am Socket-Eintrag einstellen |
| Bildschirm am Schiff riesig und unscharf | Draw Size ist in Pixeln, 1 Pixel = 1 cm. Draw Size 1024 × 1024 und Scale 0,08 (siehe Weg B) |
| Bildschirm auf dem Schiff aktualisiert nicht | An der Widget Component *Tick When Offscreen* einschalten oder näher herangehen |
| Build-Fehler „hat bereits einen Funktionsrumpf“ | Doppelte Hilfsfunktion im Unity-Build. Mit dem aktuellen Stand behoben; `pnpm check:unity` prüft die Plugin-Quellen |

Wenn etwas anders aussieht als hier beschrieben, schick die Ausgabe von `bcs.Terminal.List`, `bcs.Terminal.Contents`, `bcs.Detection.List`, `bcs.Turret.List` und `bcs.Turret.Sockets` aus dem Output Log.
