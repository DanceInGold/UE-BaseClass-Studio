# Repo-Einrichtung

Einstellungen, die nur über die GitHub-Oberfläche (oder mit Admin-Token) gesetzt werden können. Claude hatte dafür keinen Zugriff, deshalb hier zum Nachklicken. Dauer: etwa 5 Minuten.

## 1. Ruleset für `main`

Ziel: Niemand pusht direkt auf `main`, alles läuft über Pull Requests, `main` kann weder gelöscht noch per Force-Push überschrieben werden.

1. Repo öffnen → **Settings** → links **Rules** → **Rulesets**.
2. **New ruleset** → **New branch ruleset**.
3. **Ruleset Name:** `main schützen`
4. **Enforcement status:** `Active`
5. **Bypass list:** leer lassen. (Wenn du in Notfällen selbst direkt pushen willst: **Add bypass** → **Repository admin** → Modus „For pull requests only“ oder „Always“.)
6. **Target branches** → **Add target** → **Include default branch**.
7. Unter **Rules** anhaken:
   - ✅ **Restrict deletions** (meist schon an)
   - ✅ **Block force pushes** (meist schon an)
   - ✅ **Require a pull request before merging**
     - **Required approvals:** `0` (siehe unten, warum)
     - ✅ **Require conversation resolution before merging**
     - **Allowed merge methods:** nur `Squash`
   - Später, sobald CI existiert: ✅ **Require status checks to pass** mit den CI-Jobs.
8. **Create**.

```mermaid
flowchart LR
    F[Fremder Account] -- "kann nur forken<br/>und PR öffnen" --> PR[Pull Request]
    C[Claude] -- "Branch claude/… + PR" --> PR
    T[Thies] -- "Branch + PR" --> PR
    PR -- "Merge: nur wer Schreibrecht hat" --> M[(main)]
    X[Direkter Push / Force-Push / Löschen] -. blockiert .-> M
```

**Wer kann mergen?** In einem persönlichen Repo hat nur der Besitzer Schreibrecht, plus alle, die du unter **Settings → Collaborators** einlädst. Fremde können auch bei einem öffentlichen Repo nur forken und Pull Requests öffnen, nie mergen. Claude arbeitet über die Claude-GitHub-App bzw. deine Verbindung und öffnet Pull Requests auf eigenen `claude/…`-Branches. Gemergt wird nur auf deine Anweisung.

**Warum 0 Approvals?** GitHub lässt niemanden seinen eigenen PR approven. Da du der einzige Maintainer bist, würde „1 Approval“ deine eigenen PRs blockieren. Die Pflicht zum Pull Request reicht als Schutz. Wenn später weitere Maintainer dazukommen, auf 1 erhöhen und **Require review from Code Owners** einschalten (die Datei `.github/CODEOWNERS` liegt schon bereit).

### Alternativ per Kommandozeile

Mit der [GitHub CLI](https://cli.github.com/) und deinem eigenen Login:

```bash
gh api -X POST repos/DanceInGold/UE-BaseClass-Studio/rulesets --input - <<'JSON'
{
  "name": "main schützen",
  "target": "branch",
  "enforcement": "active",
  "conditions": { "ref_name": { "include": ["~DEFAULT_BRANCH"], "exclude": [] } },
  "rules": [
    { "type": "deletion" },
    { "type": "non_fast_forward" },
    { "type": "pull_request", "parameters": {
        "required_approving_review_count": 0,
        "dismiss_stale_reviews_on_push": false,
        "require_code_owner_review": false,
        "require_last_push_approval": false,
        "required_review_thread_resolution": true,
        "allowed_merge_methods": ["squash"]
    } }
  ],
  "bypass_actors": []
}
JSON
```

## 2. Allgemeine Einstellungen

**Settings → General:**

| Einstellung | Wert | Warum |
|---|---|---|
| Description (oben rechts auf der Repo-Seite, Zahnrad bei „About“) | `Baukasten für Unreal-Engine-C++-Basisklassen: Presets wählen, Funktionen aktivieren, Schnittstellen aus der Workspace-Analyse verbinden, Code erzeugen.` | Auffindbarkeit |
| Topics (gleiche Stelle) | `unreal-engine`, `unreal-engine-plugin`, `ue5`, `code-generator`, `cpp`, `gamedev`, `editor-tools`, `blueprint` | Auffindbarkeit |
| Features → Wikis | aus | Doku liegt versioniert unter `docs/` |
| Features → Projects | nach Wunsch | |
| Features → Discussions | optional an | für Preset-Ideen ohne Issue |
| Pull Requests → Allow merge commits | aus | |
| Pull Requests → Allow squash merging | an, Default message „Pull request title and description“ | saubere Historie |
| Pull Requests → Allow rebase merging | aus | |
| Pull Requests → Always suggest updating pull request branches | an | |
| Pull Requests → Automatically delete head branches | an | räumt gemergte Branches auf |

## 3. Sicherheit

**Settings → Code security** (Bezeichnung je nach GitHub-Stand auch „Advanced Security“):

- ✅ **Private vulnerability reporting** (wird in `SECURITY.md` verlinkt)
- ✅ **Dependabot alerts** und **Dependabot security updates**
- ✅ **Secret scanning** und **Push protection** (für öffentliche Repos kostenlos)

## 4. Labels

Die Issue-Vorlagen nutzen diese Labels. `bug` und `enhancement` gibt es standardmäßig, `preset` muss angelegt werden:

**Issues → Labels → New label:** Name `preset`, Beschreibung „Neues Preset oder neuer Funktionsbaustein“, Farbe nach Wunsch.

## 5. Lizenz

Noch offen. Vorschlag und Optionen stehen im Pull Request bzw. in der Projekt-Unterhaltung. Sobald entschieden, kommt eine `LICENSE`-Datei ins Repo und der Abschnitt im README wird angepasst.
