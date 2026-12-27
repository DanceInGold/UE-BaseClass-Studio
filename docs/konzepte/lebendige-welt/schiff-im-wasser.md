# Schiff im Wasser

[Übersicht](README.md) · zurück: [Meer](meer.md) · weiter: [Bugwelle](bugwelle.md)

> **Die Idee:** Alles beginnt mit der gemessenen Form des Rumpfs. Aus ihr entstehen die Wellen und, getrennt davon, zwei Arten von Schaum.

![Rumpf, Wellenfeld, FluidNinja und Schaum von oben](bilder/schiff-von-oben.svg)

```mermaid
flowchart LR
    SCHIFF[Schiff] --> RUMPF[1 Rumpf<br/>Form am Wasser]
    SCHIFF --> NINJA[3 FluidNinja<br/>Strömung, Druck]
    RUMPF --> WELLEN[2 Bug- und<br/>Heckwellen]
    RUMPF --> SCHAUM[4 Schaum<br/>am Rumpf und Spur]
    WELLEN -->|hohe Bugwelle bricht| SCHAUM
    NINJA -->|kleine Wirbel| SCHAUM
    WELLEN --> MEER[Meer im Bild]
    NINJA -->|Unruhe, zieht<br/>kleine Wellen mit| MEER
    SCHAUM --> MEER
    NINJA -->|schiebt zur Seite| NEBEL[Nebelschwaden]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    classDef n fill:#fef3c7,stroke:#d97706,color:#78350f
    class SCHIFF e
    class RUMPF,WELLEN,SCHAUM s
    class MEER,NEBEL a
    class NINJA n
```

## 1. Rumpf

![Wie die Form des Rumpfs gemessen wird](bilder/rumpf.svg)

Eine Collision braucht das Schiff dafür nicht. Die Kamera sieht nur, was man auch sieht, versteckte Teile zählen nicht.

```mermaid
flowchart LR
    W[Warten, bis das<br/>Schiff ruhig schwimmt] --> F[Foto<br/>von unten]
    F -->|Rumpf zu sehen| T[Form liegt als<br/>Textur bereit]
    F -->|nichts zu sehen| C[Ersatz: Strahlen<br/>auf die Collision]
    C --> T
    C -->|keine Collision| G[Notlösung: nur<br/>aus der Größe]
    G --> T

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class W e
    class F,C,G s
    class T a
```

Gewartet wird eine Sekunde Ruhe, höchstens 30 s. Neu gemessen wird bei einem anderen Schiff, anderer Größe oder 1,9 m mehr oder weniger Tiefgang.

## 2. Bug- und Heckwellen

Ein Feld aus Zellen fährt mit dem Schiff mit, jede Zelle kennt ihre Wasserhöhe. Alles nach dem ersten Schritt ergibt sich von selbst, auch die Kurven und das V.

| Schritt | Was passiert |
|---|---|
| Verdrängen | Am Bug drückt der Rumpf das Wasser hoch. Zum Heck hin lässt er es nach und nach zurück, an der Heckkante fehlt nur noch ein Zehntel |
| Ausbreiten | Jede Zelle gibt ihre Höhe an die Nachbarn weiter, bis zu 45-mal pro Sekunde |
| Brechen | In der Kurve türmt der Rumpf mehr Wasser auf. Was höher steht als bei gerader Fahrt, bricht und fällt zusammen |
| Abklingen | Wellen verlieren langsam Kraft und laufen am Rand des Felds aus |
| Spur | Hinter den Schrauben bleibt das Wasser glatt und voller Blasen |

| Tempo | Höhe am Bug | Tiefste Stelle |
|---|---|---|
| 15 kn | 0,75 m | 0,2 m unter dem Spiegel |
| 30 kn | 1,7 m, in einer engen Kurve ebenso | 0,4 m, in einer engen Kurve rund 1 m |
| breite Schiffe | höchstens 2 m | |
| schmale Boote | höchstens ⅛ der Breite | |

Hoch und tief lassen sich einzeln einstellen, auch im Testfenster (F10): `WakeStrength` für alles über dem Wasserspiegel, `WakeDepth` für alles darunter.

