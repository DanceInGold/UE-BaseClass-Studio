# Bugwelle

[Übersicht](README.md) · zurück: [Schiff im Wasser](schiff-im-wasser.md) · weiter: [Orte und Häfen](orte-und-haefen.md)

> **Die Idee:** Ein dünnes Wasserband steigt am Bug hoch, kippt über und läuft als Schaumkamm nach hinten. Schlägt der Bug in eine Welle, spritzt es auf der Seite, die trifft.

![Bugwelle in voller Fahrt, darunter ein harter Einschlag und die Außenseite in einer Kurve](bilder/bugwelle.jpg)

> Das Bild kommt aus einem Testaufbau mit den Shadern des Plugins. Schiff, Meer und Licht sind darin vereinfacht.

```mermaid
flowchart LR
    TEMPO[Tempo, Kurve] --> HOCH[Höhe und Ort<br/>des Kamms]
    RUMPF[Gemessener Rumpf] --> HOCH
    MEER[Wellen am Bug] --> TREFFER[Einschlag<br/>links und rechts]
    SCHIFF[Bug hebt<br/>und senkt sich] --> TREFFER
    HOCH --> BAND[Wasserband]
    TREFFER -->|für einen Moment höher| BAND
    HOCH --> GISCHT[Gischt]
    TREFFER --> GISCHT
    WIND[Wind] --> GISCHT
    TREFFER -->|SetBowPush| WASSER[Schiff im Wasser]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class TEMPO,RUMPF,MEER,SCHIFF,WIND e
    class HOCH,TREFFER s
    class BAND,GISCHT,WASSER a
```

## Warum kein FluidNinja

| Weg | Aussehen am Bug | Kosten |
|---|---|---|
| FluidNinja LIVE | Rechnet nur in der Fläche. Wasser, das am Rumpf hochsteigt und überkippt, kann es nicht | Simulation in jedem Bild |
| Echte 3D-Flüssigkeit | Am genauesten | Für ein fahrendes Schiff im Spiel zu teuer |
| **Wasserband** | Steigt, kippt über, reißt auf | Ein Modell mit 12.800 Dreiecken, ein Zeichenaufruf |

Auf einer RTX 4070 Ti in 2560 × 1440 kostet die Bugwelle 0,2 bis 0,4 ms auf der Grafikkarte, je nach Abstand. Der Prozessor braucht 0,03 ms.

## Das Wasserband

Je Seite liegt ein Streifen am Rumpf. Seine Form macht die Grafikkarte in jedem Bild neu, aus dem gemessenen Rumpf und denselben Wellen wie beim Meer.

| Tempo | Höhe des Kamms | Abstand zum Steven |
|---|---|---|
| 15 kn | 0,8 m | 2,2 m |
| 25 kn | 1,7 m | 4,8 m |
| ab 35 kn | 2,8 m | 7,9 m |

Beispiel: 9,4 m Tiefgang, 10° je Seite des Bugs. Die Formel stammt aus Messungen an Schiffsrümpfen (Noblesse, Delhommeau und andere). Der Tiefgang ist aus der Breite geschätzt.

- **Obergrenze:** In echter Größe verdeckt die Welle bei schnellen Schiffen den Bug. Deshalb ist sie bei 35 kn so groß wie eine echte bei 25 kn und wächst danach nicht mehr.
- **In der Kurve:** Auf der Außenseite wird die Welle flacher, geht aber bis zu 2,8-mal so weit nach außen und schäumt stärker. Innen bleibt sie klein.
- **Im Seegang:** Taucht der Bug ein, steigt die Welle. Hebt er sich ganz heraus, ist sie weg.

## Einschlag

```mermaid
flowchart LR
    A[Bug ist über<br/>dem Wasser] --> B{Taucht ein:<br/>schneller als<br/>die Schwelle?}
    B -->|nein| C[Nichts]
    B -->|ja| D{Pause dieser<br/>Seite vorbei?}
    D -->|nein| C
    D -->|ja| E[Einschlag 0 bis 1]
    E --> F[Band schwillt an,<br/>prallt ab, fliegt<br/>nach außen]
    E --> G[Gischt: leicht,<br/>mittel oder hart]
    E --> H[OnBowImpact]

    classDef e fill:#f1f5f9,stroke:#64748b,color:#0f172a
    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef a fill:#dcfce7,stroke:#16a34a,color:#14532d
    class A,C e
    class B,D,E s
    class F,G,H a
```

