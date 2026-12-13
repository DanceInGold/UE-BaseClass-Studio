# 🖥️ Terminal · Setup im ShipTest

← [Terminal](../README.md) · [Beispielprojekt ShipTest](../../_gemeinsam/beispielprojekt-shiptest.md)

Am Ende hängt an der Konsole der Brücke ein **Bildschirm mit zwei Fenstern**: links der Steuerstand **HELM**, rechts der **Live-Status**, umschaltbar auf einen zweiten Steuerstand mit Norden oben.

**Voraussetzung:** das fertige [Beispielprojekt](../../_gemeinsam/beispielprojekt-shiptest.md) mit `BP_Ship`, Platz HELM, Drohne, Lebenspunkten und Spielfigur. Die Klassen `TerminalWidget`, `TerminalHelmContent` und `TerminalStatusContent` sind dort schon erzeugt.

```mermaid
flowchart LR
    subgraph Schiff["BP_Ship"]
        M[🚢 ShipMovementComponent]
        D[🛸 DroneCameraComponent]
        L[❤️ ShipHealthComponent]
        WC[HelmScreen<br/>Widget Component]
    end
    WC --> T[🖥️ WBP_Terminal]
    T -- Left --> H[🪟 WBP_Helm]
    T -- Right --> S[🪟 WBP_Status · WBP_HelmNord]
    H -. liest .-> M & D & L
    S -. liest .-> L

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef core fill:#2563eb,stroke:#1e40af,color:#ffffff
    class M,D,L,WC,H,S s
    class T core
    classDef grp fill:#f8fafc,stroke:#cbd5e1,color:#0f172a
    class Schiff grp
```

Das Terminal braucht niemanden am Steuer. Es zeigt auch die richtigen Werte, wenn das Schiff per Konsole fährt.

## 1. Tag am Schiff

`BP_Ship` › *Class Defaults* › **Actor › Tags**: Eintrag `Ship`. Darüber findet das Terminal das Schiff.

## 2. Inhalte anlegen

*Content Browser* > *Add* > *User Interface* > *Widget Blueprint*, z. B. in `Content/Terminal/`.

| Widget | Elternklasse | Layout | Class Defaults |
|---|---|---|---|
| `WBP_Helm` | `TerminalHelmContent` | leer, zeichnet alles selbst | nichts ändern |
| `WBP_HelmNord` | `TerminalHelmContent` | leer | `Label` = `Helm N`, `bRoseHeadingUp` aus, *Helm › Parts* `bShowInfo` aus |
| `WBP_Status` | `TerminalStatusContent` | ein *Text* `StatusListText` (Größe 20, *Auto Wrap*) | – |

Wie der Steuerstand aussieht: [HELM](../../terminal_content/details/helm.md).

## 3. Terminal anlegen

1. Widget Blueprint **`WBP_Terminal`**, Elternklasse `TerminalWidget`, Layout **leer**.
2. Designer-Vorschau **Custom 1600 × 900**.
3. *Visibility* der Wurzel bzw. in den *Class Defaults* auf **Visible**, sonst kommen Klicks nicht an.
4. *Class Defaults*: `TargetActorTag` = `Ship`, unter **Windows**:

```text
Windows
 ├─ [0] Slot: Left    Contents: [WBP_Helm]                    SwitchKey: F1   Show Tabs: ✓
 └─ [1] Slot: Right   Contents: [WBP_Status], [WBP_HelmNord]  SwitchKey: F2   Show Tabs: ✓
```

*Source* bei jedem Inhalt leer lassen: dann liest er alle Komponenten des Schiffs. Mehr zu Fenstern: [Fenster](fenster.md).

> **Schneller:** In der App beim Preset *Terminal* legt **Terminal mit Standardinhalten** alle Inhalte auf einmal an, die **Fenster-Vorschau** zeigt, was unter `Windows` einzutragen ist. Siehe [Schnellstart in der App](app-schnellstart.md).

## 4. Erst auf dem Bildschirm testen

In `BP_CrewCharacter` an *BeginPlay*: *Create Widget* (`WBP_Terminal`, Owning Player = *Get Player Controller 0*) > *Add to Viewport*. Spielen. Ohne Mauszeiger wechselt `bcs.Terminal.Show Right next` den Inhalt. Danach *Add to Viewport* wieder lösen.

## 5. Bildschirm an der Konsole

1. Im `BP_Ship` eine **Widget Component** unter `Console`, Name `HelmScreen`, oben aufs Pult, leicht zur HELM-Kamera gekippt (*Rotation* Y = 30).
2. Einstellungen:

