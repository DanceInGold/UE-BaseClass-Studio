# 🌍 Weltsystem · Umlauf bei 180°

← [Weltsystem](../README.md) · [Alle Presets](../../README.md)

Baustein `ws_wrap`. Die Welt ist eine Ebene, deren Ost- und Westrand zusammengehören. Fährt das Schiff 50 km (`WrapMargin`) über 180° hinaus, versetzt das Weltsystem alles Bewegliche **im selben Bild** um eine Weltbreite.

```mermaid
flowchart LR
    A["Schiff 50 km<br/>hinter 180°"] --> B["alle beweglichen Actors<br/>und Kameras − W"]
    B --> C["IBcsWorldShift:<br/>gemerkte Orte − W"]
    C --> D["Küste, Karte und Ozean<br/>rechnen neu, gleiche Kacheln"]
    D --> E["OnWorldWrapped"]

    classDef s fill:#eff6ff,stroke:#3b82f6,color:#1e3a8a
    class A,B,C,D,E s
```

## Was passiert mit …

| | |
|---|---|
| Schiff, andere Schiffe, Projektile, Flugzeuge | wandern mit, Geschwindigkeit bleibt |
| Ozean und Himmel | holt der Baustein *Ozean und Himmel mitnehmen* im selben Bild nach und baut das Wasser dort neu |
| Küste und Packeis | stehen auf beiden Seiten gleich, werden schon vor der Naht aus den richtigen Kacheln gebaut |
| Kontakten auf der Karte, Peilung, Entfernung | immer kürzester Weg, die Naht fällt nicht auf |
| Actors mit *Mobility: Static* und mit Tag `BcsWorldFixed` | bleiben stehen |
| handgebauten Orten aus World Partition | gibt es nur an ihrer Stelle. **100 km beiderseits von 180° freihalten** |

Bewegliche Objekte jenseits der Naht holt das Weltsystem jede Sekunde auf die Seite des Schiffs. Deshalb siehst du sie auch, bevor du selbst hinüberfährst.

## Eigene Klassen anschließen

Merkt sich deine Klasse Orte in der Welt (Ziel, Startpunkt), erfüllt sie `IBcsWorldShift`:

```cpp
class AMyActor : public AActor, public IBcsWorldShift
{
	virtual void OnBcsWorldShifted(const FVector& Offset) override { Home += Offset; }
};
```

In Blueprints reicht das Event `OnWorldWrapped` am Weltsystem. Spawnst du über die Naht hinweg, bringt `GetNearestLocation` den Ort auf die Seite des Schiffs.

## Grenzen

| Grenze | Folge |
|---|---|
| Wellen hängen an der Weltposition | am Versatz springt ihre Phase einmal, das Schiff kann kurz nicken |
| Flugzeug mit Zielflughafen auf der anderen Seite | der Flughafen steht fest, der Flug nimmt den Weg durch die Ebene statt über die Naht |
| Mercator | nach Norden und Süden wird das Land größer als in echt, bei 60° doppelt so groß |
