# Preset: Terminal und Terminal-Inhalt

Bedienpult wie ein Computer: Das Terminal hat **fest positionierte Fenster**, die sich nicht schließen lassen, deren **Inhalt aber wechselbar** ist. Ein Fenster oben rechts zeigt zum Beispiel den Status und wechselt per Reiter oder Taste auf die Kamera des Turmsystems. Die Inhalte sind eigene kleine Widgets aus dem Preset **Terminal-Inhalt**. Das Konzept dahinter steht in [Konzept: Terminal mit Fenstern und Kamera](../konzepte/terminal-fenster-und-kamera.md).

| | Terminal | Terminal-Inhalt |
|---|---|---|
| **Standard-Grundtyp** | User Widget (`UCLASS(Abstract)`) | User Widget (`UCLASS(Abstract)`) |
| **Beispielname** | `TerminalWidget` | `TerminalMapContent`, `TerminalStatusContent`, `TerminalNavContent`, `TerminalCameraContent` |
| **Erfüllt** | `IBcsTerminalHost` | `IBcsTerminalContent` |
| **Multiplayer** | 🟡 eingeschränkt: Anzeige lokal, Auswahl und Übergabe an Erfassungs- und Turmsystem nur mit Authority (Standalone, Listen-Server). Für Clients fehlt ein Server-RPC | 🟡 eingeschränkt (wie Terminal) |
| **Build.cs** | `UMG`, `Slate`, `SlateCore`, `InputCore` | dieselben |

## Aufbau

```mermaid
flowchart LR
    subgraph Actor["Actor des Terminals (Schiff, Station), ohne Possession"]
        E[Erfassungssystem<br/>Data.DetectedActors]
        T[Turmsystem<br/>SetAimTarget]
        X[weitere Komponenten<br/>bOnline, Heat, HealthRatio, …]
    end
    subgraph Terminal["TerminalWidget"]
        K["Kern: Actor finden, Takt,<br/>gemeinsame Auswahl, Übergabe"]
        F1["Fenster Left<br/>Map"]
        F2["Fenster Right<br/>Status | Map"]
    end
    K --> F1 & F2
    E -. Liste .-> F1
    X -. Werte .-> F2
    F1 -- Klick: SelectContact --> K
    K -- SelectTarget --> E
    K -- SetAimTarget --> T
```

- Das **Terminal** findet den Actor (`TargetActor`, sonst erster Actor mit `TargetActorTag`, sonst eigener Pawn), baut die Fenster, frischt im Takt nur die **sichtbaren** Inhalte auf und hält die **gemeinsame Auswahl** eines Kontakts.
- Ein **Inhalt** kennt das Terminal nur über `IBcsTerminalHost`, das Terminal den Inhalt nur über `IBcsTerminalContent`. Beide hängen an keiner bestimmten Klasse: Werte werden per Name gelesen, erst aus der `Data`-Struct einer generierten Klasse, dann aus eigenen Properties.
- Wählt man in irgendeinem Fenster einen Kontakt, sehen ihn alle Fenster, das Erfassungssystem (`bSyncDetection`) und das Turmsystem (`bAutoHandOver`).

## Fenster

Im Details-Panel des Terminals gibt es eine Liste `Windows`. Pro Eintrag vier Felder, pro Inhalt zwei, tiefer geht es nicht:

| Feld | Bedeutung |
|---|---|
| `Slot` | Dropdown. Eine **Standardposition** (`Full`, `Left`, `Right`, `Top`, `Bottom`, `TopLeft`, `TopRight`, `BottomLeft`, `BottomRight`, `Center`), dann legt das Terminal das Fenster selbst an, oder der Name eines **Bereichs im eigenen Layout** (Border, Overlay, Canvas Panel, Size Box, …), dann füllt das Fenster diesen Bereich |
| `Contents` | Die Inhalte, zwischen denen das Fenster wechselt. **Der erste ist der Standard.** Pro Eintrag `Content` (Widget-Klasse eines Inhalts) und `Source` (optionaler Filter: nur Komponenten, deren Name den Text enthält, z. B. `Front`) |
| `SwitchKey` | Optional, z. B. `F1`: zeigt den nächsten Inhalt |
| `bShowTabs` | Reiterleiste mit den Namen der Inhalte über dem Fenster, Klick wechselt |