Das Feld ist gut viermal so lang wie das Schiff, mindestens 220 und höchstens 700 m, mit 512 bis 1536 Zellen je Seite ([Qualitätsstufen](technik.md#qualitätsstufen)). Es rückt in ganzen Zellen weiter, darum bleiben die Wellen im Wasser stehen und kleben nicht am Schiff.

## 3. FluidNinja LIVE

FluidNinja rechnet Strömung, keine Wellen. Es liest die Form des Schiffs selbst aus den Distance Fields seiner sichtbaren Teile.

| Es liefert | Daraus wird |
|---|---|
| Strömung | Kleine Wellen und Nebelschwaden werden mitgezogen, ihre Wirbel verziehen die Fäden im Schaum |
| Dichte | Nebelschwaden weichen dem Schiff aus |
| Druck | Das Wasser am Rumpf wird unruhig |

| Eigenschaft | Wert |
|---|---|
| Größe | 3,5-mal die Länge des Schiffs, mindestens 60 und höchstens 400 m (`SimulationSize`) |
| Zellen je Seite | 768, 1024 oder 2048 nach Qualität, bei 0 ist es aus (`SimulationResolution`) |
| Anstoß durch den Rumpf | -0,01 bei 15 kn und 60 Bildern pro Sekunde, bei mehr Tempo schwächer (`VeloFromBrushMotion`). Stärker angestoßen läuft die Strömung schräg zum Schiff |
| Meldungen im Log | Weit weg von der Kartenmitte warnt Niagara in jedem Bild (`TraceMeshPosDouble`). Solange FluidNinja läuft, kommen von `LogNiagara` nur noch Fehler durch |
| Ohne FluidNinja | Wellen und Schaum bleiben, nur Strömung und Unruhe fehlen |

## 4. Schaum

Zwei Systeme, die nichts voneinander wissen. Jedes malt seinen Schaum in ein eigenes Bild, und das Meer zeigt an jeder Stelle den stärkeren.

![Zwei Systeme für den Schaum: am Rumpf und hinter dem Heck](bilder/schaum.svg)

| | Rumpfschaum | Spur |
|---|---|---|
| Wo er entsteht | neben dem Rumpf, zum Heck hin breiter | direkt hinter dem Heck |
| Wie lange er bleibt | etwa 10 s | 80 s bei ruhigem Meer (`TrailTime`), im Sturm etwa ein Drittel kürzer |
| Größe des Bilds | 2,5-mal die Länge des Schiffs, 60 bis 600 m | 8-mal die Länge des Schiffs, 200 bis 1400 m |
| Stärke | `ShipFoam` | `TrailFoam` |
| Im Stand | kein neuer | kein neuer |

Beide Systeme rechnen in jedem Bild dieselben vier Schritte (`foam.hlsl`).

```mermaid
flowchart LR
    A[Bild von<br/>eben] --> B[Nachrücken in<br/>ganzen Zellen]
    B --> C[Ränder laufen<br/>nach außen]
    C --> D[Alter Schaum<br/>wird weniger,<br/>Löcher gehen auf]
    X[Wellen, Wind,<br/>Regen] --> D
    D --> E[Neuer Schaum<br/>am Rumpf]
    R[Gemessener Rumpf,<br/>Tempo] --> E
    E --> M[Meer]
    E -.->|nächstes Bild| A

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class A,R,X e
    class B,C,D,E s
    class M a
```

- **Links wie rechts:** Neuer Schaum hängt nur vom Abstand zum Rumpf ab, nicht von einer Strömung.
- **Nach einer Kurve:** Was im Wasser liegt, bleibt dort liegen. Neuer Schaum folgt sofort dem neuen Kurs.

### Das Meer zerreißt den Schaum

Manche Stellen im Wasser verlieren ihren Schaum schnell, andere behalten ihn lange. So bekommt die Spur Löcher, je älter sie wird, und zerfällt in Flecken und Fäden.

| Meer | Löcher | Form | Dauer der Spur |
|---|---|---|---|
| ruhig | erst im alten Teil | am Ende einzelne Fäden | 80 s |
| windig | ab der Mitte | fleckig, aber zusammenhängend | dazwischen |
| Sturm | kurz hinter dem Heck | Flecken und Fäden, leicht in Windrichtung gezogen, auf den Wellenkämmen dichter | etwa 55 s |

Wie rau das Meer ist, rechnet `BcsLiving::Tearing` aus Wellenhöhe, Wind und Regen, von 0 bis 1. `FoamTearing` macht es schwächer oder stärker.

### Im Meer dazu

Im Meer kommen zwei Dinge dazu, die kein Gedächtnis brauchen: ein Rand am Rumpf und Schaum auf hohen Bugwellen.

| Dazu im Meer | Wert |
|---|---|
| Rand am Rumpf | 15 bis 45 cm im Stand, je nach Wind, bis 1,7 m in Fahrt |
| Bugwelle bricht | ab 42 cm Höhe, voll ab 1,2 m |
| Aussehen | Fäden aus einer Schaumtextur. Dünner Schaum reißt auf, statt zu verblassen |
| Kein Kachelmuster | Zwei Bilder derselben Textur wechseln sich ab, eins davon gedreht |
| Im Schiff | nie Schaum |

## Einstellen

Ein eigenes System: die Komponente **ShipWater** am `BcsLivingWorldActor`. *System › Eingeschaltet* schaltet nur Wellen, Schaum und Strömung des Schiffs. Der Rumpf bleibt auch dann aus dem Meer ausgeschnitten, sonst stünde Wasser im Schiff.

| Wo | Was man sieht |
|---|---|
| App, links *Lebendige Welt*, oben *Schiff im Wasser* | Fahrendes Schiff mit vier Geschwindigkeiten, je drei Bilder zum Vergleichen, Höhe des Wassers am Rumpf in Metern |
| Unreal, Details der Komponente | Deutsche Namen, beim Überfahren steht *Ändert sich mit* und *Bleibt gleich* |
| Spiel, **F10** | Dieselben Regler, darunter gelb, warum ein Wert gerade nicht wirkt |

**Schiffswellen** bei 20 Knoten:

![Drei Bilder: Schiffswellen 0,4, 1 und 2](bilder/schiff-wellen.jpg)

**Schaum am Rumpf:**

![Drei Bilder: Schaum am Rumpf 0,1, 0,7 und 1,5](bilder/schiff-rumpfschaum.jpg)

**Schaumspur:**

![Drei Bilder: Schaumspur 0,4, 1 und 2](bilder/schiff-spur-staerke.jpg)

**Dauer der Spur:**

![Drei Bilder: Dauer der Spur 20, 80 und 200 Sekunden](bilder/schiff-spur-dauer.jpg)

<details>
<summary>Bilder zu den Feinheiten</summary>

**Wellentäler:**

![Drei Bilder: Wellentäler 0, 1 und 2,5](bilder/schiff-wellentaeler.jpg)

**Meer zerreißt den Schaum** bei Regen auf offener See:

![Drei Bilder: Meer zerreißt den Schaum 0, 1 und 2](bilder/schiff-schaum-zerreissen.jpg)

</details>

> Die Bilder zeigt die Vorschau der App. Schiffswellen und Alter des Schaums sind gerechnet wie im Plugin, Licht und Schaummuster sind einfacher als in Unreal.

<!-- Werte shipWater: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Schiffswellen**<br/>`WakeStrength` | 1 (0 bis 3) | Wie hoch sich das Wasser am Bug und in den Wellen hinter dem Schiff aufrichtet. Mehr Fahrt macht sie zusätzlich höher. | Hohe Bugwellen brechen und werden weiß | Wellen vom Wind (Meer)<br/>Wie dein Schiff schwimmt, die Wellen sind nur zu sehen |
| **Schaum am Rumpf**<br/>`ShipFoam` | 0,1 (0 bis 2) | Weißes Wasser, das der Bug zur Seite wirft. Es liegt neben dem Rumpf und ist nach etwa 10 Sekunden weg. | Der weiße Rand direkt am Rumpf | Schaumspur hinter dem Heck<br/>Schaumkronen auf den Wellen (Meer) |
| **Schaumspur**<br/>`TrailFoam` | 2 (0 bis 2) | Das weiße Band, das die Schrauben hinter dem Heck lassen. | Nur wie dicht die Spur ist | Wie lang sie ist (Dauer der Spur)<br/>Schaum am Rumpf |
| **Dauer der Spur**<br/>`TrailTime` | 80 s (5 bis 300) | So lange ist die Spur bei ruhigem Meer zu sehen. Je schneller das Schiff, desto länger wird sie dadurch. | Länge der Spur | Wie dicht sie am Heck ist<br/>Schaum am Rumpf |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Wellentäler**<br/>`WakeDepth` | 1 (0 bis 3) | Wie tief das Wasser neben dem Rumpf, hinter dem Heck und zwischen den Schiffswellen absinkt. Bei 0 sinkt es nie unter seinen Spiegel. | Nur die Täler der Schiffswellen | Höhe der Kämme (Schiffswellen)<br/>Wellen vom Wind (Meer) |
| **Meer zerreißt den Schaum**<br/>`FoamTearing` | 1 (0 bis 2) | Wie stark Wellen, Wind und Regen Löcher in den Schaum reißen. 0 heißt immer wie bei ruhigem Meer. | Löcher und Fäden in Spur und Rumpfschaum<br/>Bei rauer See ist die Spur kürzer | Wie viel neuer Schaum entsteht<br/>Die Wellen selbst |
| **Strömung mit FluidNinja**<br/>`bUseFluidNinja` | an | Benutzt FluidNinja LIVE, wenn es im Projekt liegt. Das Wasser am Rumpf wird unruhig, und Nebel weicht dem Schiff aus. | Kleine Wellen und Wirbel nah am Schiff<br/>Nebelschwaden auf dem Wasser<br/>Kostet Zeit auf der Grafikkarte | Schiffswellen und Schaum, die laufen auch ohne<br/>Dichter Regen von FluidNinja (Wetter) |
| **Stärke der Strömung**<br/>`SimulationStrength` | 1 (0 bis 3) | Wie deutlich die Strömung von FluidNinja am Wasser zu sehen ist. | Unruhe am Rumpf<br/>Wie weit Nebel zur Seite geschoben wird | Schiffswellen und Schaum |
| **Größe der Strömung**<br/>`SimulationSize` | 0 m (0 bis 1000) | Kantenlänge des Wassers, das FluidNinja rechnet. 0 heißt passend zum Schiff. Gilt ab dem nächsten Start der Simulation. | Größer reicht weiter, wird aber gröber | Schiffswellen und Schaum |
| **Feinheit der Strömung**<br/>`SimulationResolution` | 0 (0 bis 4096) | Zellen je Kante. 0 heißt nach der Qualitätsstufe, 768 bis 2048. Gilt ab dem nächsten Start der Simulation. | Mehr ist feiner und kostet mehr Zeit auf der Grafikkarte | Schiffswellen und Schaum |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Schiffswellen | Das Schiff ist zu langsam, um Wellen zu machen. |
| Schaum am Rumpf | Neuer Schaum entsteht erst in Fahrt. |
| Schaumspur | Neuer Schaum entsteht erst in Fahrt. |
| Dauer der Spur | Wirkt nicht, solange „Schaumspur“ auf 0 steht. |
| Wellentäler | Das Schiff ist zu langsam, um Wellen zu machen. |
| Meer zerreißt den Schaum | Bei so ruhigem Meer gibt es nichts, was den Schaum zerreißt. |
| Strömung mit FluidNinja | Läuft gerade nicht: FluidNinja LIVE fehlt im Projekt, die Qualität ist niedrig oder es ist kein Schiff da. |
| Stärke der Strömung | Wirkt nicht, weil FluidNinja gerade nicht läuft. |
| Größe der Strömung | Wirkt nicht, weil FluidNinja gerade nicht läuft. |
| Feinheit der Strömung | Wirkt nicht, weil FluidNinja gerade nicht läuft. |

<!-- Ende Werte shipWater -->

## Verbinden mit anderen Systemen

```mermaid
flowchart LR
    SCHIFF[Schiff] -->|Ort, Tempo| WASSER[Schiff im Wasser]
    MEER[Meer] -->|Wellen, Wind| WASSER
    WETTER[Wetter] -->|Regen| WASSER
    BUG[Bugwelle, eigene<br/>Blueprints] -->|SetBowPush| WASSER
    WASSER -->|GetHull| BUG
    WASSER -->|GetShipSpeed,<br/>GetBowPush| ANDERE[Klang, Gischt,<br/>eigene Klassen]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class SCHIFF,MEER,WETTER,BUG e
    class WASSER s
    class ANDERE a
```

| Funktion | Wofür |
|---|---|
| `SetBowPush(Source, Push)` | Zusätzliches Wasser am Bug, links und rechts getrennt: Höhe 0 bis 300 cm, Schaum 0 bis 1 |
| `ClearBowPush(Source)` | Zusatz wieder wegnehmen |
| `GetBowPush()` | Was gerade insgesamt dazukommt |
| `GetShipSpeed()` | Tempo des Schiffs über dem Wasser in m/s |
| `GetHull()` (C++) | Gemessene Form des Rumpfs, Bug, Heck und Wasserlinie |
| `GetShipView()` am Actor (C++) | Schiff, Ort, Geschwindigkeit, halbe Länge und Breite |
| `LogHull()`, `LogSystem()` | Rumpf oder Zustand, Werte und Hinweise ins Log |

**Mehrere Quellen:** Je Seite zählt der größte Wert. Zusätzlicher Schaum ist nur so stark zu sehen, wie `ShipFoam` es erlaubt, beim Standard 0,1 also kaum.

Wasserband, Gischt und Einschläge am Bug sind ein eigenes System: [Bugwelle](bugwelle.md).

## Selbst ansehen

Jeder Befehl nimmt als letztes einen `[ActorFilter]`.

| Befehl | Zeigt |
|---|---|
| `bcs.ShipWater.Enable <0\|1>` | Nur Wellen, Schaum und Strömung des Schiffs aus oder an |
| `bcs.ShipWater.Waves <0-3> [0-3]` | Schiffswellen, dazu wie tief das Wasser absinkt. Eine Zahl setzt beides |
| `bcs.ShipWater.Foam <0-2>` | Schaum am Rumpf. Weitere Zahlen ändern das Aussehen von allem Schaum am Schiff: Breite am Rumpf und Größe des Musters in cm, Stärke, Dichte, Kontrast, Strömung |
| `bcs.ShipWater.Trail <0-2> [Sekunden] [0-2]` | Schaumspur, wie lange sie zu sehen ist und wie stark das Meer sie zerreißt |
| `bcs.ShipWater.Simulation <0-3>` | Was FluidNinja beiträgt, 0 = aus |
| `bcs.ShipWater.Bow <0-300> <0-300> [0-1] [0-1]` | Probiert zusätzliches Wasser am Bug aus: links, rechts, dazu Schaum. Ohne Zahlen endet es |
| `bcs.ShipWater.Hull` | Zeichnet die gemessene Wasserlinie 15 Sekunden lang ein und schreibt die Breiten ins Log |
| `bcs.ShipWater.List` | Zustand, Werte und Hinweise ins Log |
| `bcs.ShipWater.Debug 1` | Tempo, Rumpf und Hinweise auf dem Bildschirm, Rahmen um den Rumpf |

`Foam` und `Trail` schreiben ins Log, wie viel Schaum links und rechts liegt und wie weit die Spur seitlich abweicht.

**Im Code:** `BcsLivingShipWater`, `LivingHull.cpp`, `LivingWake.cpp`, `LivingFoam.cpp`, `LivingNinja.cpp`, Shader `hull.hlsl`, `wake.hlsl`, `foam.hlsl`, `ocean.hlsl`. Texte und Grenzen der Werte: `Resources/settings/ship-water.json`, danach `pnpm living-world:settings`.
