/**
 * Meldungen aus dem Log von UnrealBuildTool lesen und den Klassen zuordnen (FR-E02).
 * Kennt die Formate von MSVC (Windows) und Clang (macOS, Linux). Läuft in Node und im Browser.
 */

export type BuildSeverity = 'error' | 'warning';

export interface BuildMessage {
  severity: BuildSeverity;
  /** Pfad, wie er im Log steht, mit `/` statt `\`. Fehlt bei Linker- und UBT-Meldungen ohne Datei. */
  file?: string;
  line?: number;
  column?: number;
  /** Zum Beispiel `C2065` (MSVC) oder `LNK2019`. Clang hat keine Codes. */
  code?: string;
  message: string;
  /** Die Zeile aus dem Log, unverändert. */
  raw: string;
}

// C:\P\Source\Ship\Turret.cpp(12): error C2065: 'x': undeclared identifier
// C:\P\Source\Ship\Turret.cpp(12,5): warning C4101: ...
const MSVC = /^\s*(?:\d+>)?(.+?)\((\d+)(?:,(\d+))?\)\s*:\s*(fatal error|error|warning)\s+([A-Z]+\d+)?\s*:?\s*(.*)$/;
// /Users/me/P/Source/Ship/Turret.cpp:12:5: error: use of undeclared identifier 'x'
const CLANG = /^\s*(.+?):(\d+):(\d+):\s*(fatal error|error|warning):\s*(.*)$/;
// Turret.cpp.obj : error LNK2019: ...   LINK : fatal error LNK1104: ...
const LINKER = /^\s*(?:\d+>)?(.+?)\s*:\s*(fatal error|error|warning)\s+(LNK\d+)\s*:\s*(.*)$/;
// UnrealHeaderTool: C:\P\Source\Ship\Turret.h(20): Error: Unrecognized type 'Foo'
const UHT = /^\s*(.+?\.h)\((\d+)\)\s*:\s*(Error|Warning)\s*:\s*(.*)$/;
// ld: symbol(s) not found for architecture arm64  /  clang: error: linker command failed
const PLAIN = /^\s*(ld|clang|clang\+\+|ERROR|Error)\s*:\s*(?:(error|warning)\s*:\s*)?(.*)$/;

const severityOf = (s: string): BuildSeverity => (/warning/i.test(s) ? 'warning' : 'error');
const slashes = (p: string) => p.trim().replace(/\\/g, '/');

/** Liest eine Zeile. `undefined`, wenn sie keine Compiler-, Linker- oder UHT-Meldung ist. */
export function parseBuildLine(raw: string): BuildMessage | undefined {
  const line = raw.replace(/\r$/, '');
  let m = MSVC.exec(line);
  if (m) {
    return {
      severity: severityOf(m[4]!),
      file: slashes(m[1]!),
      line: Number(m[2]),
      ...(m[3] ? { column: Number(m[3]) } : {}),
      ...(m[5] ? { code: m[5] } : {}),
      message: m[6]!.trim(),
      raw: line,
    };
  }
  m = CLANG.exec(line);
  if (m && !/^[A-Za-z]$/.test(m[1]!)) {
    return { severity: severityOf(m[4]!), file: slashes(m[1]!), line: Number(m[2]), column: Number(m[3]), message: m[5]!.trim(), raw: line };
  }
  m = UHT.exec(line);
  if (m) return { severity: severityOf(m[3]!), file: slashes(m[1]!), line: Number(m[2]), message: m[4]!.trim(), raw: line };
  m = LINKER.exec(line);
  if (m) {
    const file = slashes(m[1]!);
    return { severity: severityOf(m[2]!), ...(file.toUpperCase() === 'LINK' ? {} : { file }), code: m[3]!, message: m[4]!.trim(), raw: line };
  }
  m = PLAIN.exec(line);
  // Von ld und clang nur echte Fehler, von UBT (ERROR:) jede Zeile.
  if (m && (m[2] || /^error$/i.test(m[1]!) || /error|failed|not found/i.test(m[3]!))) return { severity: m[2] ? severityOf(m[2]) : 'error', message: m[3]!.trim(), raw: line };
  return undefined;
}

/** Alle Meldungen eines Logs, ohne doppelte Zeilen (UBT gibt manche Meldung zweimal aus). */
export function parseBuildOutput(text: string): BuildMessage[] {
  const seen = new Set<string>();
  const out: BuildMessage[] = [];
  for (const line of text.split('\n')) {
    const msg = parseBuildLine(line);
    if (!msg) continue;
    const key = `${msg.severity}|${msg.file ?? ''}|${msg.line ?? ''}|${msg.column ?? ''}|${msg.message}`;
    if (seen.has(key)) continue;
    seen.add(key);
    out.push(msg);
  }
  return out;
}

/** Eine erzeugte Datei, wie sie die App kennt: Pfad relativ zum Zielordner und Klasse. */
export interface BuildFileRef {
  path: string;
  className?: string;
}

export interface ClassBuildMessages {
  /** `undefined`: Meldungen ohne Datei oder aus Dateien, die nicht vom Tool stammen. */
  className?: string;
  messages: BuildMessage[];
}

/**
 * Ordnet Meldungen den Klassen zu, deren Dateien sie betreffen. Verglichen wird das Ende des Pfads
 * (`<Zielordner>/<Datei>`), ohne Groß und klein, weil Windows und macOS das nicht unterscheiden.
 * Klassen mit Fehlern kommen zuerst, der Rest steht am Ende ohne Klasse.
 */
export function assignBuildMessages(messages: BuildMessage[], files: BuildFileRef[], targetDir = ''): ClassBuildMessages[] {
  const prefix = slashes(targetDir).replace(/\/+$/, '');
  const refs = files
    .filter((f) => f.className)
    .map((f) => ({ tail: `/${prefix ? `${prefix}/` : ''}${slashes(f.path)}`.toLowerCase(), name: f.className! }))
    // Längster Pfad zuerst, damit Unterordner nicht an einer gleichnamigen Datei weiter oben hängen bleiben.
    .sort((a, b) => b.tail.length - a.tail.length);
  const byClass = new Map<string | undefined, BuildMessage[]>();
  for (const msg of messages) {
    const file = msg.file ? `/${msg.file.toLowerCase().replace(/^\/+/, '')}` : undefined;
    const ref = file ? refs.find((r) => file.endsWith(r.tail)) : undefined;
    const list = byClass.get(ref?.name) ?? [];
    list.push(msg);
    byClass.set(ref?.name, list);
  }
  const errors = (l: BuildMessage[]) => l.filter((m) => m.severity === 'error').length;
  return [...byClass.entries()]
    .map(([className, list]) => ({ ...(className ? { className } : {}), messages: list }))
    .sort((a, b) => Number(!a.className) - Number(!b.className) || errors(b.messages) - errors(a.messages) || (a.className ?? '').localeCompare(b.className ?? ''));
}
