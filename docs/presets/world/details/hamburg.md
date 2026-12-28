# 🌍 Weltsystem · Hamburg und Elbe

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Revier mit der Elbe von der Mündung bis Hamburg, dazu Hafenbecken, Kanäle, Fleete und Alster.

```mermaid
flowchart LR
    N[🌊 Nordsee<br/>Cuxhaven] --> B[Brunsbüttel] --> W[Wedel] --> L[⚓ Landungsbrücken]
    L --> S[Speicherstadt]
    L --> E[Norderelbe<br/>Elbbrücken]
    W --> K[Köhlbrand] --> H[Harburg]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class L self
    class N,B,W,S,E,K,H s
```

## Installieren

**Tools › Weltkarte installieren**, dort *Hamburg und Elbe* ankreuzen, am besten mit **Feine Höhen**. Sind die Küstendaten schon geladen, dauert es etwa 10 Sekunden.

## Prüfen

| Befehl | Erwartung |
|---|---|
| `bcs.WorldSystem.Goto 53.87 8.95` | Elbmündung bei Cuxhaven, breites Wasser nach Osten |
| `bcs.WorldSystem.Goto 53.835 9.33` | bei Brunsbüttel geht das Wasser ohne Kante weiter |
| `bcs.WorldSystem.Goto 53.5437 9.955` | vor den Landungsbrücken, Kaimauern auf beiden Seiten |
| `bcs.WorldSystem.Goto 53.535 9.905` | Waltershofer Hafen |
| `bcs.WorldSystem.Goto 53.4755 9.9845` | Süderelbe bei Harburg |

Auf der [Testkarte](testkarte.md) gibt es dafür den Punkt *Hamburg*.

## Wie viel Platz hat ein Schiff?

Engste Stelle auf dem Weg von See, bei 10 m Tiefgang. Außerhalb von Unreal aus den Kollisionsblöcken des Spiels berechnet, in Metern der Spielwelt.

| Ziel | Breite des Wassers |
|---|---|
| Wedel | 1430 m |
| Landungsbrücken | 530 m |
| Köhlbrand | 460 m |
| Elbbrücken | 390 m |
| Harburg | 160 m |
| Fleete der Speicherstadt | 40 m |

Die Karte ist in Hamburg um das 1,7-Fache gedehnt, wie überall auf dieser Breite. Ein Becken von 100 m ist im Spiel also 168 m breit.

## Grenzen

- Brücken, Schleusen und Schwimmdocks fehlen noch. Häuser baut die [lebendige Welt](../../../konzepte/lebendige-welt/echte-haeuser.md). Auch hinter Schleusen ist das Wasser gleich hoch.
- Die Alster liegt für sich, vom Hafen führt kein Weg dorthin.
- Nebenflüsse vor Hamburg fehlen, ebenso der Nord-Ostsee-Kanal.
- Weiter als 10,13° Ost geht die Elbe nicht, dort endet sie am Ufer.
- Ebbe, Flut und Strömung gibt es nicht. Der Grund fällt an jedem Ufer nach derselben Regel ab, echte Wassertiefen fehlen.
