# Preset: Terminal

Bedienpult als Widget für die Brücke oder eine Station: zeigt Lage, Kontakte und den Zustand der Schiffssysteme und gibt einen gewählten Kontakt an das Turmsystem weiter. Die generierte Klasse wird Elternklasse eines Widget-Blueprints, das Layout baust du im UMG-Designer.

- **Standard-Grundtyp:** User Widget (`UCLASS(Abstract)`)
- **Empfohlene Bausteine:** keine. Für die Übergabe an den Turm braucht das [Turmsystem](turm.md) den Baustein *Ausrichtungspunkt von außen*.
- **Multiplayer:** 🟡 eingeschränkt. Die Anzeige läuft lokal und liest die replizierten Daten. Auswahl im Erfassungssystem und Übergabe an das Turmsystem rufen deren Funktionen direkt auf und wirken nur, wo Authority ist (Standalone, Listen-Server). Für Clients fehlt der Baustein „Server-Aufrufe“.
- **Systembasis:** nicht verfügbar (Widgets sind keine Schiffssysteme)
- **Build.cs:** braucht `UMG`, `Slate`, `SlateCore` und `InputCore` in den Abhängigkeiten des Moduls.

## Aufbau: Kern plus Module

```mermaid
flowchart LR
    subgraph Actor["Actor des Terminals (TargetActor, TargetActorTag oder eigener Pawn)"]
        A[Actor selbst]
        D[Erfassungssystem<br/>Data.DetectedActors]
        T[Turmsystem<br/>SetAimTarget, Heat]
        H[Health<br/>Data.HealthRatio, bDead]
        X[weitere Komponenten<br/>bOnline, State, …]
    end
    C[tm_core<br/>findet den Actor, liest im Takt,<br/>liest Werte per Name] --> N[tm_nav<br/>Lageanzeige]
    C --> M[tm_map<br/>Kontaktkarte]
    M --> P[tm_aim<br/>Übergabe an Turmsystem]
    C --> S[tm_status<br/>Live-Status]
    A -. Transformation .-> N
    D -. DetectedActors .-> M
    M -. SelectTarget .-> D
    P -. SetAimTarget .-> T
    T -. Heat, bOverheated .-> S
    H -. HealthRatio, bDead .-> S
    X -. bOnline, State .-> S
```

Das Terminal hängt an **keiner bestimmten Klasse**. Der Kern liest Werte per Name: zuerst in der Daten-Struct `Data` einer generierten Klasse (dort landen alle Ausgaben), dann in den eigenen Properties der Komponente. Funktionen ruft er per Name über die Reflection von Unreal auf. Dadurch:

- funktioniert dasselbe Terminal mit jedem Erfassungs-, Turm- oder Health-Component, egal wie die Klassen heißen;
- liest der Live-Status jede Komponente, die einen der bekannten Werte hat, auch mehrere Türme oder eigene Systeme, ohne Verdrahtung;
- lassen sich alle Feldnamen im Details-Panel ändern (`ContactListField`, `RudderField`, `HealthField`, …), falls eigene Klassen andere Namen nutzen.

Der Preis: Tippfehler in Feldnamen fallen erst zur Laufzeit auf. Dafür gibt es `bcs.Terminal.List`, das jede Quelle und jeden gefundenen Wert ins Log schreibt.

## Funktionen

