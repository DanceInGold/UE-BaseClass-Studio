# Anleitung: HELM-Terminal im Schiff-Testprojekt testen

Diese Anleitung baut auf dem fertigen Testprojekt aus der [Anleitung Schiff-Testprojekt](schiff-testprojekt.md) auf: `ShipTest` mit `BP_Ship`, dem Platz **HELM** an der Brücke, der Drohnenkamera, den Lebenspunkten und der Spielfigur. Du musst nichts neu aufsetzen. Am Ende hängt an der Konsole der Brücke ein **Bildschirm mit zwei Fenstern**:

- links der Steuerstand **HELM**: Kompassband, Kompassrose, Krängung im Querschnitt, Ruderlage, Fahrhebel und Fahrt, Drehrate, Drohne und Status,
- rechts der **Live-Status** der Komponenten, per Reiter oder Taste umschaltbar auf einen zweiten Steuerstand mit Norden oben.

Damit prüfst du alles, was das Terminal-Konzept bisher kann: feste Fenster, wechselbare Inhalte, Reiter, Tasten, zwei unabhängige Instanzen desselben Inhalts, Werte aus den Komponenten lesen und Befehle an sie schicken (Drohne).

Die Schritte sind auf Windows und macOS gleich. Wo sich etwas unterscheidet, steht es dabei.

## Überblick

| Klasse | Preset | Grundtyp | Aufgabe |
|---|---|---|---|
| `TerminalWidget` | Terminal | User Widget | Der Bildschirm. Legt die Fenster an, weiß, welches Schiff er zeigt, und reicht die Komponenten an die Inhalte weiter |
| `TerminalHelmContent` | Terminal-Inhalt (*Inhalt: HELM*) | User Widget | Der Steuerstand. Liest die Werte der Schiffsbewegung und der Drohnenkamera |
| `TerminalStatusContent` | Terminal-Inhalt (*Inhalt: Live-Status*) | User Widget | Zustand jeder Komponente, hier vor allem die Lebenspunkte |

```mermaid
flowchart LR
    subgraph Schiff["BP_Ship"]
        M[ShipMovementComponent<br/>Heading, SpeedKnots, Throttle,<br/>Rudder, Heel, TurnRate]
        D[DroneCameraComponent<br/>DroneState]
        L[ShipHealthComponent<br/>HealthRatio, bDead]
        WC[Widget Component<br/>an der Konsole]
    end
    WC --> T[WBP_Terminal]
    T -- Fenster Left --> H[WBP_Helm]
    T -- Fenster Right --> S[WBP_Status / WBP_HelmNord]
    H -- liest --> M
    H -- liest, ToggleDrone --> D
    H -- liest --> L
    S -- liest --> L
```

Das Terminal braucht keinen Spieler am Steuer. Es zeigt auch dann die richtigen Werte, wenn das Schiff per Konsole fährt (`bcs.ShipMovement.Throttle 1`) oder du an Deck herumläufst.

## 1. Klassen erzeugen

Das Plugin und die App sind schon im Projekt. Erst den aktuellen Stand holen:

```bash
git pull
pnpm install
pnpm build:packages
```

### Weg A: in der App

`pnpm dev` starten, Editor öffnen, unter **Tools > BaseClass Studio** verbinden und diese drei Klassen anlegen:

| Klassenname | Preset | Bausteine |
|---|---|---|
| `TerminalWidget` | Terminal | *Terminal-Grundgerüst mit Fenstern* und *Debug und Konsolenbefehle*. *Kontakt an Turmsystem übergeben* kannst du ausschalten, das Testschiff hat kein Turmsystem |
| `TerminalHelmContent` | Terminal-Inhalt | *Inhalt: Kontaktkarte* aus, *Inhalt: HELM* an. *Inhalt-Grundgerüst* und *Debug* bleiben an |
| `TerminalStatusContent` | Terminal-Inhalt | *Inhalt: Kontaktkarte* aus, *Inhalt: Live-Status* an |

