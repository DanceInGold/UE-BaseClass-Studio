# 0001 Editor-Plugin plus separate App

- **Status:** angenommen
- **Datum:** 2026-12-08

## Kontext

Das Tool muss Blueprints, Components, Tags und Level im Projekt kennen und Blueprints verändern. `.uasset`-Dateien sind binär und ändern ihr Format zwischen Engine-Versionen. Zuverlässig lesen und schreiben kann sie nur der Editor selbst.

Gleichzeitig soll die Oberfläche unabhängig vom Editor entwickelt und getestet werden können, und der Build-Ablauf (Editor schließen, bauen, neu öffnen) braucht einen Prozess, der den Editor überlebt.

## Entscheidung

Zwei Teile:

- **Unreal-Editor-Plugin** für alles, was Unreal-Interna braucht: Workspace-Analyse, Dateien schreiben, Components anhängen, Elternklassen setzen.
- **Separate Desktop-App** für Oberfläche, Preset-Katalog und Generator. Sie spricht über WebSocket mit JSON-RPC auf `127.0.0.1` mit dem Plugin und steuert den Build.

## Alternativen

| Alternative | Warum nicht |
|---|---|
| Nur Plugin mit Slate- oder Editor-Utility-Oberfläche | Oberfläche nur mit laufendem Editor testbar, langsame Iteration (Neustart bei C++-Änderungen), Build-Ablauf nicht steuerbar |
| Nur App, liest `.uasset` selbst | Binärformat, versionsabhängig, Blueprint-Interna praktisch nicht zugänglich |
| Plugin nutzt Unreals Remote-Control-API, App spricht damit | Remote Control ist für Laufzeit-Properties und Presets gedacht, nicht für Editor-Operationen wie Asset-Registry-Abfragen oder Component-Bäume. Eigene Methoden wären trotzdem nötig. Bleibt als Option für einzelne Funktionen |
| Kommunikation über Dateien statt Socket | Keine Events, umständliche Fehlerbehandlung |

## Folgen

- Der Generator ist von Unreal entkoppelt und ohne Engine testbar.
- Die App ist ohne Plugin im Offline-Modus nutzbar (Mock oder gespeicherter Schnappschuss).
- Ein Protokoll muss gepflegt und versioniert werden. Schema in `packages/protocol`, Typen für beide Seiten generiert.
- Lokale Netzwerkverbindung braucht Absicherung (Token, Origin-Prüfung).
