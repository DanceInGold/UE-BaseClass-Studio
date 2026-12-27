# Presets

Ein **Preset** ist eine Vorlage für eine Unreal-Klasse. In der App wählst du es aus, schaltest Bausteine an oder aus und schreibst die Klasse ins Projekt. Alle Werte stellst du danach im **Details-Panel** des Blueprints ein.

Klassen kennen sich nicht direkt. Sie lesen Werte **per Name** aus der `Data`-Struct der anderen Klasse. Darum kann man jede Klasse weglassen oder durch eine eigene ersetzen.

## Landkarte

```mermaid
flowchart LR
    subgraph S["🚢 Schiff und Steuerung"]
        direction TB
        crew[🧍 Spielfigur] -- E --> station[🪑 Terminal-Platz] -- Tasten --> ship[🚢 Schiffsbewegung]
        drone[🛸 Drohnenkamera]
    end
    subgraph Y["⚙️ Systeme"]
        direction TB
        det[📡 Erfassungssystem] -- Kontakte --> tur[🗼 Turmsystem]
        cd[💥 Schaden bei Berührung] --> hp[❤️ Lebenspunkte] -- bDead --> sink[🌊 Sinken]
        nav[🧭 Navigation] -. Kurs .-> drv[🚀 Antrieb]
        pow[⚡ Energie]
        fx[✨ Effekt-Komponente]
    end
    subgraph B["🖥️ Bedienung"]
        direction TB
        term[🖥️ Terminal] === cont[🪟 Terminal-Inhalt]
        disp[📟 Anzeige]
    end
    subgraph L["✈️ Flugverkehr"]
        direction TB
        apt[🛬 Flughafen] -- Landebahnen --> air[✈️ Flugzeug]
    end

    subgraph W["🌍 Welt"]
        direction TB
        wo[🌍 Weltsystem] -- "Zonen, freies Wasser" --> spa[🎯 Spawner] -- erzeugt --> sai[🧠 Schiffs-KI]
        mm[⚓ Hauptmenü und Speichern]
    end

    S -- "Kurs, Fahrt, Drohne" --> B
    W -- "Küsten, Ozean, Zonen, Gegner" --> S
    W -- Seekarte --> B
    S -- "Schiff, Platz, Fahrt" --> mm
    hp -- Zonen --> mm
    Y -- "Kontakte, Zustand, Kamerabild" --> B
    B -- "Auswahl, Ziel" --> Y
    B -- "Tower: Flüge" --> L
    air -- "Phase, Landebahn" --> fx

    classDef grp fill:#f8fafc,stroke:#cbd5e1,color:#0f172a
    classDef pre fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class S,Y,B,L,W grp
    class crew,station,ship,drone,det,tur,hp,cd,sink,pow,fx,nav,drv,term,cont,disp,apt,air,wo,spa,sai,mm pre
```

Klassen am selben Actor finden sich selbst. Wer genau was von wem liest: [Verbindungen](_gemeinsam/verbindungen.md).

## Alle Presets

**Multiplayer:** 🟢 ja · 🟡 eingeschränkt · 🔴 nein · ⚪ lokal ([was das heißt](_gemeinsam/multiplayer.md))

### 🚢 Schiff und Steuerung

| | Preset | Was es macht | Grundtyp | MP |
|---|---|---|---|:-:|
| 🚢 | [**Schiffsbewegung**](ship_movement/README.md) | Fährt und lenkt ein Schiff mit Maschine, Ruder und Krängung, mit Wasserphysik oder ohne | Actor Component | 🟡 |
| 🪑 | [**Terminal-Platz**](terminal_station/README.md) | Sitzplatz an einer Konsole: E drücken, Kamera fährt hin, Tasten gehen ans Schiff, Alt holt den Mauszeiger, das Mausrad zoomt, F steuert Kamera oder Turm mit der Maus | Scene Component | 🔴 |
| 📷 | [**Kamera**](camera/README.md) | Einfache Kamera als Komponente für jeden Actor, erscheint in der Kamerasicht jedes Terminals, mit Zoomstärken und Maussteuerung | Scene Component | ⚪ |
| 🛸 | [**Drohnenkamera**](drone_camera/README.md) | Kamera steigt vom Schiff auf, umkreist es mit Zoom oder fliegt frei in einem Bereich | Scene Component | ⚪ |
| 🧍 | [**Spielfigur**](crew_character/README.md) | Ego-Figur, die ruhig auf einem fahrenden Deck läuft und Plätze benutzt | Character | 🟡 |

