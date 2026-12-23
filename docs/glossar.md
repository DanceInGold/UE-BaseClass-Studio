# Glossar

| Begriff | Bedeutung |
|---|---|
| **Anbieter** | Klasse, die über eine Daten-Struct Werte für andere Klassen ausgibt. |
| **App** | Die Desktop-Anwendung mit Oberfläche, Preset-Katalog und Generator. |
| **Asset Registry** | Unreal-Index aller Assets. Liefert Metadaten, ohne Assets zu laden. |
| **Ausgabe** | Wert eines Bausteins, der in die Daten-Struct kommt. |
| **Ausrichtungspunkt** | Actor, auf den sich ein Turmsystem ausrichtet, wenn ihn jemand von außen übergibt (z. B. das Terminal). Hat Vorrang vor der eigenen Zielsuche. |
| **Base** | Die generierte Klasse (`…Base`), die das Tool jederzeit überschreiben darf. |
| **Baustein** | Kleinste Einheit des Preset-Systems, in der Oberfläche „Funktion“ genannt. |
| **.bcsproj** | Projektdatei des Tools mit allen Klassen eines Arbeitsstands. |
| **Build-Testmatrix** | Automatischer Test, der viele Baustein-Kombinationen generiert und in Unreal kompiliert. |
| **Daten-Struct** | Generierte `USTRUCT` `F<Name>Data` mit allen Ausgaben einer Klasse. |
| **Eigene Klasse** | Die Unterklasse der Base, die dem Nutzer gehört und nie überschrieben wird. |
| **Grundtyp** | Unreal-Basisklasse: Actor, Actor Component, Scene Component, User Widget. |
| **Kachel** | Quadratischer Ausschnitt der Weltkarte. Jede Stufe halbiert die Kante, Stufe 0 ist die ganze Welt. |
| **Kartenpaket** | Datei `*.bcsmap` mit allen Kacheln, installiert über *Tools › Weltkarte installieren* oder gebaut mit `pnpm world:map`. |
| **Kontakt** | Actor, den ein Erfassungssystem in Reichweite erfasst hat. Erscheint im Terminal auf der Kontaktkarte. |
| **Leser** | Klasse, die per „Werte lesen von …“ Daten eines Anbieters oder vorhandener C++-Klassen nutzt. |
| **Live Coding** | Unreal-Funktion zum Neukompilieren im laufenden Editor. Reicht nicht für neue reflektierte Typen. |
| **Mock-Plugin** | Node-Server, der das Plugin-Protokoll mit Beispieldaten nachspielt. |
| **Plan** | Liste der Aktionen, die das Plugin ausführen würde. Muss bestätigt werden. |
| **Plugin** | Unreal-Editor-Plugin `BaseClassStudio`, Gegenstück zur App. |
| **Preset** | Thematische Zusammenstellung von Bausteinen mit Standardauswahl, z. B. Erfassungssystem. |
| **Schnappschuss** | Stand der Workspace-Analyse als Daten, den die App nutzt. |
| **Slot** | Stelle in der generierten Klasse, an die ein Baustein Code liefert (Properties, BeginPlay, Tick …). |
| **Spawner** | Preset, das Actors erscheinen lässt, z. B. Schiffe in einer Zone, und sie wieder entfernt. |
| **Schiffs-KI** | Preset, das ein Schiff von selbst fährt: Patrouille, Annähern, Abstand halten, Flucht. |
| **Subobject Data Subsystem** | Unreal-Editor-API zum Lesen und Ändern des Component-Baums eines Blueprints. |
| **Systembasis** | Bausteine, die jedes Schiffssystem haben kann: Zustand, Energiebedarf, Schaden. |
| **Terminal** | Bedienpult-Widget aus Modulen (Lage, Kontaktkarte, Übergabe an das Turmsystem, Live-Status), das Werte per Name aus den Komponenten seines Actors liest. |
| **UBT** | UnrealBuildTool, baut C++-Module. |
| **Workspace-Analyse** | Untersuchung des Unreal-Projekts durch das Plugin. |
| **Weltsystem** | Preset für die ganze Erde als Spielwelt: Koordinaten, Küsten, Umlauf bei 180°, Zonen. |
| **World Partition** | Unreal-System für große Welten, bei dem Actors in eigenen Dateien liegen. |
| **Zone** | Gebiet auf der Weltkarte, das freundlich, neutral oder feindlich ist und beim Hineinfahren ein Event auslöst. |