| Einstellung | Wert | Warum |
|---|---|---|
| *Widget Class* | `WBP_Terminal` | |
| *Space* | *World* | Bildschirm im Raum |
| *Draw Size* | **1600 × 900** | Pixel, passt zur Vorschau |
| *Draw at Desired Size* | aus | |
| *Scale* | **0,05** in X, Y, Z | 1600 px × 0,05 = 80 cm breit |
| *Blend Mode* | *Opaque* | scharf und günstig |
| *Tick When Offscreen* | an | sonst friert das Bild ein |

Faustregel: **Scale = Breite in cm ÷ Breite der Draw Size**.

3. Event Graph von `BP_Ship`, *BeginPlay*: `HelmScreen` > *Get User Widget Object* > *Cast To TerminalWidget* > **Set Terminal Actor** (*Self*). So zeigt jeder Bildschirm sein eigenes Schiff.
4. **Helligkeit:** an HELM sitzen, `bcs.Terminal.Brightness 0.3`, ausprobieren, Wert in `WBP_Terminal` eintragen. Siehe [Helligkeit](helligkeit.md).

### Optional

| Was | So |
|---|---|
| Klicken an HELM | linke **Alt**-Taste am Platz, siehe [Mauszeiger am Platz](../../terminal_station/details/mauszeiger.md) |
| F1 / F2 am Bildschirm im Raum | Level Blueprint: Taste > `HelmScreen` > *Cast To TerminalWidget* > **Handle Terminal Key** |
| Knopf für die Drohne | in `WBP_Helm` ein *Button*, *On Clicked* > **Toggle Drone** bzw. **Switch Drone Mode** |
| eigene Bilder | `WBP_Helm` › *Helm › Images*, siehe [Eigene Bilder](../../terminal_content/details/eigene-bilder.md) |

## 6. Testen

| Schritt | Erwartung |
|---|---|
| zur Brücke, auf den Bildschirm schauen | zwei Fenster mit Rahmen und Reitern, links HELM, rechts Status, Fahrt 0.0 kn |
| **E** an der Konsole | Kamera an HELM, Bildschirm schräg unter dir |
| **W** halten | orange Marke am Fahrhebel hoch, cyan Balken folgt, dann steigt die Fahrt |
| **D** antippen | Ruder-Marke nach S, Zeiger folgt, Kompass dreht, Rumpf im Querschnitt kippt |
| **A** bis mittschiffs, **R** | Ruder 0, Rumpf richtet sich auf |
| **V**, **Tab**, **V** | `DRONE` zeigt `Launching`, `Orbit`, `Free`, `Off` |
| **Alt**, Klick auf Reiter *Helm N* (oder F2) | rechts der Steuerstand mit Norden oben, gleiche Werte |
| `bcs.ShipHealth.Damage Mast 200` | Status rechts und Zeile `SYS` zeigen den Schaden |
| `bcs.ShipHealth.Kill Hull` | `SYS` zeigt `destroyed 1` in Rot |

> `SYS 0/0 online` ist richtig: die Schiffsklassen des Testprojekts haben keinen Wert `bOnline`.

## Wenn etwas nicht klappt

| Problem | Ursache und Abhilfe |
|---|---|
| leer, `bcs.Terminal.Windows` zeigt `NOT CREATED` | beim Inhalt keine Klasse eingetragen |
| Fenster fehlt, `NO PLACE` | *Slot* falsch, oder Layout von `WBP_Terminal` nicht leer. Layout leeren |
| alles auf 0, `bcs.Terminal.List` zeigt keinen Actor | Tag `Ship` fehlt oder *Set Terminal Actor* fehlt |
| `bcs.TerminalHelm.List` zeigt `heading 0, speed 0` | Schiffsbewegung nicht gefunden: hängt sie an `BP_Ship`? *Source* leer? |
| Krängung falsch herum | `bInvertHeel` unter *Helm › Erweitert* |
| überstrahlt | `Brightness` kleiner, siehe [Helligkeit](helligkeit.md) |
| nur Linien, keine Zahlen | `LabelFont` leer. In `WBP_Helm` `LabelFont` = `Roboto` |
| riesig oder unscharf | *Draw Size* 1600 × 900 mit *Scale* 0,05 |
| friert ein beim Wegschauen | *Tick When Offscreen* an |
| Reiter reagieren nicht | `WBP_Terminal` nicht *Visible*, oder Zeiger an HELM aus. `bcs.Terminal.Show` geht immer |
| `bcs.TerminalHelm.Drone` meldet `not possible` | keine Drohne am Schiff oder zu weit weg (`bcs.DroneCamera.List`) |

Wenn etwas anders aussieht: Ausgabe von `bcs.Terminal.Windows`, `bcs.Terminal.List`, `bcs.TerminalHelm.List` und `bcs.ShipMovement.List` schicken.