| Baustein | Std. | Benötigt | Liest | Erzeugt |
|---|---|---|---|---|
| **Terminal-Grundgerüst** `tm_core` | ✓ | | | `TargetActor` (ExposeOnSpawn), `TargetActorTag` (erster Actor mit diesem Tag, wenn `TargetActor` leer ist; sonst eigener Pawn), `RefreshInterval`, `GetTerminalActor`, `SetTerminalActor`, `RefreshTerminal`, `GetTerminalSources`, Event `OnTerminalRefreshed`, Lesehilfen `ReadTerminalNumber`, `ReadTerminalText`, `CallTerminalFunction` |
| **Lageanzeige** `tm_nav` | ✓ | Grundgerüst | Transformation und Geschwindigkeit des Actors, `RudderAngle`, `Throttle` | `FTerminalNavState` (Position, Rotation, Kurs, Geschwindigkeit, Ruder, Fahrstufe), `GetNavState`, Event `OnNavStateUpdated`, Textfelder `PositionText`, `HeadingText`, `AttitudeText`, `SpeedText`, `RudderText`, `ThrottleText` |
| **Kontaktkarte** `tm_map` | ✓ | Grundgerüst | `DetectedActors` (Liste mit `Actor`, `bSelected`) | `FTerminalContact` (Name, Entfernung, Peilung, relative Position, Höhe, Geschwindigkeit, Kartenposition, Auswahl), `GetContacts`, `SelectContact`, `SelectNextContact`, `ClearContactSelection`, `SelectContactAt`, `ZoomIn`, `ZoomOut`, `SetMapRange`, `MapPositionToLocal`, Events `OnContactsUpdated`, `OnContactSelected`, Kartenbereich `ContactMap`, Textfelder `ContactListText`, `SelectedContactText` |
| **Kontakt an Turmsystem übergeben** `tm_aim` | ✓ | Kontaktkarte | Funktion `SetAimTarget` | `bAutoHandOver`, `HandOverToTurret`, `HandOverSelectedContact`, `ClearTurretAim`, `GetTurretSystems`, `TurretFilter`, Event `OnContactHandedOver` |
| **Live-Status der Komponenten** `tm_status` | ✓ | Grundgerüst | `bOnline`, `State`, `Heat`, `bOverheated`, `HealthRatio`, `bDead` | `FTerminalSystemStatus` und `ETerminalSystemState` (Online, Offline, Overheated, Damaged, Destroyed), `GetSystemStatus`, Event `OnSystemStatusUpdated`, Textfeld `StatusListText`, Schwelle `DamagedBelow` |
| **Debug und Konsolenbefehle** `tm_debug` | ✓ | Grundgerüst | | `bDrawDebug`, `LogTerminal`, Konsolenbefehle `bcs.<Kurzname>.*`, CVar `bcs.<Kurzname>.Debug`. Nicht in Shipping-Builds |

Textfelder und Kartenbereich sind `BindWidgetOptional`: Gibt es im Widget-Blueprint ein Element mit genau diesem Namen, wird es befüllt. Fehlt es, passiert nichts.

## Kontaktkarte

- **Darstellung:** runde Karte, Schiff in der Mitte mit Strich in Fahrtrichtung, Ringe bei vollem und halbem Radius, Kontakte als Rauten. Der gewählte Kontakt ist größer und rot, ein an das Turmsystem übergebener hat einen Ring. Mit `LabelFont` stehen Name und Entfernung daneben.
- **Ausrichtung:** `bHeadingUp` an (Standard) dreht die Karte mit dem Schiff, Bug zeigt nach oben. Aus: Norden (Welt-X) oben, der Strich zeigt den Kurs.
- **Zoom:** Mausrad über der Karte, `ZoomIn` und `ZoomOut` (Faktor `ZoomStep`), `SetMapRange` oder `bcs.Terminal.Zoom`. Grenzen `MinMapRange` und `MaxMapRange`.
- **Wählen:** Linksklick auf einen Kontakt (innerhalb `PickRadius` Pixel), `SelectContact` aus Blueprints (z. B. aus einer Liste), `SelectNextContact` für Gamepad oder Tasten. Mit `bSyncDetection` (Standard an) geht die Wahl auch an das Erfassungssystem (`SelectTarget`), sodass alles, was dessen Auswahl liest, mitzieht.
- **Eigene Optik:** `bDrawMap` aus und im Widget-Blueprint mit `GetContacts` und `MapPositionToLocal` eigene Icons platzieren. Klicks wählen weiter über C++.

Das Widget muss Klicks bekommen: Sichtbarkeit *Visible* (nicht *Self Hit Test Invisible*), und der Spieler braucht einen Mauszeiger bzw. einen Eingabemodus, der UI erlaubt.

## Kontakt an das Turmsystem übergeben

```mermaid
sequenceDiagram
    participant U as Spieler
    participant W as Terminal
    participant E as Erfassungssystem
    participant T as Turmsystem
    U->>W: Klick auf Kontakt
    W->>W: SelectContact
    W->>E: SelectTarget(Kontakt) (bSyncDetection)
    W->>T: SetAimTarget(Kontakt) (bAutoHandOver)
    T->>T: UpdateAim: Ausrichtungspunkt hat Vorrang
    W-->>U: OnContactSelected, OnContactHandedOver
```

