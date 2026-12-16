# Konzept: Terminal mit Fenstern, wechselbaren Inhalten und Kameras

> **Status:** abgestimmt. Alle vier Schritte sind umgesetzt: Fenster, Kern und Inhalte Karte, Lage, Status (1), Datenmarkierung und Werteliste (2), Kamera-Baustein `cam` und Kamerasicht (3), Gizmo im Plugin, Schnellstart und Fenster-Vorschau in der App (4). Siehe [Preset Terminal](../presets/terminal/README.md). Offene Ideen stehen in Abschnitt 10.
> **Baut auf:** Terminal aus PR 7 (Module `tm_*`), `TargetActorTag` und Turmsystem mit Blender-Sockets aus PR 9.

## Ziel

Das Terminal wird ein kleiner Computer: Es hat **fest positionierte Fenster**, die nicht geschlossen werden können, deren **Inhalt aber wechselbar** ist. Ein Fenster oben rechts zeigt zum Beispiel die Erfassungskarte und wechselt per Klick oder Taste auf die Kamerasicht des Turmsystems. Was ein Fenster zeigen kann, kommt aus den **Ausgaben der Presets**, die es heute schon gibt (`Data`-Struct jeder generierten Klasse).

Drei Teile:

1. **Fenster im Terminal**: eine flache Liste, pro Fenster ein Platz, ein Standardinhalt und wählbare weitere Inhalte.
2. **Inhalte**: kleine, eigene Widgets (Karte, Lage, Status, Kamerasicht, Werteliste), die das Terminal nur über eine Schnittstelle kennt.
3. **Kamera als Baustein**: Presets, bei denen es Sinn ergibt (Turmsystem, Erfassungssystem, später Antrieb), bekommen eine abschaltbare Kamera. Ihre Position kommt aus einem Blender-Empty `SOCKET_Camera` oder wird im Editor eingestellt. Alle Kameras sprechen dieselbe Schnittstelle, das Terminal zeigt jede davon in jedem Fenster.

Leitlinie für alles: **Der Editor bleibt flach.** Höchstens zwei Ebenen (Liste → Eintrag), Einstellungen eines Inhalts stehen im Inhalt selbst, nicht im Terminal.

## Überblick

```mermaid
flowchart LR
    subgraph Schiff["Actor des Terminals (Schiff, Station)"]
        E["Erfassungssystem<br/>Data: DetectedActors, SelectedTarget, …<br/>Kamera (optional)"]
        T["Turmsystem<br/>Data: AimTarget, Yaw, Ammo, Heat, …<br/>Kamera an SOCKET_Camera"]
        H["Health, Energie, Antrieb, Navigation<br/>Data: HealthRatio, AvailablePower, …"]
    end
    subgraph Terminal["Terminal (UserWidget)"]
        K["Kern: Actor finden, Takt,<br/>Werte lesen, gemeinsame Auswahl"]
        F1["Fenster 'Main'<br/>Karte | Kamera Turm"]
        F2["Fenster 'TopRight'<br/>Kamera Turm | Karte"]
        F3["Fenster 'Bottom'<br/>Status | Werteliste"]
    end
    E -. Ausgaben .-> K
    T -. Ausgaben .-> K
    H -. Ausgaben .-> K
    K --> F1 & F2 & F3
    T == "Render Target<br/>(IBcsCameraSource)" ==> F2
    F1 -- "Auswahl, Übergabe" --> E & T
```

## 1. Fenster

### Was ein Fenster ist

Ein Fenster ist ein **Platz im Layout** plus eine **Liste von Inhalten**, von denen immer genau einer sichtbar ist. Das Fenster selbst hat keinen Schließen-Knopf und keine eigene Position zur Laufzeit. Die Position legt das Layout fest.

Im Details-Panel des Terminals gibt es genau eine Liste `Windows`:

