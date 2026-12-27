# Neue Versionen und PR-Branches testen

Diese Anleitung beschreibt, wie du einen neuen Stand von **UE BaseClass Studio** holst und in deinem Unreal-Projekt testest, egal ob es ein neuer Stand von `main` oder ein PR-Branch ist. Alle Befehle funktionieren gleich unter **Windows** (PowerShell oder cmd) und **macOS** (Terminal). Wo es Unterschiede gibt, steht es dabei.

Die kurze Antwort auf die häufigste Frage vorweg: **`pnpm build:plugin --install "<Projekt>"` ist kein einmaliger Schritt.** Der Befehl kopiert den Plugin-Stand des gerade ausgecheckten Branches in dein Unreal-Projekt. Du führst ihn jedes Mal aus, wenn sich das Plugin (Ordner `plugin/`) geändert hat, also auch beim Wechsel auf einen PR-Branch mit Plugin-Änderungen und beim Zurückwechseln auf `main`.

---

## Überblick

| Schritt | Wann |
|---|---|
| Node, pnpm, Unreal 5.8, IDE installieren | einmalig |
| Repo klonen | einmalig |
| `UE_ROOT` setzen (nur wenn Unreal nicht am Standardort liegt) | einmalig |
| Unreal-Projekt anlegen, Build.cs, Input-Assets | einmalig pro Unreal-Projekt |
| `git fetch` / `git switch` / `git pull` | bei jedem neuen Stand |
| `pnpm install` | bei jedem neuen Stand (schnell, schadet nie) |
| `pnpm build:packages` | bei jedem neuen Stand, wenn du `pnpm bcs` nutzt |
| `pnpm build:plugin --install "<Projekt>"` | wenn sich `plugin/` geändert hat |
| Code neu erzeugen (App „Schreiben“ oder `pnpm bcs generate`) | wenn sich Presets, Bausteine oder Generator geändert haben |
| Projektdateien neu erzeugen (Visual Studio / Xcode) | wenn neue Dateien in `Source/` dazugekommen sind |
| Unreal-Projekt bauen | nach jedem neuen Plugin oder neu erzeugtem Code |
| `pnpm dev` | zum Testen der App, jedes Mal neu starten nach einem Branchwechsel |

---

## Teil A: Einmalige Einrichtung

Das machst du nur einmal pro Rechner bzw. pro Unreal-Projekt.

### A1. Werkzeuge

- **Node.js 22 oder neuer** (Windows: Installer von nodejs.org oder `winget install OpenJS.NodeJS.LTS`, macOS: `brew install node`)
- **pnpm 10**: `corepack enable`. Ab Node 25 fehlt Corepack, dann `npm install -g pnpm`.
- **Unreal Engine 5.8** über den Epic Games Launcher, dazu **Visual Studio 2022** (Windows) bzw. **Xcode** (macOS)
- **Git**

Windows: Meldet PowerShell „Die Ausführung von Skripts ist deaktiviert“, einmal ausführen:

```powershell
Set-ExecutionPolicy -Scope CurrentUser RemoteSigned
```

Danach die Konsole schließen und neu öffnen.

### A2. Repo klonen

```bash
git clone https://github.com/DanceInGold/ue-baseclass-studio.git
cd ue-baseclass-studio
```

Den Repo-Ordner und deinen Unreal-Projektordner bitte getrennt halten, also das Repo nicht in das Unreal-Projekt legen.

### A3. Engine-Pfad (nur wenn nötig)

Die Skripte finden Unreal am Standardort des Launchers:

- Windows: `C:\Program Files\Epic Games\UE_5.8`
- macOS: `/Users/Shared/Epic Games/UE_5.8`

Liegt deine Engine woanders, setzt du die Umgebungsvariable `UE_ROOT` **einmal dauerhaft**, statt jedes Mal `--engine` anzuhängen:

```powershell
# Windows (danach neue Konsole öffnen)
setx UE_ROOT "D:\Epic Games\UE_5.8"
```

```bash
# macOS
echo 'export UE_ROOT="/Pfad/zu/UE_5.8"' >> ~/.zshrc
source ~/.zshrc
```

### A4. Unreal-Projekt vorbereiten