Dazu für alle Fenster: `WindowGap` (Abstand an Standardpositionen), `FrameColor`, `ActiveTabColor`. Feldnamen (`ContactListField`) und `bSyncDetection` stehen zugeklappt unter *Erweitert*.

```text
Windows
 ├─ [0] Slot: Left        Contents: [WBP_Map]                SwitchKey: F1   Show Tabs: ✓
 └─ [1] Slot: Right       Contents: [WBP_Status], [WBP_Map]  SwitchKey: F2   Show Tabs: ✓
```

**Layout:** Für Standardpositionen darf der Widget-Blueprint leer sein, das Terminal legt ein Canvas Panel als Wurzel an. Hat das Layout schon eine Wurzel, nimmt das Terminal sie, wenn es ein Canvas Panel ist, oder hängt sein Canvas in eine Overlay bzw. ein anderes Panel. Standardpositionen und eigene Bereiche lassen sich mischen.

**Wechseln:**

| Weg | Wie |
|---|---|
| Reiter | Klick auf den Reiter. Ein Klick **in** einen Inhalt gehört dem Inhalt (z. B. Kontakt wählen) |
| Taste | `SwitchKey`, wenn das Terminal Fokus hat. Für ein Terminal auf einer Widget Component `HandleTerminalKey(Key)` aus der Spielfigur oder dem Player Controller aufrufen |
| Blueprint | `SetWindowContent(Slot, Index)`, `SetWindowContentByLabel(Slot, Name)`, `NextWindowContent(Slot)`, `ResetWindows()`, `GetWindowContent`, `GetWindowContentIndex`, Event `OnWindowContentChanged` |
| aus einem Inhalt | `RequestWindowContent(Slot, Name)`, z. B. ein Knopf in der Karte, der im Nachbarfenster etwas anderes zeigt |
| Konsole | `bcs.Terminal.Show <Slot> <Name\|Index\|next\|default>` |

Alle Inhalte eines Fensters entstehen einmal beim Erstellen des Terminals. Unsichtbare sind *Collapsed* und pausiert, ihr Zustand (Zoom, Auswahl in Listen) bleibt beim Wechsel erhalten. Derselbe Inhaltstyp darf in mehreren Fenstern stehen, jedes Fenster hat dann eine eigene Instanz.

## Funktionen des Terminals

| Baustein | Std. | Benötigt | Erzeugt |
|---|---|---|---|
| **Terminal-Grundgerüst mit Fenstern** `tm_core` | ✓ | | `TargetActor`, `TargetActorTag`, `RefreshInterval`, `Brightness`, `SetBrightness`, `Windows`, `WindowGap`, `FrameColor`, `ActiveTabColor`, `bSyncDetection`, `ContactListField`, `GetTerminalActor`, `SetTerminalActor`, `RefreshTerminal`, `GetTerminalSources`, Auswahl (`GetContactActors`, `GetSelectedContact`, `SelectContact`, `SelectNextContact`, `ClearContactSelection`, Event `OnContactSelected`), Fensterfunktionen (siehe oben), `IBcsTerminalHost` |
| **Kontakt an Turmsystem übergeben** `tm_aim` | ✓ | Grundgerüst | `bAutoHandOver`, `AimFunction`, `ClearAimFunction`, `TurretFilter`, `HandOverToTurret`, `HandOverSelectedContact`, `ClearTurretAim`, `GetTurretSystems`, `GetHandedOverContact`, Event `OnContactHandedOver` |
| **Debug und Konsolenbefehle** `tm_debug` | ✓ | Grundgerüst | `bDrawDebug`, `LogTerminal`, Konsolenbefehle, CVar. Nicht in Shipping-Builds |

## Inhalte

Pro Klasse genau ein Inhaltstyp, die Typ-Bausteine schließen sich gegenseitig aus. So bleibt jede Klasse klein und ihr Details-Panel kurz. Für einen anderen Typ in der App *Kontaktkarte* ausschalten und den gewünschten einschalten.