Pro Inhalt-Klasse geht genau ein Inhaltstyp. Darum erst die Karte ausschalten, dann HELM bzw. Live-Status einschalten.

Dann **In Projekt schreiben**.

### Weg B: mit der Kommandozeile

`examples/shiptest/shiptest.bcsproj` enthält jetzt neben den fünf Schiffsklassen auch diese drei Terminal-Klassen. Einfach neu erzeugen:

```bash
pnpm bcs generate examples/shiptest/shiptest.bcsproj --out "<Pfad>/ShipTest/Source/ShipTest/BaseClassStudio"
```

Die Dateien unter `Generated/` werden neu geschrieben. Deine eigenen Klassendateien (`ShipMovementComponent.h` usw.) bleiben, wie sie sind, das Tool meldet sie als *übersprungen*.

### Build.cs und bauen

Die Build.cs aus der Anleitung Schiff-Testprojekt hat schon alles, was das Terminal braucht (`UMG`, `Slate`, `SlateCore`, `InputCore`). Nichts ändern.

Editor schließen und bauen:

- **Windows:** `ShipTest.sln` in Visual Studio oder Rider, *Development Editor*, *Build*.
- **macOS:** Xcode-Projekt neu erzeugen (Rechtsklick auf `ShipTest.uproject` > *Generate Xcode Project*), Schema *ShipTestEditor*, *Build*.

> Schlägt der Build fehl, schick die Fehlermeldungen aus dem Ausgabefenster der IDE oder die `Log.txt` des Unreal Build Tool (Pfade in der Anleitung Schiff-Testprojekt, Schritt 3).

## 2. Tag am Schiff

`BP_Ship` öffnen, *Class Defaults*, unter **Actor > Tags** einen Eintrag `Ship` anlegen. Darüber findet das Terminal das Schiff, auch wenn du es auf dem Bildschirm statt an der Konsole anzeigst (Schritt 5).

## 3. Die Inhalte anlegen

*Content Browser* > *Add* > *User Interface* > *Widget Blueprint*. Am besten in einem eigenen Ordner, z. B. `Content/Terminal/`.

1. **`WBP_Helm`** mit Elternklasse `TerminalHelmContent`. Das Layout bleibt **leer**: Der Steuerstand zeichnet alles selbst. In den *Class Defaults* nichts ändern, die Standardwerte passen zur Schiffsbewegung.
2. **`WBP_HelmNord`** mit Elternklasse `TerminalHelmContent`. In den *Class Defaults*:
   - `Label` = `Helm N`
   - `bRoseHeadingUp` aus: Norden oben, das Schiffssymbol dreht sich
   - unter *Helm › Parts* `bShowInfo` aus, damit mehr Platz für Rose und Band bleibt
3. **`WBP_Status`** mit Elternklasse `TerminalStatusContent`. Darin ein *Text* namens `StatusListText` (Schriftgröße 20, *Auto Wrap Text* an).

So sieht der Steuerstand ohne Layout aus:

```
┌──────────────────────── Kompassband ─────────────────────────┐
│  330    W    300 ... 030    N    030 ...      ▲ Kurs          │
├────────────────────┬──────────────────────┬──────────────────┤
│                    │  Krängung (Heck-     │  THR      KN     │
│   Kompassrose      │  ansicht, Rumpf      │   █        █     │
│   mit Kurs und     │  kippt, Skala oben)  │   █ ─ Befehl █   │
│   Drehrate         ├──────────────────────┤   █        █     │
│                    │  Ruderlage P ◄─► S   │  +60 %   12.4    │
├────────────────────┴──────────────────────┴──────────────────┤
│ SPD 12.4 kn   HDG 042   ROT +1.2   │ RUD +10   HEEL -3.1 ...  │
│ THR +60 %     DRONE Orbit           │ SYS 0/0 online  100 %   │
└───────────────────────────────────────────────────────────────┘
```

Cyan sind die Ist-Werte, orange die befohlenen Werte (Ruder, Fahrhebel) und die Drehrate.