| Feld | Typ | Bedeutung |
|---|---|---|
| `Slot` | Name (Dropdown) | Wo das Fenster sitzt. Entweder der Name eines Elements im eigenen Layout (z. B. ein Border `Win_Radar`) oder eine Standardposition: `Full`, `Left`, `Right`, `Top`, `Bottom`, `TopLeft`, `TopRight`, `BottomLeft`, `BottomRight`, `Center`. |
| `Contents` | Liste | Die Inhalte, zwischen denen das Fenster wechselt. **Der erste ist der Standardinhalt.** Pro Eintrag nur: `Content` (Widget-Klasse eines Inhalts) und `Source` (optionaler Filter, z. B. `Front` für die vordere Turmkamera). |
| `SwitchKey` | Taste | Optional. Wechselt zum nächsten Inhalt, z. B. `F1` oder Gamepad-Schultertaste. |
| `bShowTabs` | bool | Zeigt eine schmale Reiterleiste mit den Namen der Inhalte. Klick auf einen Reiter wechselt. Aus: Wechsel nur per Taste oder Blueprint. |

Das sind vier Felder. Alles, was einen Inhalt betrifft (Kartenradius, Farben, Kameraauflösung), steht im Inhalt.

```text
Windows
 ├─ [0] Slot: Full-Left     Contents: [Karte], [Kamera · Front]   SwitchKey: F1   Tabs: ✓
 ├─ [1] Slot: TopRight      Contents: [Kamera · Front], [Karte]   SwitchKey: F2   Tabs: ✓
 └─ [2] Slot: BottomRight   Contents: [Status], [Werteliste]                      Tabs: ✓
```

### Zwei Wege zum Layout

- **Ohne UMG-Arbeit:** Slots mit Standardpositionen. Das Terminal legt die Fenster selbst als Raster an (Abstand und Rahmenfarbe als zwei Properties im Terminal). Ein frisch erstellter Widget-Blueprint zeigt so sofort etwas.
- **Eigenes Layout:** Im UMG-Designer Bereiche anlegen (Border, Overlay, Size Box …) und den Namen als `Slot` eintragen. Das Dropdown listet alle benannten Bereiche des Widget-Blueprints plus die Standardpositionen. Das Terminal hängt den Inhalt als Kind in den Bereich.

Beides darf gemischt werden. Gibt es einen Slot-Namen weder im Layout noch als Standardposition, meldet `bcs.Terminal.Windows` das als Fehler und das Fenster bleibt leer.

### Wechseln

| Weg | Wie |
|---|---|
| Reiter | Klick auf den Reiter (`bShowTabs`) |
| Taste | `SwitchKey` des Fensters: nächster Inhalt, am Ende wieder der erste |
| Blueprint | `SetWindowContent(Slot, Index)`, `SetWindowContentByLabel(Slot, Label)`, `NextWindowContent(Slot)`, `ResetWindows()` (alle auf Standard) |
| Konsole | `bcs.Terminal.Show <Slot> <Inhalt\|next\|default>` |

Event `OnWindowContentChanged(Slot, OldContent, NewContent)`.

Ein Klick **in** einen Inhalt gehört dem Inhalt (Karte wählt Kontakte). Deshalb wechselt ein Klick nicht das Fenster, sondern nur ein Klick auf den Reiter oder ein eigener Knopf. Ein Inhalt darf aber selbst einen Wechsel auslösen, z. B. Doppelklick auf einen Kontakt öffnet im Nachbarfenster die Kamera (`RequestContent(Slot, Label)` über das Terminal).

### Lebenszyklus der Inhalte

- Alle Inhalte eines Fensters werden einmal beim Aufbau des Terminals erstellt. Sichtbar ist nur der aktive, die anderen sind *Collapsed* und **pausiert**: kein Auffrischen, keine Kameraaufnahme.
- Der Zustand bleibt beim Wechsel erhalten (Zoom der Karte, gewählte Kamera).
- Derselbe Inhaltstyp darf in mehreren Fenstern stehen. Jedes Fenster hat dann eine eigene Instanz. Zwei Fenster mit derselben Kamera teilen sich ein Render Target.

## 2. Inhalte

### Schnittstelle `IBcsTerminalContent`

