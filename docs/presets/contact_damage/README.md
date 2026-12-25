# 💥 Schaden bei Berührung

> Komponente für jeden Actor: Berührt er einen anderen, verliert dieser Panzerung und Lebenspunkte. Tags legen fest, wen es trifft.

| Preset-ID | Grundtyp | Beispielname | Kurzname | Multiplayer | `.Build.cs` |
|---|---|---|---|:-:|---|
| `contact_damage` | Actor Component | `ContactDamageComponent` | `ContactDamage` | 🟢 | – |

🟢 Berührungen und Schaden rechnet nur der Server, die Lebenspunkte replizieren selbst.

## Was es macht

- **Basisschaden:** getrennt für Lebenspunkte und Panzerung.
- **Wen es trifft:** Actors mit einem der eingetragenen Tags, z. B. dein Schiff, gegnerische Schiffe oder beide.
- **Welche Zone:** bestimmen weiterhin die [Lebenspunkte](../health/README.md) des Getroffenen.
- **Startschiff verschont:** Das Schiff, von dem der Actor startet, nimmt nie Schaden. `Ship` und `Enemy` können beide in den Tags bleiben.
- **Nur erkennen:** Der Actor schiebt, bremst und stoppt niemanden, andere fahren durch ihn hindurch.
- **Wofür:** Minen, Hindernisse, Eisberge, Rammen, eigene Projektile.

## So funktioniert es

```mermaid
flowchart LR
    A([Berührung]) --> T{Tag erlaubt?}
    T -- nein --> X([nichts])
    T -- ja --> L[❤️ Lebenspunkte<br/>wählen die Zone]
    L --> P[Panzerung verliert<br/>BaseArmorDamage]
    P --> H[Rest vom<br/>BaseHealthDamage]
    H --> E[OnContactHit]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class T,L,P,H,E s
```

Eine Berührung zählt einmal, egal wie lange sie dauert (`RepeatInterval` 0). Wie Panzerung und Schaden zusammenspielen: [Schaden und Panzerung](details/schaden-und-panzerung.md).

## Kompatible Presets

```mermaid
flowchart LR
    me((💥 Schaden bei<br/>Berührung))
    me -- "getroffenes Teil, Basisschaden" --> hp[❤️ Lebenspunkte<br/>des Getroffenen]
    spa[🎯 Spawner] -. "erzeugt Minen, Gegner" .-> me
    me -. "bTouching, HitCount" .-> fx[✨ Effekt-Komponente]

    classDef self fill:#2563eb,stroke:#1e40af,color:#ffffff
    classDef partner fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    classDef optional fill:#f8fafc,stroke:#94a3b8,color:#475569,stroke-dasharray:4 3
    class me self
    class hp partner
    class spa,fx optional
```

| Preset | Verbindung | Einstellen |
|---|---|---|
| [❤️ Lebenspunkte](../health/README.md) | nimmt den Schaden an. **Ohne** Lebenspunkte am Getroffenen passiert nichts | Zonen am Getroffenen, `FallbackZone` und `bClosestZone` für Teile ohne Zone |
| [🎯 Spawner](../spawner/README.md) | erzeugt Actors mit dieser Komponente | `SpawnClasses` |
| [✨ Effekt-Komponente](../effect/README.md) | spielt etwas ab, solange die Berührung dauert | Auslöser *Value* auf `bTouching` |

## Bausteine

| Baustein | | Was er bringt |
|---|:-:|---|
| **Schaden bei Berührung** `cd_core` | ✓ | `HitActor`, `IgnoreActor`, `CanDamageActor`, `IsTouching`, Event `OnContactHit`, Ausgaben `bTouching`, `HitCount` |
| **Debug und Konsolenbefehle** `cd_debug` | ✓ | `LogContactDamage()`, Befehle unten, CVar `bcs.ContactDamage.Debug` |

✓ = in der Standardauswahl.

## Einstellungen

| Ich will … | Einstellung | Wo |
|---|---|---|
| Schaden an Lebenspunkten | `BaseHealthDamage` (50) | *Contact Damage* |
| Schaden an der Panzerung | `BaseArmorDamage` (50, 0 = an der Panzerung vorbei) | *Contact Damage* |
| festlegen, wen es trifft | `TargetTags` (`Ship`, `Enemy`), leer = jeder mit Lebenspunkten | *Contact Damage* |
| das eigene Startschiff verschonen | `bIgnoreLauncher` (an), [was als Startschiff zählt](details/einrichten.md#das-startschiff-wird-verschont) | *Contact Damage* |
| Schaden, solange die Berührung dauert | `RepeatInterval` (0 = einmal), z. B. 1 s | *Contact Damage › Touch* |
| später als neue Berührung zählen | `TouchEndDelay` (1 s ohne Kontakt) | *Contact Damage › Touch* |
| echte Kollision behalten | `bDetectOnly` aus (an) | App oder *Contact Damage › Touch* |
| einzelne Teile fest lassen, z. B. das Deck für die Crew | `SolidParts` (leer) | *Contact Damage › Touch* |
| nur bestimmte Teile, z. B. den Bug | `ContactParts` (leer = alle mit Kollision) | *Contact Damage › Touch* |

## Konsole und Debug

| Befehl | Wirkung |
|---|---|
| `bcs.ContactDamage.List [Filter]` | Schaden, Tags, Startschiff, Berührungen, Teile, die noch schieben können, und jeder Actor mit Lebenspunkten: trifft es ihn oder nicht |
| `bcs.ContactDamage.Hit [Filter]` | trifft den nächsten erlaubten Actor, ohne ihn zu berühren |
| `bcs.ContactDamage.Damage <Leben> <Panzerung> [Filter]` | Basisschaden im Spiel ändern |
| `bcs.ContactDamage.Enable <0\|1> [Filter]` | aus: Berührungen machen keinen Schaden |
| `bcs.ContactDamage.Debug 1` | Schaden und Tags am Actor (rot = berührt gerade), jeder Treffer im Log und an seiner Stelle |

Pro Instanz `bDrawDebug`, aus Blueprints `LogContactDamage()`. Alles nicht in Shipping-Builds.

## Mehr dazu

| Seite | Inhalt |
|---|---|
| [Einrichten und testen](details/einrichten.md) | Tags, Mine und Rammen als Beispiel, Prüfliste, Fehlersuche |
| [Schaden und Panzerung](details/schaden-und-panzerung.md) | Rechenbeispiele, was als Berührung zählt, was ohne Kollision noch geht |

<details>
<summary>💡 Ideen für später</summary>

- Schaden nach Tempo des Aufpralls
- eigener Schaden pro Tag
- Actor nach dem Treffer selbst entfernen

</details>
