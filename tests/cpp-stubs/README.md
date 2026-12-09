# Unreal-Stubs für die Syntaxprüfung

Winzige Nachbildungen der Unreal-Header, die der generierte Code benutzt. `scripts/check-cpp-syntax.mjs`
kompiliert damit jede Kombination der Testmatrix mit `clang++ -fsyntax-only`.

Das ersetzt **nicht** den echten Build mit Unreal (UHT, Makros, Includes), fängt aber Tippfehler,
falsche Signaturen, fehlende Member und vergessene Overrides in Sekunden und ohne Engine. Der echte
Build läuft mit `pnpm build:matrix` auf einem Rechner mit Unreal Engine 5.8 (Windows oder macOS).

Regeln des Header-Tools (UHT), an denen ein echter Build schon gescheitert ist, prüft
`packages/core/src/uht.ts` nach, zum Beispiel unbekannte Einheiten in `Units`. Diese Prüfung läuft
im Generator und damit auch hier mit.

Die Stubs sind absichtlich streng: Jede Klasse steht im selben Header wie in Unreal. Fehlt im
generierten Code ein Include, fällt das hier auf.

Was ein echter Build mit UE 5.8 unter Windows schon gemeldet hat, ist hier nachgebildet:

- `-Wshadow`: Eine lokale Variable, die wie ein Member heißt (z. B. `State`), ist bei MSVC in Unreal ein Fehler (C4458).
- `Cast<>` zwischen nicht verwandten Klassen bricht hier ab. Unreal warnt nur, aber der Cast ergibt immer `nullptr`.
- Engine-Funktionen, die es in UE 5.8 nicht gibt (z. B. `IsMovable()`), fehlen auch in den Stubs. `packages/core/src/uht.ts` meldet sie zusätzlich schon im Generator.