Jeder Inhalt ist ein UserWidget, das diese Schnittstelle erfüllt. Das Terminal kennt nur die Schnittstelle, nicht die Klasse.

| Funktion | Wann |
|---|---|
| `GetContentLabel()` | Name im Reiter, z. B. „Karte“ oder der Name der Kamera |
| `BindToTerminal(Terminal, SourceFilter)` | einmal nach dem Erstellen. Der Inhalt sucht hier seine Quelle über das Terminal |
| `OnContentShown()` / `OnContentHidden()` | beim Wechsel. Kamera startet bzw. stoppt die Aufnahme |
| `RefreshContent()` | im Takt des Terminals, nur wenn sichtbar |
| `OnTerminalSelectionChanged(Actor)` | wenn sich die gemeinsame Auswahl ändert |
| `LogContent()` | für `bcs.Terminal.Contents` |

Die Schnittstelle ist `Blueprintable`. Ein Inhalt kann also auch ein reiner Widget-Blueprint sein, ohne generierte Klasse.

### Was beim Terminal bleibt, was in die Inhalte wandert

Heute steckt alles in einer Klasse (rund 40 Properties). Neu:

| Bleibt im Terminal (Kern) | Wandert in einen Inhalt |
|---|---|
| `TargetActor`, `TargetActorTag`, `RefreshInterval` | Kontaktkarte `tm_map` → Inhalt **Karte** (Radius, Zoom, Farben, Beschriftung, Skalierung) |
| Werte lesen per Name (`ReadTerminalNumber`, `ReadTerminalText`, `CallTerminalFunction`) | Lageanzeige `tm_nav` → Inhalt **Lage** |
| **Gemeinsame Auswahl** (gewählter Kontakt) und Abgleich mit dem Erfassungssystem | Live-Status `tm_status` → Inhalt **Status** |
| Übergabe an das Turmsystem `tm_aim` (wirkt auf die Auswahl, egal welches Fenster sie gesetzt hat) | neu: Inhalt **Kamerasicht** |
| `Windows`, Reiter, Tasten | neu: Inhalt **Werteliste** |
| Debug `tm_debug` | |

Die Auswahl liegt bewusst im Kern: Wählt man in der Karte einen Kontakt, zeigt die Kamerasicht in einem anderen Fenster sofort den Zielmarker, und das Turmsystem bekommt den Kontakt, ohne dass die Fenster voneinander wissen.

### Die Inhaltstypen

Ein neues Preset **Terminal-Inhalt** (Grundtyp UserWidget). Pro Klasse genau ein Inhaltstyp, die Typ-Bausteine schließen sich gegenseitig aus. Dadurch bleibt jede Klasse klein und ihr Details-Panel kurz.

| Baustein | Inhalt | Liest | Wichtigste Einstellungen |
|---|---|---|---|
| `tc_core` | Grundgerüst, erfüllt `IBcsTerminalContent` | | `Label` |
| `tc_map` | Kontaktkarte (heutiger Code aus `tm_map`) | `DetectedActors`, gemeinsame Auswahl | Radius, Zoom, `bHeadingUp`, Farben |
| `tc_nav` | Lage: Position, Kurs, Geschwindigkeit, Ruder, Fahrstufe | Transformation, `Throttle`, `Heading`, `CurrentSpeed` | Textfelder |
| `tc_status` | Zustand aller Systeme | `bOnline`, `State`, `Heat`, `bOverheated`, `HealthRatio`, `bDead` | `DamagedBelow` |
| `tc_camera` | Kamerasicht einer `IBcsCameraSource` | Render Target, gemeinsame Auswahl | `bShowCrosshair`, `bShowTargetMarker`, `bShowInfo` (Name, Winkel), `NextCameraKey` |
| `tc_values` | **Werteliste**: beliebige Ausgaben als Zeilen | jede Ausgabe per Name | `Rows`: Liste aus *Quelle* (Filter) und *Wert* (Dropdown aller Ausgaben im Projekt) |
| `tc_gauges` | **Anzeigen**: beliebige Ausgaben grafisch | jede Ausgabe per Name | `Gauges`: *Wert*, *Quelle*, *Typ* (Drehung, Balken, Text, Lampe), `ZeroAngle`, eigene `Symbols` |
| `tc_debug` | Konsolenbefehle und CVar des Inhalts | | `bDrawDebug` |

