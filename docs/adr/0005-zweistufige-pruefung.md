# 0005 Erzeugten Code in zwei Stufen prüfen

- **Status:** angenommen
- **Datum:** 2026-12-08

## Kontext

NFR-01 verlangt, dass jede erlaubte Kombination aus Grundtyp und Bausteinen ohne Fehler und Warnungen kompiliert. Ein echter Unreal-Build braucht eine Engine-Installation, dauert Minuten und läuft nicht auf den Standard-Runnern von GitHub. Fehler in Bausteinen sollen aber schon im PR auffallen.

## Entscheidung

1. **Stubs in CI:** `tests/cpp-stubs` bildet die benutzten Unreal-Typen in wenigen hundert Zeilen nach. `scripts/check-cpp-syntax.mjs` erzeugt alle Kombinationen der Testmatrix und kompiliert jede `.cpp` mit `clang++ -fsyntax-only -Wall -Wextra -Werror`. `GENERATED_BODY()` wird durch die Typedefs ersetzt, die UHT sonst erzeugt (`Super`, `ThisClass`). Die Stubs sind streng: Jeder Typ steht im selben Header wie in Unreal, und `AddDynamic` und `SetTimer` prüfen die Signatur der Handler.
2. **Echter Build lokal:** `pnpm build:matrix` (`scripts/build-matrix.mjs`, läuft unter Windows, macOS und Linux) erzeugt dieselbe Matrix in `tests/matrix` und baut das Editor-Target mit UE 5.8, ohne Unity-Build, damit fehlende Includes auffallen. Läuft vor Releases und nach Änderungen an Bausteinen, später auf einem eigenen Runner.

## Alternativen

| Alternative | Für | Gegen |
|---|---|---|
| Nur echter Build | Prüft alles | Kein Feedback im PR, Engine nötig |
| Nur Snapshots | Schnell, zeigt Diffs | Merkt nicht, wenn Code nicht kompiliert |
| Unreal-Container in CI | Vollständig in CI | Lizenz und Größe der Images, nur Linux statt Windows und macOS |

## Folgen

- Neue Unreal-Typen in Bausteinen brauchen einen Eintrag in den Stubs, sonst schlägt CI fehl. Das ist gewollt: Es zwingt dazu, den richtigen Header zu kennen.
- Die Stubs können UHT-Regeln nicht prüfen (z. B. verbotene Typen in `UPROPERTY`). Dafür bleibt der echte Build nötig.
- Jede UHT-Regel, an der ein echter Build scheitert, wird als eigene Prüfung in `packages/core/src/uht.ts` nachgebaut, mit einem Test, der den Fehler aus dem Build nachstellt. Die Prüfung läuft in `validate:presets` über die Templates und im Generator über den fertigen Code, also auch in `test` und `check:cpp`. So fällt derselbe Fehler beim nächsten Mal ohne Engine auf. Erste Regel: Einheiten in `Units` und `ForceUnits`. Der erste Build auf macOS scheiterte an `Units="kW"`, das die Stubs nicht sehen konnten. Erlaubt ist seitdem nur, was ein Build mit UE 5.8 angenommen hat.