> **Optional, eigene Aufteilung:** Wer die Teile woanders haben will, legt im Widget leere Elemente (z. B. *Border*) mit den Namen `HelmTape`, `HelmRose`, `HelmHeel`, `HelmRudder`, `HelmThrottle` oder `HelmInfo` an. Das Teil wird dann genau dort gezeichnet. Für den ersten Test nicht nötig.

## 4. Das Terminal anlegen

1. Widget Blueprint **`WBP_Terminal`** mit Elternklasse `TerminalWidget`. Das Layout bleibt **leer**, die Fenster legt das Terminal selbst an.
2. Im Designer oben rechts die Vorschaugröße auf **Custom 1600 × 900** stellen.
3. Im Hierarchie-Fenster das oberste Element bzw. in den *Class Defaults* die *Visibility* auf **Visible** stellen, sonst kommen Klicks auf die Reiter nicht an.
4. *Class Defaults*:
   - `TargetActorTag` = `Ship`
   - unter **Windows** zwei Einträge:

   ```text
   Windows
    ├─ [0] Slot: Left    Contents: [WBP_Helm]                    SwitchKey: F1   Show Tabs: ✓
    └─ [1] Slot: Right   Contents: [WBP_Status], [WBP_HelmNord]  SwitchKey: F2   Show Tabs: ✓
   ```

   *Slot* ist ein Dropdown. *Source* bei jedem Inhalt leer lassen: Dann liest er alle Komponenten des Schiffs.

Der erste Inhalt eines Fensters ist der Standard. Rechts steht also erst der Status, ein Klick auf den Reiter *Helm N* oder `F2` wechselt auf den zweiten Steuerstand.

## 5. Erst auf dem Bildschirm testen

So siehst du schnell, ob die Werte ankommen, bevor du dich um den Bildschirm im Raum kümmerst.

1. `BP_CrewCharacter` öffnen, im Event Graph an *BeginPlay* anhängen:
   1. *Create Widget*, Klasse `WBP_Terminal`, *Owning Player* = *Get Player Controller (0)*.
   2. *Add to Viewport*.
2. Kompilieren, *Play*.

Das Terminal liegt jetzt über dem ganzen Bild. Zum Klicken auf die Reiter brauchst du einen Mauszeiger: in der Konsole `bcs.Terminal.Show Right next` geht auch ohne. Für den nächsten Schritt den *Add to Viewport*-Knoten wieder lösen.

## 6. Bildschirm an der Konsole der Brücke

1. Im `BP_Ship` eine **Widget Component** unter `Console` hängen, Name `HelmScreen`.
2. Lage: oben auf das Pult, leicht zur HELM-Kamera gekippt (z. B. *Rotation* Y = 30), so dass du ihn von der HELM-Position aus schräg unter dir siehst. Die Kamera an HELM kann 45° nach unten schauen.
3. Einstellungen:

   | Einstellung | Wert | Warum |
   |---|---|---|
   | *Widget Class* | `WBP_Terminal` | |
   | *Space* | *World* | Bildschirm im Raum |
   | *Draw Size* | **1600 × 900** | Auflösung in Pixeln, passt zur Vorschau aus Schritt 4 |
   | *Draw at Desired Size* | aus | |
   | *Scale* (Transform) | **0,05** in X, Y und Z | 1600 Pixel × 0,05 = 80 cm breit |
   | *Blend Mode* | *Opaque* | scharf und günstig |
   | *Tick When Offscreen* | an | sonst friert das Bild ein, wenn du wegschaust |

   Ein Pixel der Draw Size ist ein Zentimeter in der Welt. Ohne Scale wäre der Bildschirm 16 m breit. Faustregel: **Scale = gewünschte Breite in cm ÷ Breite der Draw Size**.
