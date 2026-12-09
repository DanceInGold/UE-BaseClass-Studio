# Anleitung: Terminal, Erfassungs- und Turmsystem im eigenen Schiff testen

Diese Anleitung zeigt Schritt für Schritt, wie du die drei Klassen in ein **bestehendes** Unreal-Projekt (UE 5.8) mit einem **bestehenden Schiff-Blueprint** einbaust und im Spiel prüfst. Sie geht davon aus, dass der Spieler als eigene Figur auf dem Schiff herumläuft und das Schiff dabei **nicht** steuert (nicht possessed).

Die Schritte sind auf Windows und macOS gleich. Wo sich etwas unterscheidet, steht es dabei.

## Das Wichtigste vorab: Nichts davon braucht Possession

| Klasse | Läuft ohne Spieler am Schiff? | Warum |
|---|---|---|
| Erfassungssystem (`DetectionComponent`) | Ja | Eine Scene Component am Schiff. Sie sucht im eigenen Takt um ihre Position herum und fragt nie nach Controller oder Spieler |
| Turmsystem (`TurretComponent`) | Ja | Eine Scene Component am Schiff. Sie dreht sich im Tick zu ihrem Ziel, egal wer das Schiff steuert |
| Terminal (`TerminalWidget`) | Ja, wenn es weiß, welches Schiff es zeigt | Es liest die Komponenten eines Actors. Welcher Actor das ist, legst du fest: `TargetActor`, oder `TargetActorTag`, oder als letzte Möglichkeit der eigene Pawn |

Nur die **Bedienung** im Terminal (Klick auf einen Kontakt, Mausrad zum Zoomen) braucht Eingaben eines Spielers. Alles andere läuft auch, wenn niemand hinschaut.