### ⚙️ Systeme

| | Preset | Was es macht | Grundtyp | MP |
|---|---|---|---|:-:|
| 📡 | [**Erfassungssystem**](detection/README.md) | Findet Actors in Reichweite, sortiert nach Entfernung, hält eine Auswahl | Scene Component | 🟢 |
| 🗼 | [**Turmsystem**](turret/README.md) | Richtet bewegliche Teile auf ein erfasstes Ziel aus, löst aus, mit Reichweite, Munition, Hitze, Sperrzonen, Projektil mit Trefferchance | Scene Component | 🟡 |
| ❤️ | [**Lebenspunkte und Schaden**](health/README.md) | Trefferzonen pro Mesh mit Panzerung, Schadensstufen und Zerstörung | Actor Component | 🟢 |
| 💥 | [**Schaden bei Berührung**](contact_damage/README.md) | Berührt der Actor ein Schiff, verliert es Panzerung und Lebenspunkte. Tags legen fest, wen es trifft | Actor Component | 🟢 |
| 🌊 | [**Sinken**](sinking/README.md) | Schiff geht nach zerstörter kritischer Zone unter: kentern, über Bug oder Heck, auf der Seite, aufrecht. Dauer einstellbar | Actor Component | 🟡 |
| ⚡ | [**Energie**](power/README.md) | Energiekern mit Leistung, Last und Überlast-Abschaltung | Actor Component | 🟢 |
| 🧭 | [**Navigation**](nav/README.md) | Wegpunkte, Kurs, Autopilot-Schalter, Kollisionswarnung. Bewegt selbst nichts | Actor Component | 🟢 |
| 🚀 | [**Antrieb**](drive/README.md) | Einfacher Schub mit Treibstoff und Boost für Fahrzeuge ohne Wasserphysik | Actor Component | 🟡 |
| ✨ | [**Effekt-Komponente**](effect/README.md) | Spielt Effekte an Sockets und bewegt Klappen, ausgelöst von Werten anderer Presets oder Landebahnen, in Gruppen | Scene Component | 🟡 |

### 🖥️ Bedienung (Widgets)

| | Preset | Was es macht | Grundtyp | MP |
|---|---|---|---|:-:|
| 🖥️ | [**Terminal**](terminal/README.md) | Bildschirm mit festen Fenstern, deren Inhalt per Reiter oder Taste wechselt. Hält die gemeinsame Auswahl | User Widget | 🟡 |
| 🪟 | [**Terminal-Inhalt**](terminal_content/README.md) | Ein Inhalt pro Klasse: Kontaktkarte, Lageanzeige, Live-Status, HELM, Kamerasicht, Steuerung mit der Maus, Werteliste, Anzeigen, Aufgaben, Tower oder Flugzeugliste | User Widget | 🟡 |
| 📟 | [**Anzeige**](display/README.md) | Widget-Basis, die Werte einer anderen Klasse in Textfelder schreibt | User Widget | ⚪ |

### 🌍 Welt

| | Preset | Was es macht | Grundtyp | MP |
|---|---|---|---|:-:|
| 🌍 | [**Weltsystem**](world/README.md) | Die ganze Erde in einem Level: echte Küsten, einmal herum ohne Ladebildschirm, Zonen für Freund und Feind, Karte für die [Seekarte](terminal_content/details/seekarte.md) | Actor | 🟡 |
| 🎯 | [**Spawner für Actors**](spawner/README.md) | Lässt Schiffe erscheinen, z. B. beim Betreten einer Zone: welche, wie viele, wie weit weg. Nie an Land oder am Strand, räumt selbst auf | Actor | 🟡 |
| 🧠 | [**KI für Schiffe**](ship_ai/README.md) | Fährt Gegner von selbst: patrouillieren, näher kommen, Abstand halten, fliehen je nach Lebenspunkten. Verhalten pro Klasse, läuft nicht auf Grund | Actor Component | 🟡 |
| ⚓ | [**Hauptmenü und Speichern**](main_menu/README.md) | Hauptmenü mit dem eigenen Schiff auf See im Hintergrund, Kamerafahrt zurück ins Spiel. Speichert Schiff, Spielfigur, Schäden und Wetter, im Hafen liegt das Schiff am Pier | Actor | 🔴 |

### ✈️ Flugverkehr

