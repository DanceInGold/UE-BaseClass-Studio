# Multiplayer-Tauglichkeit

Zurück zur [Übersicht](README.md).

Multiplayer ist vorerst nicht geplant. Damit später klar ist, was ohne Umbau geht, ist jedes Preset und jeder Baustein gekennzeichnet (Format: [Preset-System › Multiplayer-Kennzeichnung](../04-preset-system.md#multiplayer-kennzeichnung)).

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


## Pro Preset

| Preset | Status |
|---|---|
| Erfassungssystem | 🟢 ja |
| Turmsystem | 🟡 eingeschränkt |
| Navigation | 🟢 ja |
| Antrieb | 🟡 eingeschränkt |
| Energie | 🟢 ja |
| Lebenspunkte und Schaden | 🟢 ja |
| Schiffsbewegung | 🟡 eingeschränkt |
| Terminal-Platz | 🔴 nein |
| Drohnenkamera | ⚪ lokal |
| Spielfigur | 🟡 eingeschränkt |
| Anzeige | ⚪ lokal |
| Terminal, Terminal-Inhalt | 🟡 eingeschränkt |
| Leer | 🟢 ja |

Die Begründung steht jeweils auf der Detailseite des Presets.