| Phase | Was passiert |
|---|---|
| Anschwellen | In etwa einer halben Sekunde steigt die Welle weich an, danach läuft sie in 2 bis 3 s aus |
| Abprallen | Sie läuft am gemessenen Rumpf hoch, höchstens bis 62 % der Höhe des Decks |
| Nach außen | Von dort fliegt sie im Bogen neben dem Schiff ins Meer, das Deck bleibt frei |

Die Höhe des Decks kommt aus der Vermessung des Rumpfs bis 11,75 m über dem Wasser. Bei senkrechten Bordwänden zählt der Tiefgang.

Links und rechts zählen einzeln, ein rollendes Schiff schlägt also mal auf der einen und mal auf der anderen Seite ein. In voller Fahrt ist ein Einschlag doppelt so stark wie im Stand.

## Gischt

Jeder Effekt ist ein Blueprint-Actor. Eingebaut ist `BcsBowSpray`, darauf lassen sich eigene Blueprints aufbauen, oder man trägt einen ganz anderen Actor ein.

| Kategorie *BowWave › Effects* | Wann |
|---|---|
| `SprayEffect` | In Fahrt, hängt am Bug |
| `ImpactEffectLight` | Einschlag unter 0,34 |
| `ImpactEffectMedium` | Einschlag unter 0,67 |
| `ImpactEffectHard` | alles darüber |

Laufzeit und Nachlaufzeit stehen in den Werten unten und gelten auch, wenn die Bugwelle schon ausgeschaltet ist. Hat ein eigener Blueprint ein Event `OnEffectStop`, läuft es beim Ausklingen.

## Einstellen

Ein eigenes System: die Komponente **BowWave** am `BcsLivingWorldActor`. Sie braucht ein gemessenes Schiff und das gezeichnete Meer.

<!-- Werte bowWave: geschrieben von pnpm living-world:settings -->

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Höhe der Bugwelle**<br/>`BowHeight` | 1 (0 bis 2) | Wie hoch das Wasser am Bug steigt. Bei 1 so hoch wie in Wirklichkeit, je nach Tempo, Tiefgang und Form des Bugs. | Wie hoch die Gischt fliegt | Wellen hinter dem Schiff (Schiff im Wasser)<br/>Wie dein Schiff schwimmt, die Bugwelle ist nur zu sehen |
| **Schaum der Bugwelle**<br/>`BowFoam` | 1 (0 bis 1) | Wie weiß die Bugwelle hinter dem Kamm wird. Bei 0 bleibt sie klares Wasser. | Neuer Schaum am Rumpf, so viel „Schaum am Rumpf“ erlaubt | Höhe der Bugwelle<br/>Schaumspur hinter dem Heck (Schiff im Wasser) |
| **Gischt**<br/>`SprayAmount` | 1 (0 bis 2) | Wie viele Tropfen am Bug fliegen, über 1 fliegen sie höher. Der Wind trägt sie mit. | Gischt in Fahrt und beim Einschlag | Höhe der Bugwelle<br/>Schaum |
| **Einschläge**<br/>`ImpactStrength` | 1 (0 bis 2) | Wie stark Wasser und Schaum hochgehen, wenn der Bug in eine Welle taucht. Links und rechts getrennt. | Bugwelle, Schaum und Gischt für einen Moment | Wie oft der Bug einschlägt<br/>Wie dein Schiff schwimmt |

**Feinheiten**

| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |
|---|---|---|---|---|
| **Schwelle für Einschläge**<br/>`ImpactThreshold` | 1,2 m/s (0,2 bis 8) | So schnell müssen Bug und Wasser aufeinandertreffen, damit es ein Einschlag ist. 3 m/s darüber ist er am stärksten. | Wie oft der Bug einschlägt<br/>Wie stark ein Einschlag ist | Bugwelle in ruhiger Fahrt |
| **Pause nach einem Einschlag**<br/>`ImpactCooldown` | 1,5 s (0 bis 10) | So lange schlägt dieselbe Seite danach nicht noch einmal ein. | Wie oft der Bug einschlägt | Stärke eines Einschlags<br/>Die andere Seite |
| **Laufzeit der Gischt**<br/>`SprayLifeSpan` | 0 s (0 bis 60) | So lange läuft die Gischt in Fahrt, danach klingt sie aus und beginnt neu. 0 heißt, solange das Schiff fährt. | Der Blueprint unter „Gischt in Fahrt“ | Gischt beim Einschlag |
| **Nachlaufzeit der Gischt**<br/>`SprayLingerTime` | 2 s (0 bis 20) | So lange klingt die Gischt aus, wenn das Schiff langsam wird. Gilt auch, wenn die Bugwelle schon ausgeschaltet ist. | Der Blueprint unter „Gischt in Fahrt“ | Gischt beim Einschlag |
| **Laufzeit beim Einschlag**<br/>`ImpactLifeSpan` | 3 s (0,1 bis 20) | So lange läuft der Effekt eines Einschlags. | Die drei Blueprints für leichte, mittlere und harte Einschläge | Gischt in Fahrt<br/>Wie lange die Bugwelle danach höher ist |
| **Nachlaufzeit beim Einschlag**<br/>`ImpactLingerTime` | 1,5 s (0 bis 20) | So lange klingt der Effekt danach aus, auch wenn die Bugwelle schon ausgeschaltet ist. | Die drei Blueprints für leichte, mittlere und harte Einschläge | Gischt in Fahrt |

