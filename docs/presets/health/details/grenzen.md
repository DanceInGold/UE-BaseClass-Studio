# ❤️ Lebenspunkte · Grenzen

← [Lebenspunkte und Schaden](../README.md)

Generator, Snapshots und die Syntaxprüfung gegen die Unreal-Stubs laufen in CI. Folgendes lässt sich erst in einem echten Unreal 5.8 prüfen:

| Thema | Was gilt |
|---|---|
| Dropdown und Knopf im Blueprint-Editor | lesen die Komponenten aus dem Construction Script bzw. vom platzierten Besitzer. Bleibt das Dropdown leer, Namen eintippen |
| Mobility | Mesh-Tausch und Abfallen gehen nur mit beweglichen Komponenten. Zonen-Meshes werden beim Start *Movable*, am besten stehen sie schon im Blueprint so. Unter einem statischen Mesh warnt Unreal |
| Ersatz-Kollision und Physik | simuliert das sichtbare Mesh Physik (z. B. Rumpf als Root), bleibt dessen Kollision. Dann die vereinfachte Kollision im Static-Mesh-Asset einstellen |
| nur Static Meshes | Skeletal Meshes und Instanced Static Meshes noch nicht |
| abgefallene Teile | kommen bei Reparatur nicht zurück, ausgeblendete schon |
| Replikation | `OnZoneDamaged` nur auf dem Server. Stufen, Zerstörung und Tod auch auf Clients |
