/**
 * Regeln des Unreal Header Tool (UHT), die ein normaler C++-Compiler nicht kennt und die deshalb
 * weder Snapshots noch die Syntaxprüfung gegen Stubs abfangen. Jede Regel hier stammt aus einem
 * echten Build-Fehler. Kommt ein neuer dazu, wird er hier ergänzt, damit er nie wieder erst in
 * Unreal auffällt.
 */

/**
 * Einheiten für `meta=(Units="…")` bzw. `ForceUnits`, die in einem echten Build mit UE 5.8 von UHT
 * akzeptiert wurden. UHT bricht bei jeder anderen mit "Unrecognized units" ab (so geschehen mit "kW").
 * Eine neue Einheit erst nach einem erfolgreichen `pnpm build:matrix` hier eintragen.
 */
export const VERIFIED_UNITS: readonly string[] = ['cm', 'cm/s', 'deg', 'deg/s', 's'];

export interface UhtFinding {
  /** 1-basierte Zeile im geprüften Text. */
  line: number;
  message: string;
}

const UNITS = /\b(ForceUnits|Units)\s*=\s*"([^"]*)"/g;

/**
 * Engine-Funktionen, die es in UE 5.8 nicht (mehr) gibt. Jeder Eintrag stammt aus einem echten Build-Fehler.
 */
export const MISSING_IN_UE58: readonly { pattern: RegExp; name: string; instead: string }[] = [
  { pattern: /(->|\.)IsMovable\s*\(/g, name: 'IsMovable()', instead: 'SetMobility(EComponentMobility::Movable) direkt aufrufen, das tut nichts, wenn die Komponente schon beweglich ist' },
];

/** Prüft C++-Text (erzeugten Code oder ein Schnipsel aus dem Katalog) gegen die bekannten UHT-Regeln. */
export function checkUhtRules(code: string): UhtFinding[] {
  const findings: UhtFinding[] = [];
  for (const m of code.matchAll(UNITS)) {
    const unit = m[2] ?? '';
    // Platzhalter im Katalog werden erst im erzeugten Code geprüft
    if (unit.includes('{{')) continue;
    if (!VERIFIED_UNITS.includes(unit)) {
      const line = code.slice(0, m.index ?? 0).split('\n').length;
      findings.push({
        line,
        message: `${m[1]}="${unit}" kennt Unreal nicht. Mit UE 5.8 geprüft sind: ${VERIFIED_UNITS.join(', ')}. Andere Einheiten in den ToolTip schreiben.`,
      });
    }
  }
  for (const missing of MISSING_IN_UE58) {
    for (const m of code.matchAll(missing.pattern)) {
      const line = code.slice(0, m.index ?? 0).split('\n').length;
      findings.push({ line, message: `${missing.name} gibt es in UE 5.8 nicht. Stattdessen: ${missing.instead}.` });
    }
  }
  return findings;
}