| Baustein | Std. | Inhalt | Liest | Wichtigste Einstellungen und Funktionen |
|---|---|---|---|---|
| **Inhalt-Grundgerüst** `tc_core` | ✓ | erfüllt `IBcsTerminalContent` | über das Terminal | `Label` (Name im Reiter), `Brightness`, `SetContentBrightness`, `GetContentActor`, `GetContentSources`, `GetTerminal`, `IsContentShown`, `GetTerminalSelection`, `SetTerminalSelection`, `GetTerminalHandedOver`, `RequestWindowContent`, Events `OnContentRefreshed`, `OnContentShownChanged`. Unter *Erweitert* `TargetActor` und `RefreshInterval` für den Betrieb ohne Terminal |
| **Inhalt: Kontaktkarte** `tc_map` | ✓ | runde, zoombare Karte | `DetectedActors` | `MapRange`, `MinMapRange`, `MaxMapRange`, `ZoomStep`, `bHeadingUp`, Farben, `LabelFont`, Bilder `ShipImage` und `ContactImage`, `bScaleWithMap`, `PickRadius`, `GetContacts`, `SelectContact`, `SelectNextContact`, `ZoomIn`, `ZoomOut`, `SetMapRange`, `MapPositionToLocal`, Events `OnContactsUpdated`, `OnContactSelected`. Layout optional: `ContactMap`, `ContactListText`, `SelectedContactText` |
| **Inhalt: Lageanzeige** `tc_nav` | | Position, Lage, Kurs, Geschwindigkeit, Ruder, Fahrstufe | Transformation, `RudderAngle`, `Throttle` | `GetNavState`, Event `OnNavStateUpdated`. Layout optional: `PositionText`, `HeadingText`, `AttitudeText`, `SpeedText`, `RudderText`, `ThrottleText` |
| **Inhalt: Live-Status** `tc_status` | | Zustand jeder Komponente | `bOnline`, `State`, `Heat`, `bOverheated`, `HealthRatio`, `bDead` | `DamagedBelow`, `GetSystemStatus`, Event `OnSystemStatusUpdated`. Layout optional: `StatusListText` |
| **Inhalt: HELM** `tc_helm` | | Steuerstand: Kompassband, Kompassrose, Krängung im Querschnitt, Ruderlage, Fahrhebel und Fahrt, Drehrate, Drohne, Status | `Heading`, `SpeedKnots`, `MaxSpeedKnots`, `Throttle`, `OrderedThrottle`, `Rudder`, `OrderedRudder`, `MaxRudderAngle`, `Heel`, `TurnRate`, `DroneState`, `bOnline`, `HealthRatio`, `bDead` | Teile einzeln abschaltbar unter *Helm › Parts*, `TapeSpan`, `bRoseHeadingUp`, `HeelScale`, Farben, `LabelFont`, Bilder `HullImage`, `ShipImage` und `RoseImage`, `GetHelmState`, `GetHelmLines`, `ToggleDrone`, `SwitchDroneMode`, Event `OnHelmStateUpdated`. Layout optional: Bereiche `HelmTape`, `HelmRose`, `HelmHeel`, `HelmRudder`, `HelmThrottle`, `HelmInfo` und Texte `SpeedText`, `HeadingText`, `TurnRateText`, `RudderText`, `HeelText`, `ThrottleText`, `DroneText`, `HelmStatusText` |
| **Inhalt: Kamerasicht** `tc_camera` | | Bild einer Kamera des Actors mit Mittelmarkierung und Markierung des gewählten Kontakts | jede Klasse mit dem Baustein *Kamera für Terminal* (`IBcsCameraSource`), gemeinsame Auswahl | `bShowCrosshair`, `bShowTargetMarker`, `bShowInfo`, `NextCameraKey`, Farben, `InfoFont`, `NextCamera`, `SetCameraIndex`, `GetShownCamera`, `GetShownCameraTexture`, `GetTargetPicturePosition`, Event `OnCameraChanged`. Layout optional: Bereich `CameraView`, Text `CameraInfoText` |
| **Inhalt: Werteliste** `tc_values` | | beliebige Ausgaben als Zeilen *Name  Wert Einheit* | jede Ausgabe einer generierten Klasse und jede Eigenschaft einer Komponente | `Rows` (pro Zeile `Value` aus dem Dropdown, `Source`, `Label`, `Unit`, `Scale`), `Decimals`, `MissingText`, `ValueFont`, `ValueSize`, Farben, `GetValueLines`, `AddValueRow`, `ClearValueRows`, Event `OnValuesUpdated`. Layout optional: Text `ValueListText` |
| **Debug und Konsolenbefehle** `tc_debug` | ✓ | | | `bDrawDebug`, `Log<Kurzname>()`, Konsolenbefehle, CVar. Nicht in Shipping-Builds |

Textfelder und Kartenbereich sind `BindWidgetOptional`: Gibt es im Widget-Blueprint des Inhalts ein Element mit genau diesem Namen, wird es befüllt. Fehlt es, passiert nichts. Ohne `ContactMap` zeichnet die Karte über den ganzen Inhalt.