Die **Werteliste** ist das „zeige hier, was ich will“: Sie braucht keinen eigenen Code pro Preset. Jede Ausgabe, die ein Preset heute hat, ist sofort anzeigbar.

### Schnellstart in der App

Damit niemand fünf Klassen von Hand anlegen muss: Der Schritt „Klasse anlegen“ bekommt beim Preset Terminal den Knopf **Terminal mit Standardinhalten**. Er legt in einem Rutsch an:

- `TerminalWidget` (Terminal),
- `TerminalMapContent`, `TerminalNavContent`, `TerminalStatusContent`, `TerminalCameraContent`, `TerminalValuesContent` (Terminal-Inhalt, je ein Typ).

Abwählbar vor dem Schreiben. Der Generator muss dafür nichts Neues können, jede Klasse ist eine normale Klasse.

## 3. Ausgaben der Presets als Datenquelle

Die Grundlage gibt es schon: Jede generierte Klasse hat `Data` mit allen Ausgaben ihrer aktiven Bausteine, das Terminal liest per Name (erst `Data`, dann eigene Properties). Das bleibt. Neu kommen nur zwei Kleinigkeiten dazu:

1. **Markierung:** Jede generierte `F<Name>Data` bekommt `meta=(BcsData)`. Damit kann ein Dropdown im Editor alle Ausgaben aller generierten Klassen im Projekt auflisten, ohne dass ein Actor läuft. Tippfehler in Feldnamen fallen weg.
2. **Anzeigename und Einheit** pro Ausgabe (aus `label` und einer neuen optionalen `einheit` im Baustein) als `meta=(DisplayName, Units)`. Die Werteliste und der Status zeigen dann „Munition 42“ statt „Ammo 42“.

Heute vorhandene Ausgaben und der Inhalt, der sie zeigt:

| Preset | Ausgaben | Passender Inhalt |
|---|---|---|
| Erfassungssystem | `DetectedActors`, `SelectedTarget`, `SelectedDistance`, `DetectionStatus`, `ContactCount`, `NearestDistance`, `ScanRadius`, `HostileCount`, `SweepAngle`, `bJammed` | Karte, Werteliste, Kamera (optional) |
| Turmsystem | `AimTarget`, `bAimed`, `bAtRest`, `Yaw`, `Pitch`, `Ammo`, `AmmoRatio`, `bReloading`, `Heat`, `bOverheated` | **Kamera**, Status, Werteliste |
| Lebenspunkte | `HealthRatio`, `bDead` | Status, Werteliste |
| Energie | `AvailablePower`, `CurrentLoad` | Werteliste |
| Antrieb | `CurrentSpeed`, `Throttle`, `FuelRatio`, `bBoosting` | Lage, Werteliste |
| Navigation | `CurrentWaypoint`, `DistanceToWaypoint`, `Heading`, `bAutopilot`, `bCollisionWarning` | Lage, Werteliste |
| Systembasis | `bOnline`, `HealthRatio` | Status |

## 4. Kamera

### Generischer Baustein `cam` „Kamera für Terminal“

Ein allgemeiner Baustein, den jedes Preset mit Grundtyp Scene Component oder Actor anbieten kann. Standard **aus**. Freigeschaltet zunächst für Turmsystem und Erfassungssystem.

Er erzeugt zur Laufzeit eine `USceneCaptureComponent2D` und ein Render Target und erfüllt die Schnittstelle `IBcsCameraSource`. Properties, alle in der Kategorie **Kamera**, ohne Unterlisten:

| Property | Bedeutung |
|---|---|
| `bCameraEnabled` | Kamera an oder aus, auch zur Laufzeit |
| `CameraLabel` | Name im Terminal, z. B. „Turm vorn“. Leer: Name der Komponente |
| `CameraMesh` | Dropdown der Meshes im Blueprint, an dem die Kamera sitzt. Leer: das Mesh, an dem die Komponente hängt |
| `CameraSocket` | Dropdown der Sockets dieses Meshes. **Auto**: erster Socket, dessen Name mit `Camera` beginnt (Blender: `SOCKET_Camera`, `SOCKET_Camera_Front`) |
| `CameraOffset` | Verschiebung und Drehung relativ zum Socket, zum Feinjustieren |
| `FieldOfView` | Blickwinkel |
| `Resolution` | Auswahl 256, 512, 1024, 2048 (quadratisch oder 16:9 über `AspectRatio`) |
| `CaptureRate` | Bilder pro Sekunde. 0 = jedes Frame |
| `Quality` | *Günstig* (ohne Schatten, Nebel, Lumen, Partikel), *Normal*, *Voll* |

Funktionen: `SetCameraEnabled`, `GetCameraTexture`, `GetCameraTransform`, `SetCameraZoom` (FoV), Event `OnCameraEnabledChanged`.

### Position: Blender-Socket oder Editor

```mermaid
flowchart TD
    A[BeginPlay oder Einstellung geändert] --> M{CameraMesh gesetzt?}
    M -- nein --> P[Mesh, an dem die Komponente hängt]
    M -- ja --> Q[dieses Mesh]
    P & Q --> S{CameraSocket}
    S -- Auto --> F["ersten Socket 'Camera…' suchen"]
    S -- Name --> G[diesen Socket nehmen]
    F -- keiner --> H[Ursprung des Meshes, Warnung im Log]
    F -- gefunden --> I[Kamera an den Socket hängen]
    G --> I
    H --> J[+ CameraOffset]
    I --> J
```

- **Blender:** Empty `SOCKET_Camera` als Kind des Meshes, mit Blick nach vorn. Welche Socket-Achse nach dem Export vorn ist, stellt `SocketAxes` ein (Standard Blender-Export: Z vorn, X oben, siehe [Socket-Achsen](../presets/_gemeinsam/socket-achsen.md)). Beim Turmsystem kommt es typischerweise an die Wiege oder ein Rohr, dann schwenkt die Kamera automatisch mit, weil das Teil zur Laufzeit unter seinem Drehpunkt hängt.
- **Turmsystem:** *Create Sockets From Meshes* erkennt `Camera…` und legt keinen Socket-Eintrag an, sondern füllt `CameraSocket`. Die Kamera bleibt damit ein eigener, gleichartiger Baustein in jedem Preset und kein Sonderfall der Turm-Socketliste.
- **Editor:** Die Kamera wird schon in `OnRegister` angelegt, also auch in der Blueprint-Vorschau. Das Plugin bringt einen **Viewport-Gizmo** für alle Klassen mit `IBcsCameraSource`: Blickkegel zeichnen, `CameraOffset` mit der Maus verschieben und drehen. Ohne Plugin (z. B. im verteilten Spiel) läuft alles weiter, nur der Gizmo fehlt.

### Schnittstelle `IBcsCameraSource`

| Funktion | Zweck |
|---|---|
| `GetCameraLabel()` | Name für Reiter und Liste |
| `AcquireCameraView(Viewer)` / `ReleaseCameraView(Viewer)` | Zähler: Aufnahme läuft nur, solange mindestens ein sichtbares Fenster die Kamera zeigt |
| `GetCameraTexture()` | Render Target zum Anzeigen |
| `GetCameraTransform()` | für Zielmarker in der Kamerasicht |
| `IsCameraAvailable()` | aus, offline (Baustein Zustand) oder zerstört |

Das Terminal findet Kameras wie alle anderen Werte: unter den Komponenten seines Actors, gefiltert über `Source` im Fenster-Eintrag. Mehrere Kameras an einem Schiff (Turm vorn, Turm hinten, Erfassung Mast) sind kein Problem: `Source` = `Front` wählt eine feste, leer heißt „die erste“, und `NextCameraKey` im Inhalt schaltet durch alle.

## 5. Editor übersichtlich halten