4. Event Graph von `BP_Ship`, an *BeginPlay*: `HelmScreen` > *Get User Widget Object* > *Cast To TerminalWidget* > **Set Terminal Actor** mit *Self*. Damit zeigt der Bildschirm immer sein eigenes Schiff, auch wenn später mehrere Schiffe im Level stehen.
5. **Helligkeit:** Auf der dunklen Brücke zieht die automatische Belichtung den Bildschirm so hoch, dass er überstrahlt. In `WBP_Terminal` unter *Terminal* `Brightness` auf etwa **0,3** stellen. Am besten im Spiel ausprobieren: an HELM sitzen, Konsole auf, `bcs.Terminal.Brightness 0.3`, dann 0.2 oder 0.5, bis es passt. Den Wert danach in `WBP_Terminal` eintragen. Soll ein Fenster heller oder dunkler sein als der Rest, hat jeder Inhalt zusätzlich ein eigenes `Brightness` (Kategorie *Content*).
6. Kompilieren, speichern.

**Eigene Bilder (optional):** Querschnitt, Schiffssymbol und Kompassrose kannst du durch eigene Bilder ersetzen: in `WBP_Helm` unter *Helm › Images* `HullImage`, `ShipImage` und `RoseImage`. Wie die Bilder aussehen müssen, steht in [Preset Terminal, Eigene Bilder](../presets/terminal.md#eigene-bilder-statt-symbolen).

**Klicken an HELM:** Sitzt du an HELM, drückst du die **linke Alt-Taste**. Die Kamera bleibt stehen, der Mauszeiger erscheint in der Bildmitte, und ein Linksklick klickt auf den Bildschirm unter dem Zeiger (Reiter, Knöpfe), das Mausrad scrollt bzw. zoomt dort. W/S und A/D steuern weiter das Schiff. Nochmal Alt, und die Maus dreht wieder die Kamera. Beim Verlassen mit E geht der Zeiger von selbst aus. Dafür ist an der Spielfigur nichts nötig, der Platz bringt seinen eigenen Zeiger mit.

- Einmal `bcs.TerminalStation.CreateInput` eingeben, damit die neuen Assets `IMC_TerminalStation_CursorSwitch`, `IMC_TerminalStation_Cursor` und die drei Actions angelegt werden. Ohne das läuft es mit den eingebauten Ersatz-Assets und einer Warnung im Log.
- Andere Taste: im Asset `IMC_TerminalStation_CursorSwitch` die Taste von `IA_TerminalStation_CursorMode` ändern.
- Reicht der Zeiger nicht bis zum Bildschirm: `CursorReach` am HELM-Platz (Standard 500 cm).

**Klicken im Stehen (optional):** Vor dem Pult stehend, ohne an HELM zu sitzen, brauchst du die Widget Interaction Component an der Kamera der Spielfigur (*Interaction Source* = *World*, *Interaction Distance* = 300) und bei der linken Maustaste *Press Pointer Key* und *Release Pointer Key* mit *Left Mouse Button*. An HELM übernimmt das der Platz.

**Tasten F1 und F2 (optional):** Ein Bildschirm im Raum bekommt keine Tastatur. Im **Level Blueprint** bei den Tasten *F1* und *F2*: Referenz auf `BP_Ship` > `HelmScreen` > *Get User Widget Object* > *Cast To TerminalWidget* > **Handle Terminal Key** mit der gedrückten Taste. Das funktioniert auch, während du an HELM sitzt.

**Knopf für die Drohne (optional):** In `WBP_Helm` einen *Button* anlegen und bei *On Clicked* **Toggle Drone** aufrufen, für den Modus **Switch Drone Mode**. Klicken geht an HELM mit dem Mauszeiger (Alt), im Stehen mit der Widget Interaction Component von oben. Auf dem Bildschirm ohne Besitzer nimmt der Steuerstand den ersten lokalen Spieler.

## 7. Testen

*Play*. Konsole mit `^` (deutsche Tastatur) bzw. `` ` ``.

### 7.1 Ablauf

| Schritt | Erwartung |
|---|---|
| 1. Zur Brücke gehen und auf den Bildschirm schauen | Zwei Fenster mit Rahmen und Reiterleiste. Links der Steuerstand, rechts der Status. Kurs zeigt den Kurs des Schiffs, Fahrt 0.0 kn |
| 2. Auf die Konsole schauen, **E** | Kamera fährt an HELM, der Bildschirm liegt schräg unter dir |
| 3. **W** halten | Orange Marke am Fahrhebel springt hoch (befohlen), der cyan Balken folgt langsam (Maschine), danach steigt der Fahrtbalken. Im Text `THR` und `SPD` |
| 4. **D** antippen | Orange Ruder-Marke geht nach rechts (S), der Zeiger folgt mit 5 °/s. Kurz danach dreht sich das Kompassband, die Rose dreht sich mit, der orange Bogen an der Rose zeigt die Drehrate. Im Querschnitt kippt der Rumpf, `HEEL` zeigt die Krängung |
| 5. **A** bis mittschiffs, **R** | Ruder zurück auf 0, der Bogen verschwindet, der Rumpf richtet sich auf |
| 6. **V** | `DRONE` wechselt auf `Launching`, dann `Orbit` |
| 7. **Tab** in der Drohne | `DRONE Free` |
| 8. **V** | `DRONE Off` |
| 9. An HELM **Alt**, dann Klick auf den Reiter *Helm N* rechts (oder `F2`) | Rechts der zweite Steuerstand mit Norden oben. Die Rose steht, das Schiffssymbol zeigt den Kurs. Beide Steuerstände zeigen dieselben Werte |
| 10. `bcs.ShipHealth.Damage Mast 200` | Im Status rechts sinkt die Gesundheit des Schiffs, im Steuerstand die Zeile `SYS` (`health`) |
| 11. `bcs.ShipHealth.Kill Hull` | `SYS` zeigt `destroyed 1` in Rot |
| 12. **X** an HELM | Fahrhebel-Marke auf 0, Fahrt sinkt langsam |

> `SYS 0/0 online` ist richtig: Die Schiffsklassen des Testprojekts haben keinen Wert `bOnline`. Gesundheit und Zerstörung kommen von der `ShipHealthComponent`.

### 7.2 Konsolenbefehle

`[Filter]` ist optional und schränkt auf Terminals bzw. Inhalte ein, deren Schiff den Text im Namen hat, z. B. `Ship`.

**Terminal**

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalStation.Cursor` | Mauszeiger an HELM an oder aus, wie Alt |
| `bcs.Terminal.Debug 1` | Statuszeile pro Terminal: Schiff und welcher Inhalt in welchem Fenster zu sehen ist |
| `bcs.Terminal.Windows` | Jedes Fenster: Platz gefunden oder `NO PLACE`, Taste, Reiter, alle Inhalte |
| `bcs.Terminal.Show Right next` | Rechtes Fenster auf den nächsten Inhalt. Auch `default`, eine Nummer (`bcs.Terminal.Show Right 1`) oder ein Name ohne Leerzeichen |
| `bcs.Terminal.Contents` | Zustand aller Inhalte mit ihren Werten |
| `bcs.Terminal.List` | Angezeigtes Schiff, alle Komponenten, Fenster |
| `bcs.Terminal.Refresh` | Alle sichtbaren Inhalte sofort neu lesen |
| `bcs.Terminal.Brightness 0.3` | Helligkeit von allem, was das Terminal zeigt. 1 = normal |

**Steuerstand**

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalHelm.Debug 1` | Statuszeile pro sichtbarem Steuerstand: Kurs, Fahrt, Ruder, Krängung |
| `bcs.TerminalHelm.List` | Alle Zeilen des Textblocks und welche Werte gefunden wurden (`heading 1, speed 1, ...`) ins Output Log |
| `bcs.TerminalHelm.Refresh` | Sofort neu lesen, auch wenn er gerade nicht zu sehen ist |
| `bcs.TerminalHelm.Brightness 0.8` | Helligkeit nur der Steuerstände, zusätzlich zum Terminal |
| `bcs.TerminalHelm.Drone` | Drohne starten oder zurückholen, wie der Knopf. `bcs.TerminalHelm.Drone mode` wechselt Orbit und frei |

**Status**

| Befehl | Wirkung |
|---|---|
| `bcs.TerminalStatus.List` | Alle Komponenten mit Zustand und Gesundheit |
| `bcs.TerminalStatus.Debug 1` | Statuszeile |

Zum Prüfen ohne zu steuern: `bcs.ShipMovement.Throttle 1`, `bcs.ShipMovement.Rudder 20`, `bcs.ShipMovement.Speed 20`, `bcs.ShipMovement.Stop`. Der Steuerstand muss dasselbe zeigen wie `bcs.ShipMovement.Debug 1` über dem Schiff.

## 8. Fehlersuche

| Problem | Ursache und Abhilfe |
|---|---|
| Bildschirm schwarz oder leer, `bcs.Terminal.Windows` zeigt `NOT CREATED` | Beim Inhalt ist keine Klasse eingetragen |
| Ein Fenster fehlt, `NO PLACE` | *Slot* ist nicht `Left` bzw. `Right`, oder das Layout von `WBP_Terminal` ist nicht leer und hat eine Wurzel ohne Platz für Kinder. Layout leeren |
| Alles steht auf 0, `bcs.Terminal.List` zeigt keinen Actor oder die Spielfigur | Tag `Ship` fehlt am Schiff, oder *Set Terminal Actor* aus Schritt 6.4 fehlt |
| `bcs.TerminalHelm.List` zeigt `heading 0, speed 0, ...` | Der Steuerstand findet die Schiffsbewegung nicht. Hängt die `ShipMovementComponent` an `BP_Ship`? Ist *Source* am Inhalt leer? Hast du die Werte unter *Helm › Erweitert* umbenannt? |
| Kompass und Krängung bewegen sich, Ruder und Fahrhebel nicht | Ohne Schiffsbewegung nimmt der Steuerstand Kurs, Krängung und Fahrt aus dem Actor. Ruder und Fahrhebel gibt es nur aus der Komponente, siehe Zeile darüber |
| Krängung zeigt in die falsche Richtung | `bInvertHeel` unter *Helm › Erweitert* einschalten |
| Bildschirm auf der Brücke überstrahlt, nichts zu erkennen | Automatische Belichtung des dunklen Raums. `Brightness` am Terminal kleiner, siehe Schritt 6.5 |
| Eigenes Bild erscheint nicht | Bild im richtigen Feld unter *Helm › Images* von `WBP_Helm` eingetragen, nicht im Terminal? Bei einem Material muss die *Material Domain* *User Interface* sein |
| Keine Zahlen und Buchstaben, nur Linien | `LabelFont` ist leer und die Engine-Schrift wurde nicht gefunden. In `WBP_Helm` `LabelFont` = `Roboto` setzen |
| Bildschirm riesig oder unscharf | Draw Size ist in Pixeln, 1 Pixel = 1 cm. 1600 × 900 mit Scale 0,05 |
| Bild friert ein, wenn du wegschaust | *Tick When Offscreen* an der Widget Component |
| Reiter reagieren nicht auf Klicks | `WBP_Terminal` nicht *Visible*. An HELM: Zeiger mit Alt eingeschaltet? `bcs.TerminalStation.List` zeigt `mouse pointer on` und den Bildschirm unter dem Zeiger (`screen under pointer`). Steht dort `none`, reicht `CursorReach` nicht oder etwas verdeckt den Bildschirm. Mit `bcs.Terminal.Show` geht es immer |
| Alt tut nichts | Assets nicht angelegt und der alte Stand der Klasse läuft noch: neu erzeugen, bauen, `bcs.TerminalStation.CreateInput`. `bcs.TerminalStation.Input` zeigt die aktiven Gruppen |
| `bcs.TerminalHelm.Drone` meldet `not possible` | Keine `DroneCameraComponent` am Schiff, oder du bist weiter als `ActivationRange` weg (`bcs.DroneCamera.List`) |

Wenn etwas anders aussieht als hier beschrieben, schick die Ausgabe von `bcs.Terminal.Windows`, `bcs.Terminal.List`, `bcs.TerminalHelm.List` und `bcs.ShipMovement.List` aus dem Output Log.