**Ohne Terminal:** Ein Inhalt funktioniert auch allein (*Create Widget*, *Add to Viewport*), z. B. zum Testen. Dann nimmt er `TargetActor` oder den eigenen Pawn, frischt mit eigenem `RefreshInterval` auf und hält eine eigene Auswahl.

## Kontaktkarte

- **Darstellung:** runde Karte, Schiff in der Mitte mit Strich in Fahrtrichtung, Ringe bei vollem und halbem Radius, Kontakte als Rauten. Der gewählte Kontakt ist größer und rot, ein an das Turmsystem übergebener hat einen Ring. Mit `LabelFont` stehen Name und Entfernung daneben.
- **Ausrichtung:** `bHeadingUp` an (Standard) dreht die Karte mit dem Schiff. Aus: Norden (Welt-X) oben.
- **Zoom:** Mausrad über der Karte, `ZoomIn` und `ZoomOut`, `SetMapRange` oder `bcs.<Kurzname>.Zoom`. Jede Karte hat ihren eigenen Zoom.
- **Wählen:** Linksklick auf einen Kontakt, `SelectContact`, `SelectNextContact`. Die Wahl geht ans Terminal und damit an alle Fenster, das Erfassungssystem und das Turmsystem.
- **Größe:** Marker, Linien, Namen und Klickradius wachsen mit der Karte (`bScaleWithMap`, `ReferenceMapRadius`), so sieht sie in jeder Fenstergröße gleich aus.
- **Eigene Optik:** `bDrawMap` aus und im Widget-Blueprint mit `GetContacts` und `MapPositionToLocal` eigene Icons platzieren.

## HELM

Der Steuerstand für das Schiff. Er liest die Ausgaben der **Schiffsbewegung** und der **Drohnenkamera** und braucht sonst nichts. Ohne Schiffsbewegung nimmt er Kurs, Krängung und Fahrt aus der Lage und Geschwindigkeit des Actors.

```
┌──────────────────────── Kompassband ────────────────────────┐
│  330    W    300 ... 030    N    030 ...      ▲ Kurs         │
├────────────────────┬──────────────────────┬─────────────────┤
│                    │  Krängung (Heck-     │  THR      KN    │
│   Kompassrose      │  ansicht, Rumpf      │   █        █    │
│   mit Kurs und     │  kippt, Skala oben)  │   █ ─ Befehl █  │
│   Drehrate         ├──────────────────────┤   █        █    │
│                    │  Ruderlage P ◄─► S   │  +60 %   12.4   │
├────────────────────┴──────────────────────┴─────────────────┤
│ SPD 12.4 kn   HDG 042   ROT +1.2   │ RUD +10   HEEL -3.1 ... │
│ THR +60 %     DRONE Orbit           │ SYS 5/5 online  100 %  │
└──────────────────────────────────────────────────────────────┘
```

- **Kompassband** oben: zeigt `TapeSpan` Grad (Standard 90) um den Kurs, Striche alle 5°, Beschriftung alle 30° (N, E, S, W an den Hauptrichtungen), Steuerstrich in der Mitte.
- **Kompassrose:** `bRoseHeadingUp` an (Standard) dreht die Rose, der Bug zeigt nach oben. Aus: Norden oben, das Schiffssymbol dreht sich. Der orange Bogen zeigt, wohin der Bug in zehn Sekunden zeigt (Drehrate).
- **Krängung** als Querschnitt von hinten: Rumpf kippt um die Krängung, Wasserlinie bleibt waagerecht, Skala bis `HeelScale`. Zählt das Schiff die Rolle andersherum, `bInvertHeel` (*Erweitert*).
- **Ruderlage:** Zeiger für das Ist-Ruder, orange Marke für das befohlene, Skala bis `MaxRudderAngle` der Schiffsbewegung. Steuerbord rechts.
- **Fahrhebel und Fahrt:** links der Hebel von voll zurück bis voll voraus mit oranger Befehlsmarke, rechts die Fahrt bis `MaxSpeedKnots`.
- **Textblock:** Fahrt, Kurs, Drehrate, Ruder, Krängung, Hebel, Drohne und Systeme. Ist ein System offline oder zerstört, steht die Zeile `SYS` in `WarningColor`.
- **Drohne:** `ToggleDrone` startet oder holt die Drohne für den Spieler, der das Widget besitzt, `SwitchDroneMode` wechselt zwischen Umkreisen und Freiflug. Gedacht für Knöpfe im Widget-Blueprint.
- **Eigene Aufteilung:** Ohne Layout gilt die Standardaufteilung oben. Wer es anders will, legt im Widget-Blueprint Elemente (z. B. leere *Border*) mit den Namen `HelmTape`, `HelmRose`, `HelmHeel`, `HelmRudder`, `HelmThrottle`, `HelmInfo` an, das Teil wird dann genau dort gezeichnet. Einzelne Teile schaltet *Helm › Parts* ab, `bDrawHelm` aus zeichnet gar nichts und überlässt alles dem Blueprint (`GetHelmState`).
- **Andere Namen:** Die Namen der gelesenen Werte stehen unter *Helm › Erweitert* (`HeadingField` usw.), falls eine eigene Komponente sie anders nennt.

