/**
 * Erkennt Namen, die in einem Unity-Build doppelt definiert wären.
 *
 * Unreal fasst beim Bauen mehrere .cpp-Dateien eines Moduls zu einer Datei zusammen (Unity-Build).
 * Hilfsfunktionen im anonymen Namespace oder mit "static" sind dann nicht mehr pro Datei privat:
 * Zwei Dateien mit derselben Funktion ToJsonArray ergeben "hat bereits einen Funktionsrumpf".
 * Ein normaler Compiler, der jede Datei einzeln übersetzt, sieht das nie. Darum diese Prüfung.
 *
 * Reine Textanalyse, braucht keinen Compiler und läuft unter Windows, macOS und Linux gleich.
 */

/** Entfernt Kommentare, String- und Zeichenliterale, damit Klammern darin nicht mitgezählt werden. */
export function stripCpp(source) {
  let out = '';
  let i = 0;
  const n = source.length;
  while (i < n) {
    const c = source[i];
    const d = source[i + 1];
    if (c === '/' && d === '/') {
      while (i < n && source[i] !== '\n') i++;
    } else if (c === '/' && d === '*') {
      i += 2;
      while (i < n && !(source[i] === '*' && source[i + 1] === '/')) {
        if (source[i] === '\n') out += '\n';
        i++;
      }
      i += 2;
    } else if (c === '"' || c === "'") {
      // R"(...)" kommt im Plugin und in den Presets nicht vor
      i++;
      while (i < n && source[i] !== c) {
        if (source[i] === '\\') i++;
        i++;
      }
      i++;
      out += c === '"' ? '""' : "' '";
    } else {
      out += c;
      i++;
    }
  }
  return out;
}

const KEYWORDS = new Set(['if', 'for', 'while', 'switch', 'return', 'sizeof', 'decltype', 'catch', 'static_assert', 'alignof', 'noexcept', 'TEXT']);

/**
 * Sammelt die Namen, die nur innerhalb ihrer Datei sichtbar sein sollen:
 * Funktionen, Variablen und Typen direkt im anonymen Namespace sowie "static"-Definitionen auf Dateiebene.
 * Liefert Map Name -> Zeilennummer.
 */
export function fileLocalNames(source) {
  const text = stripCpp(source);
  const names = new Map();
  // Klammerstapel: 'anon' für "namespace {", 'ns' für benannte Namespaces, '{' für alles andere
  const stack = [];
  let line = 1;
  let stmt = '';
  let stmtLine = 1;

  const scope = () => {
    // Dateiebene oder benannter Namespace (außer innerhalb des anonymen)
    const inAnon = stack.includes('anon');
    const top = stack.length === 0 || stack.every((s) => s === 'ns' || s === 'anon');
    return { top, inAnon };
  };

  const record = (raw) => {
    const s = raw.replace(/\s+/g, ' ').trim();
    if (!s || s.startsWith('#')) return;
    const { top, inAnon } = scope();
    if (!top) return;
    const isStatic = /^(template ?<[^>]*> ?)?static\b/.test(s) || /^(constexpr|inline) static\b/.test(s);
    if (!inAnon && !isStatic) return;
    // Typen im anonymen Namespace: struct/class/enum Name
    const type = inAnon && s.match(/^(?:template ?<[^>]*> ?)?(?:struct|class|enum(?: class)?) (\w+)/);
    if (type) {
      if (!names.has(type[1])) names.set(type[1], stmtLine);
      return;
    }
    if (/^(using|typedef|namespace|extern)\b/.test(s)) return;
    // Funktion: letzter Bezeichner vor der ersten "(" auf oberster Ebene
    const paren = s.indexOf('(');
    const eq = s.indexOf('=');
    const brace = s.indexOf('{');
    let name;
    if (paren >= 0 && (eq < 0 || paren < eq) && (brace < 0 || paren < brace)) {
      const m = s.slice(0, paren).match(/(\w+)\s*$/);
      name = m?.[1];
    } else {
      // Variable: "static Typ Name = ..." oder "static Typ Name{...}" oder "static Typ Name;"
      const end = [eq, brace].filter((x) => x >= 0).reduce((a, b) => Math.min(a, b), s.length);
      const m = s.slice(0, end).replace(/;$/, '').match(/(\w+)\s*(\[[^\]]*\])?\s*$/);
      name = m?.[1];
    }
    if (!name || KEYWORDS.has(name) || /^(static|const|constexpr|inline|void|int32|bool|float|auto)$/.test(name)) return;
    if (!names.has(name)) names.set(name, stmtLine);
  };

  for (let i = 0; i < text.length; i++) {
    const c = text[i];
    if (c === '\n') {
      line++;
      // Präprozessorzeilen sind eigene Anweisungen
      if (/^\s*#/.test(stmt.split('\n').pop() ?? '')) {
        stmt = stmt.replace(/[^\n]*$/, '');
      }
      stmt += '\n';
      continue;
    }
    if (!stmt.trim()) stmtLine = line;
    if (c === '{') {
      const head = stmt.replace(/\s+/g, ' ').trim();
      if (/(^|\s)namespace$/.test(head)) {
        stack.push('anon');
      } else if (/(^|\s)namespace [\w:]+$/.test(head)) {
        stack.push('ns');
      } else {
        record(head);
        stack.push('{');
      }
      stmt = '';
    } else if (c === '}') {
      stack.pop();
      stmt = '';
    } else if (c === ';') {
      record(stmt + ';');
      stmt = '';
    } else {
      stmt += c;
    }
  }
  return names;
}

