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

## Testen

| Befehl | Zeigt |
|---|---|
| `bcs.LivingWorld.Zones` | Bausatz, Zahl der Teile und Kacheln, oder warum nichts steht |
| `bcs.LivingWorld.Zones rebuild` | baut alles aus Zonen neu |
| `bcs.Towns.Kits` | alle Bausätze neu einlesen, auch Kaimauern |
| `bcs.WorldSystem.QuayZone <Id> [Meter]` | nur das Gelände, ohne die Mauer. `0` beendet es |

## Wenn etwas nicht klappt

| Problem | Lösung |
|---|---|
| *generate its class again* im Log | Weltsystem mit dem neuen Stand neu erzeugen und übersetzen |
| Strand ist weg, aber keine Mauer da | Lebendige Welt im Projekt ist noch alt, `pnpm living-world` bringt die neuen Modelle |
| Mauer endet mitten am Ufer | dort endet die Zone. Den Rand etwas weiter ziehen |
| Figur fällt durch das Pflaster | Plugin *BCS Living World* im Projekt ist noch alt, neu einspielen und übersetzen |

**Im Code:** `QuayLayout.h`, `DockLayout.h` (Kräne, Container, Hallen), `LivingQuays.cpp`, `BcsQuayGround.h`, im Weltsystem `SetQuayZone` (`ws_zones`), `SetQuayArea` und `GetCoastLines` (`ws_coast`). Modelle: `scripts/living-world/quays.mjs`.