Das Terminal sucht unter allen Komponenten des Actors die, die eine Funktion `SetAimTarget` haben (Name änderbar über `AimFunction`), und gibt ihnen den Kontakt. Mit `TurretFilter` lässt sich auf Komponenten einschränken, deren Name einen Text enthält, z. B. `Front`. Ist `bAutoHandOver` aus, übergibt erst `HandOverSelectedContact`, etwa von einem Knopf „Ziel zuweisen“. Wird die Auswahl aufgehoben, gibt das Terminal den Ausrichtungspunkt frei (`ClearAimTarget`).

Einrichten im Turmsystem: Baustein **Ausrichtungspunkt von außen** einschalten (schaltet *Auf Ziel ausrichten* mit ein).

## Debuggen und Testen zur Laufzeit

`<Kurzname>` ist der Klassenname ohne `Widget`, bei `TerminalWidget` also `Terminal`. Der optionale Filter schränkt auf Terminals ein, deren angezeigter Actor den Text im Namen hat.

| Befehl | Wirkung |
|---|---|
| `bcs.Terminal.List [Filter]` | schreibt Actor, alle Quellen (mit Hinweis, wer eine Daten-Struct hat) und die Werte aller Module ins Output Log: Lage, Ruder gefunden oder nicht, Kartenradius, jeder Kontakt mit Entfernung, Peilung und Kartenposition, übergebener Kontakt, Status jeder Komponente |
| `bcs.Terminal.Refresh [Filter]` | liest alle Module sofort neu |
| `bcs.Terminal.Select <Kontakt> [Filter]` | wählt den Kontakt, dessen Name den Text enthält (wie ein Klick) |
| `bcs.Terminal.Next [Filter]` | wählt den nächsten Kontakt der Liste |
| `bcs.Terminal.Clear [Filter]` | hebt die Auswahl auf |
| `bcs.Terminal.Zoom <in\|out\|Meter> [Filter]` | zoomt eine Stufe oder setzt den Kartenradius in Metern |
| `bcs.Terminal.HandOver [Filter]` | übergibt den gewählten Kontakt an die Turmsysteme und meldet, wie viele ihn angenommen haben |
| `bcs.Terminal.AimClear [Filter]` | gibt den Ausrichtungspunkt der Turmsysteme frei |
| `bcs.Terminal.Debug 1` | zeigt für jedes Terminal eine Statuszeile auf dem Bildschirm und zeichnet den Klickradius um jeden Kontakt. `0` schaltet ab |

Pro Instanz gibt es das Häkchen `bDrawDebug` im Details-Panel und das Loggen aus Blueprints über `LogTerminal`. Befehle, CVar und Anzeige werden in Shipping-Builds nicht mitgebaut.

Das Terminal braucht kein possessed Schiff: Läuft der Spieler als eigene Figur auf dem Schiff herum, zeigt es über `TargetActor` oder `TargetActorTag` trotzdem das Schiff. Eine Schritt-für-Schritt-Anleitung für ein bestehendes Schiff steht in [Anleitung: Schiff-Test](../anleitungen/schiff-test.md).

Ein typischer Test im Editor: Schiff mit Erfassungssystem und Turmsystem (mit *Ausrichtungspunkt von außen*) spielen, Terminal anzeigen, dann `bcs.Terminal.List` (sind alle Quellen da?), `bcs.Terminal.Select Pirat`, `bcs.Turret.List` (Ausrichtungspunkt gesetzt?).

## Ideen für später

- Server-RPC für Auswahl und Übergabe, damit das Terminal auch auf Clients steuert.
- Weitere Module: Energieverteilung (Leistung und Last aus dem Energie-Preset), Antrieb (Schub, Treibstoff), Wegpunkte der Navigation auf der Karte, Munition und Feuerbereitschaft des Turms.
- Kontakt-Icons nach Freund-Feind-Kennung oder Klasse, Geschwindigkeitsvektor auf der Karte, Spur der letzten Positionen.
- Ruder-Baustein im Antriebs- oder Navigations-Preset, der `RudderAngle` ausgibt (heute liest die Lageanzeige ihn nur, wenn eine eigene Komponente ihn hat).
- Common UI als alternative Basis, Fokus- und Gamepad-Navigation über die Kontaktliste.
