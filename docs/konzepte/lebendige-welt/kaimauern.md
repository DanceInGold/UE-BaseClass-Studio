# Kaimauern

[Übersicht](README.md) · gehört zu: [Orte und Häfen](orte-und-haefen.md) · verwandt: [Gebäude-Studio](gebaeude-studio.md), [Zonen mit Typ](../../presets/world/details/zonen-mit-typ.md#bauen)

> **Die Idee:** In einer Zone der Weltkarte steht am Ufer eine Mauer statt Strand oder Steilküste, wie in Hamburg. Sie besteht aus Modulen, die du selbst bauen kannst.

![Die eingebaute Kaimauer im Gebäude-Studio](bilder/kaimauer.jpg)

> Das Gelände ist an echten Küsten der Karte nachgerechnet, der Bausatz in App und Blender geprüft. In Unreal an der Elbphilharmonie geprüft: Figuren stehen bis an die Kante sicher, Schiffe stoppen an der Mauer.

## So läuft es

```mermaid
flowchart LR
    ZONE[Zone in der App:<br/>Bauen › Kaimauer] --> WELT[Weltsystem:<br/>kein Strand, tiefes Wasser,<br/>flacher Boden]
    ZONE --> LINIE[Uferlinie<br/>in der Zone]
    KIT[Bausatz aus dem<br/>Gebäude-Studio] --> MAUER
    LINIE --> MAUER[Mauer, Ecken, Pflaster,<br/>Poller]
    WELT --> SPIEL[Kai im Spiel]
    MAUER --> SPIEL

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class ZONE,KIT e
    class WELT,LINIE,MAUER s
    class SPIEL a
```

## Eine Kaimauer ins Spiel bringen

| | Schritt | Was zu tun ist |
|---|---|---|
| 1 | Zone zeichnen | In der Weltkarte der App über das Ufer, Land **und** Wasser |
| 2 | *Bauen* › *Kaimauer* | Speichern, dann `bcs.WorldSystem.Zone reload` oder Play neu starten |
| 3 | Hinfahren | Die Mauer steht 3 km um das Schiff (`QuayRange`) |

Ohne eigenen Bausatz stehen die eingebauten Teile: Backstein, Granitkante und Poller.

## Module

| Modul | Nötig | Steht |
|---|---|---|
| `QuayWall` Kaimauer | ja | am Ufer, eins neben dem anderen. Nullpunkt vorn auf der Oberkante, Vorderseite nach +X, reicht nach unten weit unter Wasser |
| `QuayWallB` Kaimauer, zweite Art | nein | an etwa jeder fünften Stelle, zum Beispiel mit Leiter |
| `QuayCorner` Mauerecke | nein | wo das Ufer um mehr als 25° abknickt |
| `QuayDeck` Kaifläche | nein | hinter der Mauer, 16 m tief. Land, das schmaler als 60 m ist, wird ganz gepflastert. Reicht von der Kante nach −X, so tief wie das Modul breit ist |
| `QuayTop` Kaiausstattung | nein | auf der Kante über jedem dritten Modul, zum Beispiel ein Poller |

| Einstellung | Wirkung |
|---|---|
| *Baut* › *Kaimauer* | macht aus einem Bausatz in Blender eine Mauer statt eines Hauses |
| *Modul breit* | 8 m im eingebauten Bausatz. Zwischen zwei Ecken werden die Module etwas gestreckt, bis es passt |
| *Kante über Wasser* | 3,2 m. So hoch liegt auch der Boden dahinter |
| *Nur in diesen Zonen* | Name der Zone aus der Weltkarte, leer: überall |

## Boden und Enden

| | So ist es |
|---|---|
| **Boden** | Unter dem Pflaster liegen unsichtbare Klötze. Sie tragen Figuren bis an die Kante, Schiffe stoßen dagegen. Das Tag `BcsGround` sagt dem Weltsystem, dass hier niemand auf einem Schiff steht |
| **Ende am Zonenrand** | Die Mauer läuft dort so weit ins Land zurück, wie das Pflaster tief ist |
| **Ufer verlässt die Zone kurz** | Bis 40 m geht die Mauer durch |

**Dock am selben Ufer:** Ein [Dock mit Kran](../../presets/world/details/zonen-mit-typ.md#dock-mit-kran) baut keine zweite Mauer vor deine. Es nutzt sie und legt nur Pflaster und Ausstattung dahinter.

**Hafen am selben Ufer:** Hafenorte und die Zonenart *Hafenstadt* stellen Kräne, Container und Hallen auf deine Mauer, statt einen Kai davor zu setzen. Endet deine Mauer weiter weg, hört ihr eigener Kai dort auf.

**Eigene Mauer:** im [Gebäude-Studio](gebaeude-studio.md) die Kaimauer öffnen, *Eigenen Bausatz daraus machen*, dann *In Blender bearbeiten*. Von da an wie bei [Häusern](gebaeude-studio.md#einen-bausatz-bearbeiten).

## Von selbst in Städten

Häfen in echten Städten bekommen ihre Kaimauer **ohne Zone**. Auf den geraden Kanten stehen danach Häfen mit Kränen, nach denselben Regeln wie in einer [Hafenstadt](../../presets/world/details/zonen-mit-typ.md#hafenstadt).

```mermaid
flowchart LR
    U[Ufer der Karte] --> S{Stadt in<br/>Reichweite?}
    S -- ja --> B{Hafen: rechte Winkel,<br/>Becken, sehr lange Kante?}
    B -- ja --> G[im Umkreis von 600 m<br/>jedes gerade Ufer<br/>und jede Mole]
    G --> H{Land dahinter<br/>unter 10 m?}
    H -- ja --> Z{freie Stelle ohne<br/>Kaimauer, Dock, Mole?}
    Z -- ja --> K[Kaimauer] --> P[Häfen, wo Platz<br/>für Schiffe ist]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class U e
    class S,B,H,Z s
    class G,K,P a
```

| | So ist es |
|---|---|
| **Städte** | 6.278 Orte am Wasser ab 5.000 Einwohnern. Je nach Größe zählt das Ufer bis 1,5 bis 20 km um die Mitte |
| **Hafen erkannt** | gerade Kanten, die sich im rechten Winkel treffen, ein Becken, oder 1 km schnurgerades Ufer |
| **Gerades Ufer daneben** | bis 600 m um den Hafen: ab 35 m Länge mit einer Ecke am Ende, ab 150 m auch ohne, wenn es an eine andere Mauer anschließt |
| **Molen und schmale Becken** | ebenso, auch gebogen: bis 80 m Land oder 100 m Wasser, von beiden Seiten |
| **Lücken** | bis 150 m zwischen zwei Mauern werden geschlossen, zum Beispiel runde Molenköpfe |
| **Kein Kai** | Strand, Deich, Dünen, Buhnen und alles außerhalb von Städten |
| **Kleine Molen an der Hafeneinfahrt** | die Mauer geht um sie herum, bis 25 m Breite und 250 m Länge |
| **Deine Zonen gehen vor** | In *Kaimauer*, *Dock*, *Mole* und *Eigene Gebäude* wird nichts gefunden. In *Hafenstadt* und *Ort* kommt nur die Mauer dazu, die Häfen setzt die Zone |
| **Stadt fehlt in der Ortsliste** | sie wird mit Häusern gebaut, zum Beispiel Cuxhaven |
| **Häfen** | je 2,4 km Feld höchstens zwei, nur an Mauern, die auf der Karte 250 m gerade sind |
| **Ausschalten** | *Kaimauern in Städten erkennen* (`bFindQuays`) am `BcsLivingWorldActor`, aus Blueprints `SetFindQuays` |

Die Karte kennt nur die Form des Ufers, nicht das Material. Ein gerader Strand oder Deich gleich neben einem Hafen kann darum auch zur Kaimauer werden.

## Testen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Zones` | Bausatz, Zahl der Teile und Kacheln, oder warum nichts steht |
| `bcs.LivingWorld.Zones rebuild` | baut alles aus Zonen neu |
| `bcs.LivingWorld.FindQuays` | von selbst gefundene Kaimauern: Stadt, Länge, Entfernung, Lage und Häfen |
| `bcs.LivingWorld.FindQuays <0\|1\|rebuild>` | aus, an, neu suchen |
| `bcs.Towns.Kits` | alle Bausätze neu einlesen, auch Kaimauern |
| `bcs.WorldSystem.QuayZone <Id> [Meter]` | nur das Gelände, ohne die Mauer. `0` beendet es |

## Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| *generate its class again* im Log | Weltsystem mit dem neuen Stand neu erzeugen und übersetzen |
| Strand ist weg, aber keine Mauer da | Lebendige Welt im Projekt ist noch alt, `pnpm living-world` bringt die neuen Modelle |
| Mauer endet mitten am Ufer | dort endet die Zone. Den Rand etwas weiter ziehen |
| Hafen einer Stadt wird nicht erkannt | `bcs.LivingWorld.FindQuays`. Das Weltsystem braucht Version 11, sonst neu erzeugen. Ist das Ufer dort zu rund, hilft eine Zone *Kaimauer* |
| Kaimauer, wo keine hingehört | eine Zone *Bauen* › *Eigene Gebäude* darüberlegen, dort bleibt das Ufer der Karte |
| Figur fällt durch das Pflaster | Plugin *BCS Living World* im Projekt ist noch alt, neu einspielen und übersetzen |

**Im Code:** `QuayLayout.h`, `DockLayout.h` (Kräne, Container, Hallen), `LivingQuays.cpp`, `BcsQuayGround.h`, für gefundene Mauern `QuayFinder.h`, `LivingFoundQuays.cpp` und `Resources/coast-towns.json`, im Weltsystem `SetQuayZone` und `SetQuayPlaces` (`ws_zones`), `SetQuayArea` und `GetCoastLines` (`ws_coast`). Modelle: `scripts/living-world/quays.mjs`.