## Helligkeit

Ein Bildschirm im Raum (Widget Component) wird von der automatischen Belichtung mit hochgezogen. In einem dunklen Raum mit hellen Fenstern ist er dann überstrahlt. Dagegen gibt es `Brightness`:

| Wo | Einstellung | Wirkung |
|---|---|---|
| Terminal | `Brightness` (Kategorie *Terminal*) | alles: Rahmen, Reiter und alle Inhalte |
| Inhalt | `Brightness` (Kategorie *Content*) | nur dieser Inhalt, zusätzlich zum Terminal. 0,5 am Terminal und 0,5 am Inhalt ergibt 0,25 |

1 ist normal, kleiner dunkler, größer heller (bis 2 im Regler, mehr per Eingabe). Für eine dunkle Brücke ist 0,2 bis 0,4 ein guter Anfang. Zur Laufzeit ändern `SetBrightness` am Terminal und `SetContentBrightness` am Inhalt den Wert, z. B. für einen Dimmer oder Tag und Nacht.

Ausprobieren ohne Neustart: `bcs.Terminal.Brightness 0.3` und `bcs.<Inhalt>.Brightness 0.8`. Gefällt der Wert, trägst du ihn in den *Class Defaults* ein, die Konsole gilt nur bis zum Ende des Spiels.

`Brightness` setzt die Farbe von *Color and Opacity* des Widgets. Texte, Bilder und Rahmen dunkeln dadurch von selbst ab. Was die Inhalte selbst zeichnen (Karte, Steuerstand, eigene Bilder), rechnen sie mit derselben Helligkeit.

## Eigene Bilder statt Symbolen

Die gezeichneten Symbole sind der Standard. Jedes lässt sich durch ein eigenes Bild ersetzen: Im Details-Panel des Inhalts unter *Helm › Images* bzw. *Map › Images* ein Bild (Textur oder Material) eintragen. Leer heißt: das gezeichnete Symbol.

| Inhalt | Bild | Ersetzt | So muss das Bild aussehen |
|---|---|---|---|
| HELM | `HullImage` | Rumpf im Querschnitt der Krängung | von hinten gesehen, Kiel unten, die Rollachse in der Bildmitte. Die Breite folgt der Anzeige, die Höhe dem Seitenverhältnis von *Image Size* |
| HELM | `ShipImage` | Pfeil des Schiffs auf der Kompassrose | von oben, Bug oben, quadratisch |
| HELM | `RoseImage` | Kompassrose mit Strichen und Buchstaben | Norden oben, quadratisch, die Rose füllt das Bild |
| Kontaktkarte | `ShipImage` | eigenes Schiff in der Mitte | von oben, Bug oben, quadratisch |
| Kontaktkarte | `ContactImage` | Rauten der Kontakte | wird mit `ContactColor` bzw. `SelectedColor` eingefärbt: weiß zeichnen, dann übernimmt es die Farbe ganz |

Die Bilder drehen sich wie die Symbole (Rumpf mit der Krängung, Schiff mit dem Kurs, Rose mit dem Kurs bei *Kurs oben*) und werden mit der Helligkeit verrechnet. PNG mit Transparenz eignet sich am besten.

## Kontakt an das Turmsystem übergeben