Regeln, nach denen umgesetzt wird:

1. **Höchstens zwei Ebenen.** `Windows[i].Contents[j]` ist die tiefste Stelle, und dort stehen nur zwei Felder.
2. **Einstellungen gehören dem, der sie nutzt.** Kartenfarben stehen in der Karte, Kameraauflösung in der Kamera. Das Terminal-Panel hat danach drei Kategorien: *Terminal*, *Terminal \| Fenster*, *Debug*.
3. **Seltenes nach unten.** Feldnamen-Überschreibungen (`RudderField`, `HealthField`, …) wandern in *Erweitert* (`AdvancedDisplay`) und sind zugeklappt.
4. **Nur zeigen, was gilt.** `EditCondition` und `EditConditionHides` für abhängige Felder (wie schon im Turmsystem), z. B. `CaptureRate` nur bei eingeschalteter Kamera.
5. **Dropdowns statt Freitext** für Slot, Inhalt, Mesh, Socket und Ausgaben.
6. **In der App** zeigt der Terminal-Schritt eine kleine Vorschau des Rasters mit den Fenstern und ihren Inhalten, statt einer langen Formularliste.

Ungefähr so sieht das Terminal-Panel danach aus:

```text
▾ Terminal
    Target Actor        [ BP_Schiff        ]
    Target Actor Tag    [ Ship             ]
    Refresh Interval    [ 0.1 s ]
▾ Terminal | Fenster
    Windows             3 Einträge   (je Slot · Inhalte · Taste · Reiter)
    Window Gap          [ 8 ]
    Frame Color         [ ■ ]
▸ Terminal | Erweitert     (Feldnamen, Funktionsnamen)
▾ Debug
    Draw Debug          [ ]
```

## 6. Debuggen und Testen

Nach der Projektkonvention, alles in `#if !UE_BUILD_SHIPPING`.

| Befehl | Wirkung |
|---|---|
| `bcs.Terminal.Windows [Filter]` | jedes Fenster: Slot gefunden ja/nein, Standardposition oder Layout, aktiver Inhalt, alle Inhalte |
| `bcs.Terminal.Show <Slot> <Inhalt\|next\|default> [Filter]` | wechselt den Inhalt eines Fensters |
| `bcs.Terminal.Contents [Filter]` | ruft `LogContent` aller Inhalte auf (Quelle gefunden, letzte Werte) |
| `bcs.Terminal.Cameras [Filter]` | alle Kameraquellen am Actor: Name, an, Socket gefunden, Betrachter, Auflösung, Rate |
| `bcs.Terminal.List`, `Select`, `Next`, `Clear`, `HandOver`, `AimClear` | wie heute, wirken auf die gemeinsame Auswahl |
| `bcs.Terminal.Debug 1` | Fensterrahmen mit Slot-Namen, aktive Inhalte, Statuszeile |
| `bcs.<Kurzname>.Camera <on\|off\|show\|hide\|log\|state>` | pro Klasse mit Kamera, z. B. `bcs.Turret.Camera show` legt das Bild der Kamera klein auf den Bildschirm, auch ohne Terminal |
| `bcs.<Kurzname>.Debug 1` | zeichnet zusätzlich den Blickkegel der Kamera |
| `bcs.Camera.MaxActive <n>` | Obergrenze gleichzeitig aufnehmender Kameras im ganzen Spiel (Standard 4) |
| `bcs.<Inhalt>.List`, CVar `bcs.<Inhalt>.Debug` | pro Inhaltsklasse, z. B. `bcs.TerminalMap.List` |

Blueprint: `LogTerminal()` (jetzt mit Fenstern), `LogContent()` pro Inhalt, `LogCamera()` in jeder Klasse mit Kamera.

## 7. Einschränkungen