Einmal pro Testprojekt: Projekt anlegen, Plugins aktivieren, `Build.cs` mit den Modulen ergänzen, Input-Assets anlegen. Das steht ausführlich in [schiff-testprojekt.md](schiff-testprojekt.md), Abschnitte 1, „Module in der Build.cs“ und 4. Diese Schritte musst du bei einer neuen Tool-Version **nicht** wiederholen, außer die Release-Notiz bzw. der PR sagt ausdrücklich, dass ein neues Modul in die `Build.cs` muss.

---

## Teil B: Bei jedem neuen Stand

> **Abkürzung:** Das Skript `update-tool.mjs` im Repo-Ordner erledigt B2, B4 und B5 in einem Rutsch und baut danach die Desktop-App neu:
>
> ```bash
> node update-tool.mjs <branch> "<Pfad>/ShipTest/ShipTest.uproject"
> ```
>
> Ohne Branch nimmt es `main`. Das Projekt merkt es sich, beim nächsten Mal reicht `node update-tool.mjs <branch>`. Es bricht beim ersten Fehler ab und sagt am Ende, ob Code neu erzeugt werden muss (B6). Mit `--build --start` am Ende schließt es vorher den Editor, baut auch das Projekt und öffnet den Editor (B7). Liegt die [lebendige Welt](../konzepte/lebendige-welt.md#auf-einen-neuen-stand-bringen) im Projekt, wird sie mit erneuert.
>
> | Schritt Desktop-App | Was passiert |
> |---|---|
> | Rust installiert | Desktop-App wird ohne Installer neu gebaut, neue Presets sind danach drin. Desktop-App vorher schließen |
> | Rust fehlt | Schritt wird mit Hinweis übersprungen, die Desktop-App zeigt den alten Stand |
> | `--no-desktop` | Schritt abgewählt, z. B. wenn nur der Browser (`pnpm dev`) genutzt wird |
>
> B6 bleibt von Hand, ohne `--build` auch B1 (Editor schließen), oder `pnpm unreal stop` vorher. Auf Branches, die älter sind als das Skript, fehlt die Datei. Dann vorher `git switch main` ausführen.

### B1. Unreal-Editor schließen

Vor allem anderen. Das Plugin-Installieren und der Projekt-Build scheitern, solange der Editor die Dateien festhält.

### B2. Den richtigen Stand holen

Im Repo-Ordner. Hast du dort selbst Dateien geändert (z. B. `"module"` in einer `.bcsproj`), zuerst `git stash` ausführen, sonst verweigert Git den Wechsel. Mit `git stash pop` holst du die Änderung später zurück.

**Neuer Stand von `main`:**

```bash
git switch main
git pull
```

**Einen PR-Branch testen** (der Branchname steht im PR oben, z. B. `claude/project-thread-abc123`):

```bash
git fetch origin
git switch claude/project-thread-abc123
git pull
```

`git switch <name>` legt beim ersten Mal automatisch einen lokalen Branch an, der dem Branch auf GitHub folgt. Kommen später neue Commits in den PR, reicht `git pull`.

**Nach dem Test zurück auf `main`:**

```bash
git switch main
git pull
```

Danach gelten wieder alle Schritte ab B3, denn dein Unreal-Projekt hat noch den Plugin-Stand des PR-Branches.

### B3. Herausfinden, was sich geändert hat

Damit du weißt, welche der folgenden Schritte nötig sind. Für einen PR-Branch im Vergleich zu `main`:

```bash
git fetch origin
git diff --stat origin/main...HEAD
```

Nach einem `git pull` auf demselben Branch zeigt dir das, was gerade hereinkam:

```bash
git diff --stat ORIG_HEAD HEAD
```

So liest du die Ausgabe:

| Geänderte Pfade | Was du tun musst |
|---|---|
| `plugin/…` | B5 Plugin neu installieren, dann B7 bauen |
| `presets/…` oder `packages/core/…` | B6 Code neu erzeugen, dann B7 bauen |
| `pnpm-lock.yaml`, `package.json` | `pnpm install` (machst du ohnehin in B4) |
| `app/…`, `packages/protocol/…` | nur die App neu starten (B8) |
| nur `docs/…` | nichts |

Im Zweifel einfach alles von B4 bis B8 durchlaufen. Das kostet ein paar Minuten, kann aber nichts kaputt machen.

### B4. Abhängigkeiten und Pakete

```bash
pnpm install
pnpm build:packages
```

`pnpm install` ist schnell, wenn sich nichts geändert hat, deshalb immer ausführen. `pnpm build:packages` brauchst du für die Kommandozeile (`pnpm bcs …`), weil sie die gebauten Dateien in `packages/*/dist` benutzt. `pnpm dev` (die App im Browser) liest den Generator direkt aus den Quellen und bräuchte den Schritt nicht, `pnpm mock` baut selbst. Am einfachsten: immer beide Befehle ausführen.

### B5. Plugin ins Projekt legen (wenn sich `plugin/` geändert hat)

```bash
pnpm build:plugin --install "<Pfad>/ShipTest/ShipTest.uproject"
```

**Was „`plugin/` geändert“ heißt:** Im Repo liegt unter `plugin/BaseClassStudio/` der C++-Code des Unreal-Editor-Plugins (Fenster unter *Tools > BaseClass Studio*, Verbindung zur App, Dateien schreiben, Workspace-Scan). Dein Unreal-Projekt hat davon eine **Kopie** in `<Projekt>/Plugins/BaseClassStudio`, und die aktualisiert sich nicht von selbst. Zeigt `git diff --stat` aus B3 Dateien, deren Pfad mit `plugin/` beginnt, ist deine Kopie veraltet und du führst diesen Schritt aus. Änderungen an Presets, am Generator oder an der App betreffen das Plugin nicht.

Das baut das Plugin aus dem gerade ausgecheckten Branch und ersetzt `<Projekt>/Plugins/BaseClassStudio` komplett. Der Editor muss geschlossen sein. Ist er noch offen, sagt das Skript Bescheid und wartet: Editor schließen, dann Enter oder `y` drücken, `n` bricht ab. Bei Problemen stehen die Details in `out/plugin/build.log`.

Varianten:

- `--test` hängt die Plugin-Tests im Editor ohne Fenster an (dauert länger, Ergebnis in `out/plugin/test.log`).
- `--skip-build` kopiert nur die Quellen, ohne vorher zu bauen. Das Plugin wird dann beim Projekt-Build in B7 mitgebaut. Praktisch, wenn der Plugin-Build allein zu lange dauert.
- `--engine "<Ordner>"`, falls `UE_ROOT` nicht gesetzt ist und die Engine nicht am Standardort liegt.

Pfade mit Leerzeichen immer in Anführungszeichen. Unter Windows sieht der Pfad z. B. so aus: `"C:\Users\<Name>\Unreal\ShipTest\ShipTest.uproject"`, unter macOS `"/Users/<name>/Unreal/ShipTest/ShipTest.uproject"`.

### B6. Code neu erzeugen (wenn sich Presets oder Generator geändert haben)

**Woher das Tool weiß, was in deinem Projekt ist:** Die Presets selbst (Bausteine, Vorlagen, Regeln) liest das Tool immer aus dem Repo, also aus dem Ordner `presets/` des ausgecheckten Branches. Welche Klassen dein Projekt mit welchem Preset und welchen Einstellungen hat, steht im Arbeitsstand `<Projektname>.bcsproj` neben deiner `.uproject`. Das Tool liest dafür nicht die C++-Dateien im Projekt aus. Neu erzeugen heißt also: denselben Arbeitsstand mit dem neuen Preset-Stand noch einmal schreiben. Der Plan vor dem Schreiben zeigt pro Datei, ob sie neu ist, überschrieben wird oder unverändert bleibt.

Entweder in der App (Weg A) oder per Kommandozeile (Weg B):

- **App:** `pnpm dev`, Editor öffnen, unter **Tools > BaseClass Studio** verbinden. Die App lädt die `.bcsproj` aus dem Projekt beim Verbinden von selbst, wenn sie noch das unveränderte Beispiel zeigt, sonst über **Öffnen**. Dann **In Projekt schreiben**. Dafür muss der Editor laufen, also danach für B7 wieder schließen.
- **Kommandozeile** (Editor kann geschlossen bleiben):

  ```bash
  pnpm bcs generate "<Pfad>/ShipTest/ShipTest.bcsproj" --out "<Pfad>/ShipTest/Source/ShipTest/BaseClassStudio"
  ```

  Hast du noch keine eigene `.bcsproj` im Projekt (nur mit dem Beispiel gearbeitet), nimmst du stattdessen `examples/shiptest/shiptest.bcsproj`.

Überschrieben werden nur die Dateien unter `Generated/`. Deine eigenen Unterklassen bleiben unangetastet und werden als *übersprungen* gemeldet. Hast du eine generierte Datei von Hand geändert, bleibt sie ebenfalls, bis du `--overwrite-edited` anhängst.

### B7. Unreal-Projekt bauen

**Am schnellsten:** In der Desktop-App im Schritt „Schreiben“ auf **Bauen und Editor starten**. Die App schließt den Editor über das Plugin, erzeugt bei Bedarf Projektdateien, baut, zeigt Fehler nach Klasse und öffnet den Editor wieder. Im Terminal geht dasselbe mit:

```bash
pnpm unreal all "<Pfad>/ShipTest/ShipTest.uproject"
```

Von Hand in der IDE:

**Projektdateien neu erzeugen** ist nur nötig, wenn neue `.h`/`.cpp`-Dateien in `Source/` dazugekommen oder weggefallen sind (z. B. weil ein Branch einen neuen Baustein mit eigener Datei bringt oder du eine neue Klasse geschrieben hast). Wenn nur bestehende Dateien geändert wurden, kannst du direkt bauen. Im Zweifel einfach neu erzeugen, das schadet nicht.

- **Windows:** Rechtsklick auf `ShipTest.uproject` > *Generate Visual Studio project files*. Dann `ShipTest.sln` in Visual Studio oder Rider öffnen, Konfiguration *Development Editor*, *Build*.
- **macOS:** Rechtsklick auf `ShipTest.uproject` > *Generate Xcode Project* (oder Rider). Schema *ShipTestEditor*, *Build*.

Danach den Editor öffnen. Live Coding im laufenden Editor bitte nicht für diese Tests nehmen: Es übernimmt Änderungen an Headern und neuen Klassen nicht zuverlässig.

Build-Fehler stehen im Ausgabefenster der IDE oder in der `Log.txt` des Unreal Build Tool:

- Windows: `%LOCALAPPDATA%\UnrealBuildTool\Log.txt`
- macOS: `~/Library/Application Support/Epic/UnrealBuildTool/Log.txt`

`Saved/Logs/ShipTest.log` ist das Editor-Log und enthält keine Build-Fehler.

### B8. App starten und testen

```bash
pnpm dev
```

Die App läuft unter `http://localhost:1420`. Läuft noch eine alte Instanz aus einem anderen Branch, diese mit `Strg+C` beenden und neu starten. Im Browser einmal neu laden.

Zum Verbinden im Editor unter **Tools > BaseClass Studio** den Entwicklermodus einschalten, „Link für den Browser kopieren“ wählen und den Link öffnen. Den Link nach jedem Editor-Neustart neu kopieren.

Als Desktop-Fenster statt im Browser: `pnpm desktop` (braucht Rust). Nur dort gibt es im Schritt „Schreiben“ den Knopf **Bauen und Editor starten**. Mit `pnpm desktop:build` einmal gebaut, öffnet auch „App öffnen“ im Editor die Desktop-App. Die Presets sind beim Bauen fest eingebaut, `update-tool.mjs` baut die App deshalb bei jedem neuen Stand mit.

Ohne Unreal, nur um Verbindung und Schreiben zu prüfen: in einem zweiten Terminal `pnpm mock`.

Danach im Editor testen, was der PR beschreibt. Die Debug-Befehle (`bcs.<Kurzname>.<Befehl>`, CVar `bcs.<Kurzname>.Debug`) helfen dabei, siehe [Preset-Katalog](../presets/README.md).

---

## Teil C: Mehrere offene PRs

### Muss ich andere PRs mergen, bevor ich einen PR teste?

**Nein, in aller Regel nicht.** Jeder PR-Branch enthält `main` plus seine eigenen Änderungen. Zum Testen von PR 17 wechselst du einfach auf seinen Branch (B2). Ob PR 14, 15 oder 16 schon gemergt sind, spielt dafür keine Rolle. Du testest dann allerdings PR 17 **ohne** die Änderungen der anderen offenen PRs.

Mergen musst du andere PRs nur in einem Fall vorher: wenn ein PR auf einem anderen aufbaut. Das erkennst du auf GitHub oben im PR an der Zeile „wants to merge … **into** …“:

| Steht dort | Bedeutung |
|---|---|
| `into main` | Unabhängig. Direkt testen, in beliebiger Reihenfolge mergen |
| `into claude/…` (ein anderer Branch) | Baut auf einem anderen PR auf. Testen geht trotzdem direkt, denn der Branch enthält den anderen PR schon. **Mergen** erst, wenn der Basis-PR gemergt ist |

Oder auf der Kommandozeile, im Repo-Ordner:

```bash
gh pr list
```

(braucht die GitHub CLI `gh`; ohne sie reicht der Blick auf die PR-Seite)

### Mehrere PRs zusammen testen, ohne zu mergen

Willst du sehen, ob zwei PRs zusammen funktionieren, bevor du sie auf `main` mergst, legst du lokal einen Wegwerf-Branch an. Auf GitHub ändert sich dabei nichts:

```bash
git fetch origin
git switch -c test-kombi origin/main
git merge origin/claude/project-thread-aaaaaa
git merge origin/claude/project-thread-bbbbbb
```

Dann B3 bis B8 wie gewohnt. Danach aufräumen:

```bash
git switch main
git branch -D test-kombi
```

Meldet `git merge` einen Konflikt, mit `git merge --abort` abbrechen und im Thread Bescheid geben. Dann wird einer der Branches angepasst.

### Beim Mergen auf `main`

- Unabhängige PRs (alle `into main`) kannst du in beliebiger Reihenfolge mergen.
- Nach jedem Merge prüft GitHub die übrigen PRs neu. Zeigt ein PR danach „This branch has conflicts“ oder schlägt die CI fehl (oft wegen geänderter Snapshots in `tests/snapshots/`), bitte im Thread des PRs melden. Der Branch wird dann auf den neuen `main`-Stand gebracht.
- Nach dem Mergen einmal `git switch main` und `git pull`, dann B3 bis B8, damit dein Unreal-Projekt den neuen Stand hat.

Welche offenen PRs es gerade gibt und worauf sie zielen, zeigt die PR-Liste auf GitHub.

---

## Kurzfassung zum Abhaken

```text
1. Editor schließen
2. git fetch origin
   git switch <branch>          (bzw. main)
   git pull
3. git diff --stat origin/main...HEAD      → was hat sich geändert?
4. pnpm install
   pnpm build:packages
5. plugin/ geändert?            → pnpm build:plugin --install "<Projekt>.uproject"
6. presets/ oder core geändert? → Code neu erzeugen (App oder pnpm bcs generate)
7. neue Dateien in Source/?     → Projektdateien neu erzeugen
   Projekt in der IDE bauen (Development Editor)
8. Editor öffnen, pnpm dev, verbinden, testen
```

Und beim Zurückwechseln auf `main` dieselbe Liste noch einmal, damit dein Projekt nicht auf dem Stand des PR-Branches stehen bleibt.

---

## Häufige Probleme

| Problem | Lösung |
|---|---|
| `git switch` meldet „Your local changes would be overwritten“ | `git stash`, wechseln, später `git stash pop` |
| `git switch` findet den Branch nicht | Vorher `git fetch origin`. Branchnamen aus dem PR genau übernehmen |
| `pnpm build:plugin` meldet „Das Plugin lässt sich nicht ersetzen“ | Editor, IDE oder ein Explorer-/Finder-Fenster hält Dateien im Plugin-Ordner fest. Schließen, dann Enter drücken |
| „gibt es schon, ist aber nicht dieses Plugin“ | Mit dem aktuellen Stand erkennt das Skript Reste eines abgebrochenen Versuchs selbst. Kommt die Meldung trotzdem, liegt dort wirklich ein anderes Plugin |
| `pnpm build:plugin` findet Unreal nicht | `UE_ROOT` setzen (A3) oder `--engine "<Ordner>"` anhängen |
| App startet nicht: „Cannot find native binding“ | `pnpm install`. Hilft das nicht, Ordner `node_modules` löschen und `pnpm install` erneut |
| App zeigt alten Stand | `pnpm dev` beenden, neu starten, Browser neu laden |
| `pnpm bcs` verhält sich wie die alte Version | `pnpm build:packages` vergessen |
| Editor meldet beim Start „Module … could not be found / missing or built with a different engine version“ | Projekt in der IDE bauen (B7). Unter Windows notfalls die Ordner `Binaries` und `Intermediate` im Projekt löschen, Projektdateien neu erzeugen und neu bauen |
| Build bricht in der `Build.cs` ab | Siehe [schiff-testprojekt.md](schiff-testprojekt.md), Abschnitt „Module in der Build.cs“ |
| Neue Klasse ist im Editor nicht sichtbar | Projektdateien neu erzeugen und bauen, nicht nur den Editor neu starten |
