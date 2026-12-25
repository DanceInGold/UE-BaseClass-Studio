# 🌐 Multiplayer-Tauglichkeit

← [Alle Presets](../README.md)

Multiplayer ist vorerst nicht geplant. Damit später klar ist, was ohne Umbau geht, ist jedes Preset und jeder Baustein gekennzeichnet (Format: [Preset-System › Multiplayer-Kennzeichnung](../../04-preset-system.md#multiplayer-kennzeichnung)).

| Symbol | Bedeutung |
|---|---|
| 🟢 ja | Mit dem Baustein „Replikation“ direkt multiplayerfähig: Logik auf dem Server, Werte repliziert. |
| 🟡 eingeschränkt | Zustand wird repliziert, aber Eingaben vom Client (Feuern, Gashebel) brauchen noch einen Server-RPC oder Vorhersage. |
| 🔴 nein | Nicht für Multiplayer gedacht. Im aktuellen Katalog nur der Terminal-Platz. |
| ⚪ lokal | Läuft nur auf dem eigenen Rechner (Widgets, Debug). Verträgt sich mit Multiplayer. |

Was für 🟡 fehlt, ist überall dasselbe Muster: Der Client ruft eine Funktion auf, die auf dem Server laufen muss. Das wird später ein allgemeiner Baustein „Server-Aufrufe“, der für markierte Funktionen einen `UFUNCTION(Server, Reliable)`-Wrapper erzeugt. Damit würden Turmsystem und Navigation-Autopilot 🟢. Der Antrieb bleibt 🟡, weil flüssige Bewegung im Netz Vorhersage auf dem Client braucht; das übernimmt besser eine Movement Component.

| Baustein | Status | Hinweis |
|---|---|---|
| Zustand und Event | 🟢 | `State` repliziert, `OnRep_State` sendet das Event auf Clients |
| Energiebedarf | 🟢 | nur Konfigurationswerte |
| Schaden | 🟢 | `Health` repliziert, `ApplySystemDamage` nur mit Authority |
| Ziele mit Tag finden | 🟢 | Suche nur auf dem Server |
| Auf Ziel ausrichten | 🟢 | Server dreht, Rotation wird über die Component-Replikation übertragen |
| Werte lesen von … | 🟢 | liest replizierte `Data`, Events kommen per `OnRep_Data` auch auf Clients |
| Entscheidung nach Werten | 🟢 | läuft auf dem Server, `Mode` repliziert |
| Replikation | 🟢 | der Baustein, der alles oben einschaltet |
| Debug-Anzeige | ⚪ | zeichnet lokal |
| Kamera für Terminal | ⚪ | Bild entsteht auf jedem Rechner selbst |


## Pro Preset

| Preset | Status |
|---|---|
| [Erfassungssystem](../detection/README.md) | 🟢 ja |
| [Turmsystem](../turret/README.md) | 🟡 eingeschränkt |
| [Navigation](../nav/README.md) | 🟢 ja |
| [Antrieb](../drive/README.md) | 🟡 eingeschränkt |
| [Energie](../power/README.md) | 🟢 ja |
| [Lebenspunkte und Schaden](../health/README.md) | 🟢 ja |
| [Schaden bei Berührung](../contact_damage/README.md) | 🟢 ja |
| [Schiffsbewegung](../ship_movement/README.md) | 🟡 eingeschränkt |
| [Terminal-Platz](../terminal_station/README.md) | 🔴 nein |
| [Drohnenkamera](../drone_camera/README.md) | ⚪ lokal |
| [Spielfigur](../crew_character/README.md) | 🟡 eingeschränkt |
| [Anzeige](../display/README.md) | ⚪ lokal |
| [Terminal](../terminal/README.md), [Terminal-Inhalt](../terminal_content/README.md) | 🟡 eingeschränkt |
| [Leer](../none/README.md) | 🟢 ja |

Die Begründung steht jeweils im Steckbrief oben auf der Seite des Presets.