| Thema | Was gilt |
|---|---|
| **Kosten der Kameras** | Jede aufnehmende Kamera rendert die Szene ein weiteres Mal. Deshalb: Aufnahme nur, wenn ein sichtbares Fenster sie zeigt (Zähler), `CaptureRate` begrenzen, `Quality` *Günstig* als Standard, `bcs.Camera.MaxActive` als harte Grenze. Lumen, Nanite und Virtual Shadow Maps in der Aufnahme sind teuer und in *Günstig* aus. |
| **Render Targets** | Speicher pro Kamera: 1024 × 1024 RGBA8 ≈ 4 MB. Kein Auto-Exposure und kein Motion Blur in der Aufnahme (sonst flackert das Bild). Unter macOS (Metal) und Windows (DX12) gleich, nur Standardformate. |
| **Possession** | Nicht nötig. Terminal, Inhalte und Kameras lesen nur Komponenten eines Actors (`TargetActor`, `TargetActorTag`). Nur das **Bedienen** (Klick, Taste, Mausrad) braucht einen Spieler, dessen Eingaben beim Widget ankommen. |
| **Tasten im Raum** | Ein Terminal auf einer Widget Component im Level bekommt Tasten nicht von selbst. Klicks gehen über eine Widget Interaction Component. Für `SwitchKey` gibt es `HandleTerminalKey(Key)`, das man aus dem Player Controller oder der Spielfigur aufruft. |
| **Multiplayer** | Wie heute eingeschränkt: Anzeige und Kameras laufen auf jedem Rechner lokal (Render Targets werden nie repliziert, das ist richtig so). Auswahl und Übergabe wirken nur mit Authority, Server-RPC fehlt weiterhin. |
| **Lesen per Name** | Bleibt. Durch Dropdowns und `meta=(BcsData)` fallen Tippfehler weitgehend weg. Property-Zeiger werden pro Quelle gecacht, damit der Takt bei vielen Fenstern günstig bleibt. |
| **Blueprint-Vorschau der Kamera** | Die Kamera in `OnRegister` anzulegen heißt, sie existiert auch im Editor. Sie nimmt dort nicht auf (nur im Spiel), damit der Editor nicht langsamer wird. |
| **Generator** | `UINTERFACE`s brauchen eine eigene Header-Datei mit `.generated.h`. Geplant: `BCS_Interfaces.h`, einmal pro Projekt wie `BCS_SharedTypes.h`. |

## 8. Umstieg vom heutigen Terminal

Das heutige Terminal ist noch nicht im Einsatz. Empfehlung: **sauberer Schnitt** auf Preset-Version 2. Die Kartenlogik, Lageanzeige und Status ziehen fast unverändert in die Inhalte um, `tm_core` und `tm_aim` bleiben im Terminal. Die Anleitungen (heute `docs/presets/terminal/` und `docs/presets/terminal_content/`) werden auf Fenster umgeschrieben. Ein alter Widget-Blueprint mit `ContactMap` muss danach neu auf ein Fenster mit Inhalt *Karte* gestellt werden.

## 9. Umsetzung in Schritten

1. **Fenster und Kern:** `Windows`, Standardpositionen, Reiter, Taste, `IBcsTerminalContent`, gemeinsame Auswahl, Konsolenbefehle. Inhalte *Karte*, *Lage*, *Status* aus dem heutigen Code.
2. **Werteliste und Datenmarkierung:** `meta=(BcsData)`, Anzeigenamen, Dropdown aller Ausgaben, Inhalt *Werteliste*.
3. **Kamera:** Baustein `cam`, `IBcsCameraSource`, Inhalt *Kamerasicht*, Socket-Erkennung, Zähler und Obergrenze. Zuerst im Turmsystem.
4. **Editor-Komfort:** Viewport-Gizmo im Plugin, Schnellstart-Knopf und Rastervorschau in der App.

Jeder Schritt ist für sich testbar und wird in Unreal 5.8 auf Windows und macOS gebaut.

## 10. Ideen für später

Gesammelt, nicht beauftragt. Jede Idee ist für sich umsetzbar und baut auf dem fertigen Stand auf.