```mermaid
flowchart LR
    subgraph Schiff["BP_Schiff (nicht possessed)"]
        E[Erfassungssystem<br/>sucht Actors mit Tag]
        T[Turmsystem<br/>dreht sich zum Ziel]
    end
    P[Spielfigur<br/>läuft auf dem Deck] -- Klick, Mausrad --> W[Terminal]
    W -- liest Kontakte --> E
    W -- SetAimTarget --> T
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

In der App drei Klassen anlegen. Die Namen sind Vorschläge, die Konsolenbefehle unten richten sich danach.

| Klasse | Preset | Grundtyp | Bausteine, die an sein müssen |
|---|---|---|---|
| `DetectionComponent` | Erfassungssystem | Scene Component | *Ziele finden* (Tag `Enemy`), *Erfassungsliste und Auswahl*, *Debug und Konsolenbefehle* |
| `TurretComponent` | Turmsystem | Scene Component | *Auf Ziel ausrichten*, **Ausrichtungspunkt von außen**, *Debug und Konsolenbefehle* |
| `TerminalWidget` | Terminal | User Widget | *Terminal-Grundgerüst*, *Kontaktkarte*, *Kontakt an Turmsystem übergeben*, *Live-Status*, *Debug und Konsolenbefehle* (alle Standard) |

Dann **In Projekt schreiben**. Die `.Build.cs` deines Moduls braucht für das Terminal diese Module, die App zeigt das auch an:

```csharp
PublicDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore", "InputCore" });
```

Editor schließen und das Projekt bauen: unter Windows in Visual Studio oder Rider (*Development Editor*), unter macOS in Xcode oder Rider. Danach den Editor wieder öffnen.

> Schlägt der Build fehl, schick die Fehlermeldungen aus dem Ausgabefenster der IDE oder die Datei `Saved/Logs/<Projekt>.log`.

## 3. Komponenten an dein Schiff hängen

Öffne deinen bestehenden Schiff-Blueprint (unten `BP_Schiff` genannt).

1. **Tag am Schiff:** Im Blueprint *Class Defaults* öffnen, unter **Actor > Tags** einen Eintrag `Ship` anlegen. Das Terminal findet das Schiff darüber.
2. **Erfassungssystem:** *Add* > `DetectionComponent`. An einen Mast oder die Brücke hängen, damit die Position stimmt. Im Details-Panel:
   - `TargetTag` = `Enemy`
   - `ScanRadius` = z. B. `8000` (80 m), für den ersten Test lieber großzügig
3. **Turmsystem:** *Add* > `TurretComponent`. An die Stelle des Turms auf dem Deck hängen. Damit du die Drehung siehst, hänge darunter ein **Static Mesh** als Kind an, z. B. einen länglichen Würfel als „Rohr“, der entlang X zeigt.
   - `TurnSpeed` z. B. `90` °/s, `MaxYawFromRest` z. B. `120` °
   - Die Ruhelage ist die Ausrichtung, die die Komponente im Blueprint hat.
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
| `bcs.Turret.Debug 1` | Reichweite, grüne Zielrichtung, rote Linie zum Ziel |
| `bcs.Turret.Aim Ost` | Das Turmsystem dreht sich zu `Ziel_Ost`, das Rohr-Mesh dreht sich mit |
| `bcs.Turret.List` | Im Output Log: aktuelles Ziel und Ausrichtungspunkt |
| `bcs.Turret.AimClear` | Ausrichtungspunkt frei. Das Turmsystem nimmt wieder seine eigene Zielsuche oder bleibt stehen, wenn es keine hat |

Wenn das klappt, ist bewiesen, dass beide Komponenten ohne Possession laufen.

## 6. Terminal anlegen

1. *Content Browser* > *Add* > *User Interface* > *Widget Blueprint*, als Elternklasse `TerminalWidget` wählen. Name: `WBP_Terminal`.
2. Im Designer:
   - Eine **Size Box** 400 × 400 mit dem Namen `ContactMap`. Darin zeichnet das Terminal die Karte.
   - Einen **Text** mit dem Namen `ContactListText` und einen mit `StatusListText`. Die Namen müssen genau stimmen. Fehlt ein Element, bleibt nur dieses leer.
   - Die oberste Ebene muss auf *Visible* stehen, sonst kommen keine Klicks an.
3. Im Details-Panel des Widgets (*Class Defaults*) `TargetActorTag` = `Ship` setzen.

Jetzt gibt es zwei Wege, das Terminal anzuzeigen. Für den ersten Test ist **A** einfacher.

### A. Terminal auf dem Bildschirm (zum Testen)

In deiner Spielfigur oder im Level Blueprint bei *BeginPlay*:

1. *Create Widget* mit Klasse `WBP_Terminal`, *Owning Player* = *Get Player Controller (0)*.
   - Optional direkt am Knoten `Target Actor` mit einer Referenz auf das Schiff belegen. Dann brauchst du den Tag nicht.
2. *Add to Viewport*.
3. *Set Show Mouse Cursor* = an und *Set Input Mode Game And UI*, damit du weiter laufen und trotzdem klicken kannst.

### B. Terminal als Bildschirm auf dem Schiff (wie im fertigen Spiel)

1. Im `BP_Schiff` eine **Widget Component** an die Konsole auf der Brücke hängen. *Widget Class* = `WBP_Terminal`, *Space* = *World*, *Draw Size* z. B. 800 × 800.
2. Im Event Graph des Schiffs bei *BeginPlay*: Widget Component > *Get User Widget Object* > *Cast To TerminalWidget* > **Set Terminal Actor** (Self). Damit zeigt jeder Bildschirm immer sein eigenes Schiff, auch bei mehreren Schiffen. Alternativ reicht der Tag aus Schritt 6.3, wenn es nur ein Schiff mit dem Tag gibt.
3. In deiner Spielfigur eine **Widget Interaction Component** an die Kamera hängen (*Interaction Source* = *World*, *Interaction Distance* z. B. 300). Bei linker Maustaste *Press Pointer Key* / *Release Pointer Key* mit *Left Mouse Button* aufrufen, für das Mausrad *Scroll Wheel* mit dem Achsenwert.

So bekommt das Terminal Klicks und Zoom von der Figur, die davorsteht, während das Schiff selbst von niemandem gesteuert wird.

## 7. Terminal prüfen

| Was | Erwartung |
|---|---|
| Karte | Ringe mit Kreuz, das Schiff als cyan Kreis in der Mitte, die Ziele als orange Rauten |
| Mausrad über der Karte oder `bcs.Terminal.Zoom 40` | Kartenradius ändert sich (hier auf 40 m) |
| Klick auf eine Raute | Sie wird rot. Das Erfassungssystem wählt dasselbe Ziel (`bcs.Detection.List` zeigt `Tracking`) |
| Übergabe ans Turmsystem | Ein Ring um die gewählte Raute, das Turmsystem dreht sich zum Ziel |
| `StatusListText` | Live-Status der Komponenten des Schiffs, z. B. online, überhitzt, beschädigt |
| Herumlaufen | Alles läuft weiter, auch wenn du dich vom Terminal entfernst |

Helfer in der Konsole:

| Befehl | Wirkung |
|---|---|
| `bcs.Terminal.Debug 1` | Statuszeile pro Terminal auf dem Bildschirm, Klickradius um die Kontakte |
| `bcs.Terminal.List` | Welcher Actor angezeigt wird, alle Quellen, alle Kontakte und Status ins Output Log |
| `bcs.Terminal.Select Nord` | Wählt einen Kontakt wie ein Klick |
| `bcs.Terminal.HandOver` | Übergibt die Auswahl an die Turmsysteme und meldet, wie viele sie angenommen haben |
| `bcs.Terminal.Refresh` | Liest sofort neu |

## 8. Fehlersuche

| Problem | Ursache und Abhilfe |
|---|---|
| Terminal leer, `bcs.Terminal.List` zeigt keinen Actor oder deine Spielfigur | Weder `TargetActor` noch `TargetActorTag` gesetzt, oder der Tag am Schiff fehlt bzw. ist anders geschrieben. Tag prüfen oder *Set Terminal Actor* aufrufen |
| Karte zeigt das Schiff, aber keine Kontakte | `bcs.Detection.List` prüfen. Leer: Tag der Ziele stimmt nicht mit `TargetTag` überein oder `ScanRadius` zu klein |
| Klick tut nichts | Widget nicht *Visible*, kein Eingabemodus für UI (Weg A) oder keine Widget Interaction Component (Weg B) |
| Turmsystem dreht sich nicht | Baustein *Ausrichtungspunkt von außen* fehlt. `bcs.Terminal.HandOver` meldet dann 0 Turmsysteme. Oder das Ziel liegt außerhalb von `MaxYawFromRest` |
| Turmsystem dreht sich, aber nichts ist zu sehen | Es fehlt ein Mesh als Kind der `TurretComponent` |
| Bildschirm auf dem Schiff aktualisiert nicht | An der Widget Component *Tick When Offscreen* einschalten oder näher herangehen |
| Build-Fehler „hat bereits einen Funktionsrumpf“ | Doppelte Hilfsfunktion im Unity-Build. Mit dem aktuellen Stand behoben; `pnpm check:unity` prüft die Plugin-Quellen |

Wenn etwas anders aussieht als hier beschrieben, schick die Ausgabe von `bcs.Terminal.List`, `bcs.Detection.List` und `bcs.Turret.List` aus dem Output Log.