| | Preset | Was es macht | Grundtyp | MP |
|---|---|---|---|:-:|
| 🛬 | [**Flughafen**](airport/README.md) | Erkennt die Flughäfen einer Basis per Namensmuster und liest die Landebahnen aus Sockets | Actor Component | 🟢 |
| ✈️ | [**Flugzeug**](aircraft/README.md) | Fliegt sichtbar von Bahn zu Bahn: Start, Steigflug, Reiseflug, Anflug, Landung. Stürzt nach kritischem Treffer ab. Auch Warenimport und -export | Actor | 🟡 |

Gestartet werden Flüge vom Terminal-Inhalt [Tower](terminal_content/details/tower.md), die [Flugzeugliste](terminal_content/details/flugzeugliste.md) zeigt alle aktiven mit Status. Einrichtung Schritt für Schritt: [Flugverkehr einrichten](../anleitungen/flugverkehr-einrichten.md).

### 📦 Sonstiges

| | Preset | Was es macht | Grundtyp | MP |
|---|---|---|---|:-:|
| 📦 | [**Leer**](none/README.md) | Keine Themen-Funktionen, nur Systembasis und allgemeine Bausteine. Für eigene Objekte und Prototypen | Actor | 🟢 |

## Gemeinsam für alle

| Seite | Inhalt |
|---|---|
| 🛠️ [Einrichtung](_gemeinsam/einrichtung.md) | Vom Preset zur Klasse im Spiel: Ablauf, Module in der `.Build.cs`, Kurzname, Tasten |
| 🔗 [Verbindungen](_gemeinsam/verbindungen.md) | Wer liest was von wem und wo man es einstellt, Beispiel eines ganzen Schiffs |
| 🧩 [Bausteine](_gemeinsam/bausteine.md) | Systembasis und allgemeine Bausteine, die in fast jedes Preset passen |
| 🖱️ [Maussteuerung](_gemeinsam/maussteuerung.md) | Kamera, Turmsystem und andere Komponenten aus der Kamerasicht mit der Maus drehen, zoomen, auslösen |
| 🧭 [Socket-Achsen](_gemeinsam/socket-achsen.md) | Wie Sockets aus Blender gedreht ankommen und welche Achse vorn und oben ist, für Turmsystem und Kamera |
| ✨ [Effekte](_gemeinsam/effekte.md) | Jeder Effekt ist ein Blueprint-Actor: anlegen, Laufzeit und Nachlaufzeit, Umstieg |
| 🌐 [Multiplayer](_gemeinsam/multiplayer.md) | Was mit Replikation geht und was noch fehlt |
| 🧪 [Beispielprojekt ShipTest](_gemeinsam/beispielprojekt-shiptest.md) | Ein ganzes Schiff von Grund auf, Schritt für Schritt über alle beteiligten Presets |

## Für jede Klasse gleich

| Was | Wie |
|---|---|
| **An/Aus** (Components) | `bStartEnabled` im Editor, `bcs.<Kurzname>.Enable 0\|1\|toggle` in der Konsole |
| **Debug** | CVar `bcs.<Kurzname>.Debug 1` zeichnet im Viewport, `bcs.<Kurzname>.List` schreibt den Zustand ins Log, `Log…()` aus Blueprints. Nicht in Shipping-Builds |
| **Filter** | Fast jeder Befehl nimmt am Ende `[ActorFilter]`: nur Besitzer, deren Name den Text enthält |
| **Tasten** | Klassen mit Eingaben legen ihre Input Actions selbst an: Knopf *Create Input Assets* oder `bcs.<Kurzname>.CreateInput` |

Der **Kurzname** ist der Klassenname ohne `Component`, `Widget`, `Actor`, `Content`, `Character` oder `Pawn`: aus `ShipMovementComponent` wird `ShipMovement`.

## So ist diese Doku aufgebaut

```text
docs/presets/
 ├─ README.md                 diese Übersicht
 ├─ <preset-id>/
 │   ├─ README.md             das Preset auf einer Seite
 │   └─ details/              Vertiefung: Setup im Beispielprojekt, einzelne Funktionen
 ├─ _gemeinsam/               was für alle Presets gilt
 └─ _vorlage/                 Vorlage für ein neues Preset
```

Jedes neue Preset bekommt genau diese Struktur. Regeln und Vorlage: [Vorlage für neue Presets](_vorlage/README.md), Konvention in [CONTRIBUTING](../../CONTRIBUTING.md#doku-für-presets).
