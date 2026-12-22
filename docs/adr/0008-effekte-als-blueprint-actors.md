# 0008 Effekte als Blueprint-Actors

- **Status:** angenommen
- **Datum:** 2026-12-21

## Kontext

Das Turmsystem hatte pro Effekt eine Effektart mit eigenen Feldern und eigenem Code für Niagara, Volumen (VDB) und Actor, dazu die Abhängigkeit auf das Modul `Niagara`. Jede neue Effektart und jedes neue Preset mit Effekten hätte das wiederholt.

## Entscheidung

Jeder Effekt eines Presets ist ein Blueprint-Actor (`EffectActor`). Die Klasse bestimmt nur Zeitpunkt, Ort, Laufzeit (`EffectActorLifeSpan`), Nachlaufzeit (`EffectLingerTime`) und Verhalten am Träger. Gemeinsam dafür: Struct `FBcsEffect` und Namespace `BcsEffects`.

Bewegungen (Scharniere, Rückstoß), Hülsen und Sound-Felder sind davon nicht betroffen.

## Folgen

- **Eine Stelle für alles.** Niagara, Volumen, Licht und Sound lassen sich in einem Actor mischen.
- **Kein Modul `Niagara`.** Partikel werden über die Basisklasse `FXSystemComponent` der Engine per Name gestoppt.
- **Effekte überleben den Träger.** Die Laufzeit hängt am Effekt-Actor und an der Welt, nicht am Tick des Trägers.
- **Teurer pro Auslösen.** Ein Actor kostet mehr als eine Komponente. `MaxEffectActors` begrenzt, ein Pool ist nicht dabei.
- **Umstieg von Hand.** Ein Niagara-System oder Volumen aus alten Versionen muss einmal in einen Blueprint-Actor. Die alten Werte bleiben im Editor erhalten und stehen beim Start im Log.

## Alternativen

| Alternative | Für | Gegen |
|---|---|---|
| Effektart mit Feldern pro Technik (bisher) | keine Blueprints nötig, günstiger bei hoher Feuerrate | viele Felder, Code pro Technik, jedes Preset neu |
| Komponenten per Name aktivieren | nichts wird gespawnt | überlappt nicht, verschwindet mit dem Träger |