/**
 * files: [{ path, content }], alle .cpp-Dateien EINES Moduls.
 * Liefert [{ name, files: [{ path, line }] }] für jeden Namen, der in mehr als einer Datei vorkommt.
 */
export function findUnityCollisions(files) {
  const seen = new Map();
  for (const f of files) {
    if (!f.path.endsWith('.cpp')) continue;
    for (const [name, line] of fileLocalNames(f.content)) {
      if (!seen.has(name)) seen.set(name, []);
      seen.get(name).push({ path: f.path, line });
    }
  }
  return [...seen.entries()]
    .filter(([, where]) => where.length > 1)
    .map(([name, where]) => ({ name, files: where }))
    .sort((a, b) => a.name.localeCompare(b.name));
}

/** Gruppiert Dateipfade nach Modul: der Ordner direkt unter "Source/". Pfade mit "/" oder "\\". */
export function groupByModule(files) {
  const groups = new Map();
  for (const f of files) {
    const parts = f.path.split(/[\\/]/);
    const i = parts.lastIndexOf('Source');
    const mod = i >= 0 && parts[i + 1] ? parts[i + 1] : '(root)';
    if (!groups.has(mod)) groups.set(mod, []);
    groups.get(mod).push(f);
  }
  return groups;
}

/** Zählt die Argumente eines Aufrufs ab der öffnenden Klammer; Klammern in Argumenten werden übersprungen. */
function countArgs(text, open) {
  let depth = 0;
  let args = 0;
  let any = false;
  for (let i = open; i < text.length; i++) {
    const c = text[i];
    if (c === '(' || c === '[' || c === '{') {
      depth++;
      if (depth === 1) continue;
    } else if (c === ')' || c === ']' || c === '}') {
      depth--;
      if (depth === 0) return any ? args + 1 : 0;
    } else if (c === ',' && depth === 1) {
      args++;
      continue;
    }
    if (depth >= 1 && !/\s/.test(c)) any = true;
  }
  return -1;
}

/** Findet FJsonObject-Setter mit zu wenigen Argumenten. */
export function findJsonSetterArity(path, source) {
  const text = stripCpp(source);
  const problems = [];
  const re = /(?:->|\.)\s*(Set(?:Array|Object|String|Number|Bool|Field)Field|SetField)\s*\(/g;
  let m;
  while ((m = re.exec(text))) {
    const n = countArgs(text, m.index + m[0].length - 1);
    if (n >= 0 && n < 2) {
      const line = text.slice(0, m.index).split('\n').length;
      problems.push(`  ${path}:${line}: ${m[1]} mit ${n} Argument(en) aufgerufen, nötig sind Feldname und Wert`);
    }
  }
  return problems;
}

export function formatCollisions(collisions) {
  return collisions
    .map((c) => `  ${c.name}: ${c.files.map((f) => `${f.path}:${f.line}`).join(', ')}`)
    .join('\n');
}
