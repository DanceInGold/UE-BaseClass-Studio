# ⚓ Hauptmenü · Einrichten und testen

← [Hauptmenü und Speichern](../README.md) · [Alle Presets](../../README.md)

**Voraussetzung:** ein Level mit Schiff ([Schiffsbewegung](../../ship_movement/README.md)) und [Spielfigur](../../crew_character/README.md), die auf dem Deck startet.

## 1. Klassen erzeugen

| Schritt | Wo |
|---|---|
| Klasse mit Preset **Hauptmenü und Speichern** anlegen, Name `MainMenuActor` | App |
| **Alle Klassen schreiben**, auch Schiffsbewegung und Lebenspunkte. Erst deren neuer Stand speichert mit | App |
| `UMG`, `Slate`, `SlateCore`, `InputCore`, `EnhancedInput` und `AssetRegistry` in die `.Build.cs`, soweit sie noch fehlen | IDE |
| Für Wetter und Kai das Plugin *Lebendige Welt* [neu installieren](../../../konzepte/lebendige-welt.md) | Terminal |
| Bauen, Editor öffnen | IDE |

## 2. Ins Level setzen

1. Blueprint `BP_MainMenu` mit Elternklasse `MainMenuActor` anlegen und irgendwo ins Level ziehen. Der Platz ist egal.
2. *Menu › Texts* › `TitleText`: Name deines Spiels.

Schiff, Spielfigur, Wetter und Weltsystem findet das Menü selbst.

## 3. Prüfliste

| Schritt | Erwartung |
|---|---|
| Spielen | kurz schwarz, dann das Schiff von schräg vorn in Fahrt, links das Menü |
| *Spielen* | Kamera fliegt in etwa 4 s in die Spielfigur, danach gehen die Tasten wieder |
| ein Stück gehen, Taste `P` | nur die Perspektive wechselt |
| *Weiterspielen* | zurück an genau die Stelle, auch wenn das Schiff inzwischen weiter ist |
| `bcs.LivingWorld.Weather Storm`, warten, `P`, *Speichern und beenden* | Spiel endet |
| wieder Spielen | Sturm, gleiche Uhrzeit, Schiff am alten Ort, Knopf heißt *Weiterspielen* |
| in einen Hafen fahren, unter 6 kn, *Speichern und beenden*, wieder starten | Schiff steht am Kai |
| *Neues Spiel*, zweimal klicken | Level beginnt von vorn |

## Tasten

| Taste | Im Spiel | Im Menü |
|---|---|---|
| `P` oder `Esc` | Menü öffnen | zurück ins Spiel, nicht im Startmenü |
| Pfeile, `W`/`S`, Steuerkreuz | – | Zeile wählen |
| `Enter`, Leertaste, Gamepad unten | – | auslösen |

`Esc` beendet im Editor den Test. Dort `P` benutzen.

## Eigenes Widget

`MenuWidgetClass` ersetzt das fertige Menü, Mauszeiger und Eingabe schaltet die Klasse weiter selbst um. Im Widget den Actor mit **Get Actor Of Class** holen und an die Knöpfe hängen:

| Knopf | Funktion |
|---|---|
| Spielen, Weiterspielen | `PlayGame` |
| Speichern | `SaveGameNow`, gibt zurück, ob es geklappt hat |
| Neues Spiel | `StartNewGame`. Fragt nicht nach |
| Beenden | `QuitToDesktop` |

`IsStartMenu` und `HasSavedGame` sagen, welche Knöpfe passen.

## Wenn etwas nicht klappt

`bcs.MainMenu.List` nennt fast immer den Grund.

| Meldung oder Problem | Ursache und Abhilfe |
|---|---|
| *ship NOT FOUND* | `MenuShip` am Actor im Level setzen oder dem Schiff eine Schiffsbewegung geben |
| Bugwelle fehlt am Anfang | die lebendige Welt misst zuerst den Rumpf, das dauert 10 bis 20 s |
| Schiff steht im Menü | *ship movement NOT FOUND*, das Schiff liegt an einem Liegeplatz, oder Land liegt voraus |
| lange schwarz | die Karte lädt noch, spätestens nach `LongestLoadTime` geht es weiter |
| Schiff zu klein oder am Bildrand | ein Mesh im Schiff ist viel größer als der Rumpf. `BcsMenuView` setzen |
| Kamera im Wasser oder im Rumpf | `ViewHeight` und `ViewDistance` erhöhen oder `BcsMenuView` setzen |
| *keys NOT READY* | `EnhancedInput` fehlt oder Assets fehlen: `bcs.MainMenu.CreateInput` |
| Taste `P` ist schon belegt | Taste im Asset `IMC_MainMenu_Menu` ändern |
| Speichern ist nicht möglich | Schiff oder Spielfigur zerstört, oder es ist noch das Startmenü. Log nennt den Grund |
| *was saved but is not in the level* | die Klasse gibt es nicht mehr oder sie erschien später als 3 s nach dem Start |