```mermaid
sequenceDiagram
    participant U as Spieler
    participant M as Karte (Inhalt)
    participant W as Terminal
    participant E as Erfassungssystem
    participant T as Turmsystem
    U->>M: Klick auf Kontakt
    M->>W: SetHostSelection(Kontakt)
    W->>E: SelectTarget(Kontakt) (bSyncDetection)
    W->>T: SetAimTarget(Kontakt) (bAutoHandOver)
    W-->>M: OnTerminalSelectionChanged (alle Inhalte)
```

Das Terminal sucht unter allen Komponenten des Actors die, die eine Funktion `SetAimTarget` haben (Name über `AimFunction`), und gibt ihnen den Kontakt. Mit `TurretFilter` lässt sich auf Komponenten einschränken, deren Name einen Text enthält. Ist `bAutoHandOver` aus, übergibt erst `HandOverSelectedContact`, etwa von einem Knopf. Das Turmsystem nimmt nur Kontakte aus seiner Erfassungsliste an, eine Ablehnung zählt nicht als Übergabe.

## Kamerasicht

Zeigt das Bild einer Kamera am Actor des Terminals. Eine Kamera ist jede Klasse mit dem allgemeinen Baustein **Kamera für Terminal** `cam`, zuerst gedacht für das [Turmsystem](turm.md#kamera), aber auch für Erfassungssystem, eigene Scene Components oder einen Actor.

```mermaid
flowchart LR
    subgraph Actor["Schiff"]
        T1["TurretFront<br/>Kamera an SOCKET_Camera"]
        T2["TurretRear<br/>Kamera"]
    end
    subgraph Terminal
        W1["Fenster TopRight<br/>Kamerasicht (Source: Front)"]
        W2["Fenster Left<br/>Karte | Kamerasicht"]
    end
    W1 -- "AcquireCameraView, solange sichtbar" --> T1
    W2 -- "Taste C: nächste Kamera" --> T1 & T2
    T1 == "Render Target" ==> W1
```

- **Welche Kamera:** alle Kameras unter den Komponenten des Actors, in deren Reihenfolge. `Source` im Fenster-Eintrag (z. B. `Front`) nimmt nur Komponenten, deren Name den Text enthält. `NextCameraKey` (Standard `C`), `NextCamera()` oder `bcs.<Inhalt>.NextCamera` schalten durch.
- **Nur sichtbar kostet:** Eine Kamera nimmt nur auf, solange mindestens ein sichtbarer Inhalt sie zeigt. Zwei Fenster mit derselben Kamera teilen sich ein Bild. Wechselt das Fenster auf einen anderen Inhalt, hört die Aufnahme auf. Dazu begrenzen `CaptureRate` (Standard 30 Bilder pro Sekunde), `CameraQuality` (Standard *Günstig*) und `bcs.Camera.MaxActive` (Standard 4 gleichzeitig im ganzen Spiel) die Kosten.
- **Overlay:** Mittelmarkierung, Eckklammern um den im Terminal gewählten Kontakt (ist er außerhalb des Bildes, ein Strich am Rand auf seiner Seite), mit `InfoFont` oben links Name der Kamera, Nummer und Entfernung zum Kontakt. Der Kontakt kommt aus der gemeinsamen Auswahl: Wer ihn in der Karte wählt, sieht ihn sofort in der Kamera.
- **Tasten:** Das Terminal gibt Tasten, die keine `SwitchKey` eines Fensters sind, an die sichtbaren Inhalte weiter. Für ein Terminal auf einer Widget Component wie bisher `HandleTerminalKey(Key)` aus der Spielfigur aufrufen.
- **Eigene Optik:** `GetShownCameraTexture` in ein eigenes Image legen und `GetTargetPicturePosition` für eigene Marker nutzen.

## Werteliste

Zeigt beliebige Ausgaben als Liste, ganz ohne Code pro Preset. Jede Zeile in `Rows` hat:

- **Value:** Dropdown mit allen Ausgaben aller generierten Klassen im Projekt, z. B. `Ammo`, `Heat`, `NearestDistance`. Die App markiert dafür die Data-Struktur jeder Klasse mit `BcsData` und schreibt Anzeigename und Einheit der Ausgabe dazu. Jeder andere Eigenschaftsname einer Komponente geht auch, dann von Hand eintragen.
- **Source:** optional, nur Komponenten, deren Name den Text enthält (z. B. `Front` für das vordere Turmsystem). Leer: die erste Komponente, die den Wert hat. Der `Source` des Fensters gilt zusätzlich.
- **Label** und **Unit:** werden beim Auswählen im Editor aus der Ausgabe übernommen, solange `Label` leer ist. Zentimeter werden dabei zu Metern (`Scale` 0,01), Grad bekommt das Zeichen °. Beides ist frei änderbar.
- **Scale:** Faktor vor der Anzeige, z. B. 100 für einen Anteil in Prozent.

Angezeigt wird nach Typ: Zahlen mit `Decimals` Nachkommastellen und Einheit, Wahrheitswerte als *Yes*/*No*, Aufzählungen mit ihrem Namen (z. B. *Online*), Listen mit ihrer Länge (z. B. Zahl der erfassten Kontakte), Objekte mit ihrem Namen. Fehlt der Wert in jeder Quelle, steht `MissingText` (Standard `-`) da, `LogValues` sagt dann `NOT FOUND`.

Gezeichnet wird zweispaltig mit `ValueFont`. Ohne Schrift füllt der Inhalt nur `ValueListText` im Layout, mit `GetValueLines` oder `OnValuesUpdated` baut man eine eigene Liste in Blueprints. Die Anzeigenamen kommen nur im Editor aus der Ausgabe: Zeilen, die zur Laufzeit per `AddValueRow` dazukommen, zeigen den Feldnamen, bis man `Label` setzt.

## Schnellstart und Fenster-Vorschau in der App

Wer beim Preset **Terminal** im Schritt *Klasse* ist, sieht zwei zusätzliche Karten:

- **Terminal mit Standardinhalten:** Ein Klick legt `TerminalMapContent`, `TerminalNavContent`, `TerminalStatusContent`, `TerminalCameraContent` und `TerminalValuesContent` an, auf Wunsch auch `TerminalHelmContent`, und das Terminal, falls es noch keins gibt. Jeder Typ ist abwählbar, Typen, die das Projekt schon hat, werden übersprungen. Jede Klasse ist danach eine normale Klasse und lässt sich vor dem Schreiben einzeln ändern oder entfernen.
- **Fenster-Vorschau:** Raster wählen (*Groß links, zwei rechts*, *2 × 2*, *Links und rechts*, *Oben und unten*, *Ein Fenster*). Die Vorschau verteilt die Inhalte des Projekts auf die Standardpositionen, jedes Fenster bekommt einen eigenen Standardinhalt und eine Taste `F1`, `F2`, …, übrige Inhalte kommen als weitere Reiter dazu. Darunter steht, was im Widget-Blueprint unter `Windows` einzutragen ist.

## Debuggen und Testen zur Laufzeit

`<Kurzname>` ist der Klassenname ohne `Widget` bzw. `Content`: `TerminalWidget` → `Terminal`, `TerminalMapContent` → `TerminalMap`. Der optionale Filter schränkt auf Terminals bzw. Inhalte ein, deren Actor den Text im Namen hat. Alles nicht in Shipping-Builds.

| Befehl | Wirkung |
|---|---|
| `bcs.Terminal.List [Filter]` | Actor, alle Quellen, Kontakte, Auswahl, Übergabe und alle Fenster ins Output Log |
| `bcs.Terminal.Windows [Filter]` | jedes Fenster: Standardposition oder Layout, Platz gefunden oder `NO PLACE`, Taste, Reiter, gezeigter Inhalt, alle Inhalte (`NOT CREATED`, wenn keine Klasse eingetragen ist) |
| `bcs.Terminal.Show <Slot> <Name\|Index\|next\|default> [Filter]` | wechselt den Inhalt eines Fensters |
| `bcs.Terminal.Contents [Filter]` | `LogContent` aller Inhalte: Actor, Terminal, Filter, sichtbar, Werte |
| `bcs.Terminal.Refresh [Filter]` | liest alle sichtbaren Inhalte sofort neu |
| `bcs.Terminal.Select <Kontakt> [Filter]` | wählt den Kontakt, dessen Name den Text enthält, für alle Fenster |
| `bcs.Terminal.Next [Filter]`, `bcs.Terminal.Clear [Filter]` | nächster Kontakt, Auswahl aufheben |
| `bcs.Terminal.HandOver [Filter]`, `bcs.Terminal.AimClear [Filter]` | Übergabe an die Turmsysteme, Ausrichtungspunkt freigeben |
| `bcs.Terminal.Debug 1` | Statuszeile pro Terminal: Actor, Auswahl, gezeigter Inhalt jedes Fensters, Übergabe |
| `bcs.<Inhalt>.List [Filter]` | z. B. `bcs.TerminalMap.List`: Zustand und Werte dieses Inhaltstyps |
| `bcs.<Inhalt>.Refresh [Filter]` | liest den Inhalt sofort neu, auch wenn er gerade nicht sichtbar ist |
| `bcs.TerminalMap.Zoom <in\|out\|Meter> [Filter]` | zoomt die Karten |
| `bcs.Terminal.Brightness <Wert> [Filter]`, `bcs.<Inhalt>.Brightness <Wert> [Filter]` | Helligkeit des ganzen Terminals bzw. eines Inhaltstyps |
| `bcs.Terminal.Cameras [Filter]` | jede Kamera am Actor: Name, an, Mesh und Socket, Betrachter, Auflösung, Rate, wie viele gerade aufnehmen |
| `bcs.TerminalCamera.NextCamera [Filter]` | nächste Kamera in jeder Kamerasicht |
| `bcs.<Kurzname>.Camera <on\|off\|show\|hide\|log> [Filter]` | an jeder Klasse mit Kamera, z. B. `bcs.Turret.Camera show`: Bild klein auf den Bildschirm, ganz ohne Terminal |
| `bcs.Camera.MaxActive <n>` | höchstens so viele Kameras nehmen gleichzeitig auf, Standard 4 |
| `bcs.TerminalValues.List [Filter]` | jede Zeile: Name, Feld, Quellfilter, Wert und aus welcher Komponente, oder `NOT FOUND in any source` |
| `bcs.TerminalHelm.Drone [toggle\|mode] [Filter]` | startet oder holt die Drohne des gezeigten Schiffs bzw. wechselt ihren Modus |
| `bcs.<Inhalt>.Debug 1` | Statuszeile pro sichtbarem Inhalt, bei der Karte zusätzlich Klickradius um jeden Kontakt, beim HELM Kurs, Fahrt, Ruder und Krängung |

Pro Instanz gibt es `bDrawDebug` im Details-Panel, aus Blueprints `LogTerminal()` bzw. `Log<Kurzname>()`.

## Im Editor testen

Die Schritte im Schiff-Testprojekt, mit Steuerstand und Live-Status, stehen in der [Anleitung HELM-Terminal testen](../anleitungen/terminal-helm-test.md). Kurz:

1. In der App `TerminalWidget` (Terminal) anlegen und mit **Terminal mit Standardinhalten** die Inhalte dazu, oder `TerminalMapContent` und `TerminalStatusContent` (Terminal-Inhalt, beim Status *Kontaktkarte* aus- und *Live-Status* einschalten) von Hand anlegen, ins Projekt schreiben, *Development Editor* bauen.
2. Widget Blueprints `WBP_Map` (Elternklasse `TerminalMapContent`) und `WBP_Status` (Elternklasse `TerminalStatusContent`, Text `StatusListText`) anlegen.
3. `WBP_Terminal` (Elternklasse `TerminalWidget`) mit leerem Layout, `TargetActorTag` = `Ship`, zwei Fenster `Left` (Map) und `Right` (Status, Map).
4. Für den Steuerstand zusätzlich `TerminalHelmContent` (*Kontaktkarte* aus, *HELM* an) und `WBP_Helm` anlegen, z. B. als Fenster `Full` oder als zweiten Inhalt im Fenster `Left`.
5. Für die Kamera: im Turmsystem *Kamera für Terminal* einschalten, in Blender `SOCKET_Camera` an die Wiege, `TerminalCameraContent` (*Kontaktkarte* aus, *Kamerasicht* an) anlegen, `WBP_Camera` als zweiten Inhalt ins Fenster `Right`.
6. Für die Werteliste: `TerminalValuesContent` (*Kontaktkarte* aus, *Werteliste* an) und `WBP_Values` anlegen, im Details-Panel unter *Values › Rows* Zeilen hinzufügen und je `Value` aus dem Dropdown wählen, z. B. `Heat` mit `Source` `Front`, `ValueFont` setzen.
7. Anzeigen, spielen, dann `bcs.Terminal.Windows`, `bcs.Terminal.Show Right Camera`, `bcs.Terminal.Select <Name>`, `bcs.Terminal.Cameras`, `bcs.TerminalValues.List`, `bcs.Turret.List`.

## Ideen für später

Siehe [Konzept, Abschnitt 10](../konzepte/terminal-fenster-und-kamera.md#10-ideen-für-später). Alle vier Schritte des Konzepts sind umgesetzt.
