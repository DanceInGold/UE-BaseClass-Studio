# Repo-Einrichtung

Einstellungen, die nur über die GitHub-Oberfläche (oder mit Admin-Token) gesetzt werden können. Claude hatte dafür keinen Zugriff, deshalb hier zum Nachklicken. Dauer: etwa 5 Minuten.

## 1. Ruleset für `main` ✓

Eingerichtet als Ruleset **`MainIsMine`** (Settings → Rules → Rulesets), Stand 2026-12-08:

| Regel | Einstellung | Wirkung |
|---|---|---|
| Ziel | `refs/heads/main` | gilt nur für `main` |
| Restrict creations | an | `main` kann nicht neu angelegt werden |
| Restrict updates | an | nur Bypass-Akteure dürfen `main` verändern, auch per Merge |
| Restrict deletions | an | `main` kann nicht gelöscht werden |
| Block force pushes | an | Historie kann nicht überschrieben werden |
| Require a pull request | an, 1 Approval | Änderungen von allen anderen laufen über PRs mit Freigabe |
| Bypass | Repository-Admin (Thies) und die Claude-GitHub-App, Modus „Always“ | nur diese beiden können auf `main` mergen |

```mermaid
flowchart LR
    F[Fremder Account] -- "kann nur forken<br/>und PR öffnen" --> PR[Pull Request]
    C[Claude] -- "Branch claude/… + PR" --> PR
    T[Thies] -- "Branch + PR" --> PR
    PR -- "Merge nur über Bypass:<br/>Thies oder Claude-App" --> M[(main)]
    X[Fremde: Push, Force-Push, Löschen] -. blockiert .-> M
```

**Arbeitsweise:** Claude arbeitet trotz Bypass ausschließlich über Pull Requests auf eigenen `claude/…`-Branches und merged nur auf deine ausdrückliche Anweisung. Der Bypass-Modus „Always“ würde auch direkte Pushes erlauben. Wer das technisch ausschließen will, stellt den Bypass der Claude-App auf **„For pull requests only“**.

**Approval-Pflicht:** GitHub lässt niemanden seinen eigenen PR freigeben. Da du im Bypass stehst, kannst du trotzdem mergen (GitHub fragt beim Merge, ob du die Regel umgehen willst). Kommen weitere Maintainer dazu, **Require review from Code Owners** einschalten; `.github/CODEOWNERS` liegt bereit.

**Kleine Abweichung zur Doku:** Im Ruleset sind alle Merge-Methoden erlaubt. CONTRIBUTING sieht Squash vor. Am einfachsten über die Repo-Einstellungen in Abschnitt 2 lösen (nur Squash erlauben), dann muss das Ruleset nicht angepasst werden.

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

Entschieden: MIT, siehe [LICENSE](../LICENSE). GitHub erkennt die Datei automatisch und zeigt die Lizenz in der Seitenleiste.
