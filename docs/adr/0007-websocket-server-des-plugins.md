# 0007 WebSocket-Server des Plugins aus Unreals eigenem Plugin

- **Status:** angenommen
- **Datum:** 2026-12-08

## Kontext

Das Plugin braucht einen WebSocket-Server, der nur auf `127.0.0.1` lauscht, den `Origin`-Header prüfen kann und auf Windows und macOS ohne Zusatzinstallation läuft ([08 Protokoll](../08-protokoll-app-plugin.md), NFR-07). Unreal bringt mit dem Modul `WebSockets` nur einen Client mit.

## Entscheidung

Das Plugin nutzt den Server aus Unreals mitgeliefertem Plugin **WebSocketNetworking** (`IWebSocketServer`, `INetworkingWebSocket`). Dasselbe Plugin trägt den WebSocket-Teil von Unreals Remote Control.

- Die `.uplugin` trägt `WebSocketNetworking` als Abhängigkeit. Unreal schaltet es dann von selbst mit ein.
- Der Server wird an `127.0.0.1` gebunden und sucht ab Port 38510 den ersten freien.
- Der `Origin`-Header wird über den Filter des Servers geprüft, bevor die Verbindung zustande kommt.
- Der Server arbeitet im Tick des Editors. Alle Anfragen laufen damit im Game Thread, und Zugriffe auf Asset Registry und Reflection brauchen keine eigene Synchronisierung.

## Folgen

- **Binär-Frames.** Der Server schickt alles als Binär-Frame. Der Client in `@bcs/protocol` liest deshalb Text- und Binär-Frames und dekodiert beide als UTF-8.
- **Nachrichten in Teilen.** Große Nachrichten können in mehreren Stücken ankommen. Das Plugin sammelt die Bytes je Verbindung, bis das JSON vollständig ist (Obergrenze 64 MB).
- **Experimentell.** Epic führt WebSocketNetworking als experimentell. Ändert sich die Schnittstelle mit einer Engine-Version, betrifft das genau eine Datei: `BcsBridgeServer.cpp`. Der Rest des Plugins kennt nur JSON-Objekte.
- **Kein eigener Thread.** Ein sehr langer Scan würde den Editor kurz anhalten. Der schnelle Scan lädt deshalb keine Assets. Der tiefe Scan (M3) läuft in Scheiben über mehrere Ticks.

## Alternativen

| Alternative | Für | Gegen |
|---|---|---|
| Eigene Bibliothek einbinden (z. B. libwebsockets direkt, uWebSockets) | Volle Kontrolle, Text-Frames | Fremdcode für Windows und macOS bauen und pflegen, größeres Plugin |
| HTTP-Server von Unreal (`HTTPServer`) mit Abfragen im Takt | Stabiles Modul | Keine Events vom Editor zur App, Wiederverbinden und Fortschritt nur über Polling |
| Named Pipes oder Unix-Sockets | Kein Port | Je System anderer Code, aus dem Browser nicht erreichbar, die App ließe sich nicht mehr mit `pnpm dev` entwickeln |