**Wann ein Wert nichts oder weniger bewirkt**

| Wert | Grund |
|---|---|
| Höhe der Bugwelle | Das Schiff ist zu langsam für eine Bugwelle. |
| Schaum der Bugwelle | Das Schiff ist zu langsam für eine Bugwelle. |
| Einschläge | Bei so ruhigem Meer schlägt der Bug nicht ein. Zum Testen: bcs.BowWave.Impact. |
| Schwelle für Einschläge | Bei so ruhigem Meer schlägt der Bug nicht ein. Zum Testen: bcs.BowWave.Impact. |
| Pause nach einem Einschlag | Bei so ruhigem Meer schlägt der Bug nicht ein. Zum Testen: bcs.BowWave.Impact. |

<!-- Ende Werte bowWave -->

## Verbinden mit anderen Systemen

| Funktion | Wofür |
|---|---|
| `OnBowImpact` | Event bei jedem Einschlag: Stärke links und rechts, Ort, Tempo. Für Klang oder eine wackelnde Kamera |
| `TriggerImpact(Left, Right)` | Löst einen Einschlag von außen aus |
| `GetLastImpact()` | Der letzte Einschlag, auch für eigene Gischt-Blueprints |
| `GetBowWaveHeight()` | Höhe des Kamms in m |
| `LogBowWave()` | Zustand, Werte und Effekte ins Log |

An [Schiff im Wasser](schiff-im-wasser.md#verbinden-mit-anderen-systemen) gibt die Bugwelle zusätzliches Wasser und neuen Schaum weiter, unter dem Namen `BowWave`.

## Selbst ansehen

Jeder Befehl nimmt als letztes einen `[ActorFilter]`.

| Befehl | Zeigt |
|---|---|
| `bcs.BowWave.Enable <0\|1>` | Nur die Bugwelle aus oder an |
| `bcs.BowWave.Speed <Knoten>` | Bugwelle wie bei diesem Tempo, auch im Stand. Ohne Zahl endet es |
| `bcs.BowWave.Impact [links] [rechts]` | Einschlag jetzt, je 0 bis 1. Eine Zahl gilt für beide Seiten |
| `bcs.BowWave.Height <0-2>` | Höhe |
| `bcs.BowWave.Foam <0-1>` | Schaum |
| `bcs.BowWave.Spray <0-2> [Laufzeit] [Nachlaufzeit]` | Gischt in Fahrt |
| `bcs.BowWave.Limits <0-2> [m/s] [s]` | Stärke, Schwelle und Pause der Einschläge |
| `bcs.BowWave.Turn <-1..1>` | Bugwelle wie in einer Kurve, 1 ist hart nach rechts. Ohne Zahl endet es |
| `bcs.BowWave.List` | Zustand, Werte und Hinweise ins Log |
| `bcs.BowWave.Debug 1` | Zahlen auf dem Bildschirm, ein Stab je Seite so hoch wie der Kamm, nach einem Einschlag rot |

| Problem | Grund |
|---|---|
| Keine Bugwelle | `bcs.BowWave.List`: Der Rumpf ist noch nicht gemessen, das Meer ist aus, oder das Schiff ist zu langsam |
| Kein Einschlag | Die Wellen sind zu niedrig oder die Schwelle ist zu hoch. Die Werte zeigt `bcs.BowWave.Debug 1` |
| Gischt fehlt | `SprayAmount` steht auf 0, oder unter *Effects* ist nichts eingetragen |

**Im Code:** `BcsLivingBowWave`, `BcsBowSpray`, Rechnung in `LivingBow.h`, Shader `bow.hlsl`, `bow_wpo.hlsl`, `bow_wave.hlsl`, `bow_dither.hlsl`, `bow_spray_wpo.hlsl`, `bow_spray.hlsl`. Texte und Grenzen der Werte: `Resources/settings/bow-wave.json`, danach `pnpm living-world:settings`.