| Idee | Was | Wie es andocken würde |
|---|---|---|
| **Automatischer Wechsel bei Ereignissen** | Ein Fenster springt bei Überhitzung, Treffer oder neuem Kontakt auf *Status* bzw. *Karte* und nach einer Haltezeit zurück. | Pro Fenster-Eintrag optional `AutoShowOn` (Ereignis) und `HoldTime`, pro Inhalt eine Priorität. Das Terminal hört auf die `On…`-Events der Komponenten und ruft `SetWindowContent`. Ein Wechsel von Hand sperrt den Automatismus für die Haltezeit. |
| **Bild im Bild** | Kleine Kamera in einer Ecke eines anderen Inhalts, z. B. die Turmkamera über der Karte. | Als Option im Inhalt-Grundgerüst: `PictureInPicture` (Kamera-Filter, Ecke, Größe). Nutzt `AcquireCameraView` wie die Kamerasicht, zählt also beim Limit `bcs.Camera.MaxActive` mit. |
| **Verlauf als Kurve** | Werte über die Zeit (Energie, Hitze, Geschwindigkeit) als Linie, mit Grenzen als Strich. | Neuer Inhaltstyp `tc_graph` mit denselben Zeilen wie die Werteliste (`Value`, `Source`, `Unit`), dazu `HistorySeconds` und Ringpuffer pro Zeile, gezeichnet in `NativePaint`. |
| **Konsole als Inhalt** | Ein Fenster, das `bcs.*`-Befehle annimmt und die Antwort zeigt, für das „echter Computer“-Gefühl und zum Testen im Spiel ohne Tilde-Konsole. | Inhaltstyp `tc_console`: Eingabezeile, Verlauf, `GEngine->Exec` nur mit Befehlen, die mit `bcs.` beginnen. Antworten über ein eigenes Output Device. Nicht in Shipping. |
| **Fokus per Gamepad** | Gamepad oder Tasten wählen ein aktives Fenster, sein Rahmen leuchtet, Eingaben gehen nur dorthin. | `FocusedWindow` im Terminal, Tasten für vor/zurück, `HandleContentKey` nur an das aktive Fenster. Später auf Common UI umstellbar. |
| **Gemeinsame Auswahl über zwei Terminals** | Brücke und Feuerleitstand zeigen dieselbe Auswahl, wer wählt, wählt für beide. | Die Auswahl wandert aus dem Terminal in eine kleine Komponente am Actor (`SelectionGroup`), die Terminals lesen und schreiben dort. Ein Terminal ohne Gruppe verhält sich wie heute. |
| **Multiplayer: Server-RPCs** | Auswahl, Übergabe und Kamera an/aus wirken auch auf dem Server und bei anderen Spielern. | Ein Terminal ist ein Widget und hat keine RPCs. Deshalb über die Komponente am Actor (wie oben) mit `Server_SetSelection`, `Server_HandOver`, `Server_SetCameraEnabled`. Die Kamera selbst bleibt lokal, nur der Schalter wird repliziert. |
| **Layout-Vorlagen über das Plugin** | Widget-Blueprint mit fertigem Raster direkt im Editor anlegen. | Die Raster der Fenster-Vorschau in der App gibt es schon. Das Plugin könnte daraus einen Widget-Blueprint mit gefüllter `Windows`-Liste erzeugen. |
| **Kamerasicht bedienen** | In der Kamera auf einen Kontakt klicken, um ihn zu wählen; Zoom per Mausrad; Kamera folgt einem Ziel. | Klick über `ProjectToCamera` rückwärts, Zoom über `SetCameraZoom`. |
| **Werteliste zur Laufzeit beschriften** | Zeilen aus `AddValueRow` zeigen heute den Feldnamen. | Anzeigenamen und Einheiten als kleine Tabelle in die generierte Klasse schreiben, damit sie auch im gepackten Spiel da sind. |
| **Gizmo für Actor-Klassen** | Der Viewport-Gizmo geht heute nur bei Scene Components. | Zweiter Visualizer für die Wurzel-Komponente eines Actors mit Kamera. |
| **Weitere Kameras** | Antrieb (Heckansicht), Andockkamera, freie Kamera als eigenes Actor-Preset. | Baustein `cam` ist allgemein, es fehlen nur Presets und Sockets. |
