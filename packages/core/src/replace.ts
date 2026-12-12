import { planAt, projectPath, SEGMENT, type FilePlan, type PlanAction, type PlanOptions, type WriteTarget } from './plan.js';
import { inspectContent } from './stamp.js';
import { classNames } from './names.js';
import type { ClassSpec, GeneratedFile, Replacement, Workspace } from './types.js';

/**
 * Vorhandene Klassen ersetzen, die im Projekt schon verwendet werden (z. B. als Component in Blueprints).
 *
 * Ablauf beim Schreiben:
 * 1. Die Dateien der alten Klasse (Header, .cpp und, falls sie vom Tool stammt, ihre Base unter `Generated/`)
 *    werden nach `Saved/BaseClassStudio/Replaced/<Zeitpunkt>/` verschoben. Gelöscht wird nichts.
 * 2. Die neuen Dateien werden geschrieben. Liegt eine neue Datei genau dort, wo eine alte lag, wird sie neu angelegt.
 * 3. Heißt die neue Klasse anders oder liegt sie in einem anderen Modul, kommt ein Core Redirect nach
 *    `Config/DefaultEngine.ini`. Blueprints, die die alte Klasse verwenden, laden dann die neue,
 *    Werte gleichnamiger Properties bleiben erhalten.
 *
 * Reine Funktionen. Das Mock-Plugin benutzt sie direkt, das Unreal-Plugin bildet sie in C++ nach (BcsFilePlan.cpp).
 */

export const REDIRECT_INI = 'Config/DefaultEngine.ini';
export const BACKUP_ROOT = 'Saved/BaseClassStudio/Replaced';
const SECTION = '[CoreRedirects]';

/** `UShipMover` im Modul `SpaceGame` → `/Script/SpaceGame.ShipMover` (Unreal schreibt Klassenpfade ohne Präfix). */
export function scriptPath(module: string, cppName: string): string {
  return `/Script/${module}.${cppName.replace(/^[AU]/, '')}`;
}

export function needsRedirect(r: Replacement): boolean {
  return scriptPath(r.oldModule, r.oldClass) !== scriptPath(r.newModule, r.newClass);
}

export function redirectLine(from: string, to: string): string {
  return `+ClassRedirects=(OldName="${from}",NewName="${to}")`;
}

/** Ordner für die Sicherung, z. B. `Saved/BaseClassStudio/Replaced/20261211-013000`. */
export function backupDir(now: Date): string {
  const p = (n: number) => String(n).padStart(2, '0');
  return `${BACKUP_ROOT}/${now.getFullYear()}${p(now.getMonth() + 1)}${p(now.getDate())}-${p(now.getHours())}${p(now.getMinutes())}${p(now.getSeconds())}`;
}

const REDIRECT = /^\+ClassRedirects=\(OldName="([^"]*)",NewName="([^"]*)"\)\s*$/;

/**
 * Trägt Class Redirects in den Abschnitt `[CoreRedirects]` ein. Fehlt er, kommt er ans Ende.
 * Zeigt ein älterer Redirect auf die alte Klasse (A→B, jetzt B→C), wird er auf die neue umgebogen (A→C),
 * weil Unreal Redirects nicht verkettet. Zeilenenden der Datei bleiben, wie sie sind.
 */
export function addRedirects(ini: string | undefined, redirects: { from: string; to: string }[]): string {
  const text = ini ?? '';
  const eol = text.includes('\r\n') ? '\r\n' : '\n';
  const lines = text.length ? text.split(/\r?\n/) : [];
  if (lines.length && lines[lines.length - 1] === '') lines.pop();

  for (const { from, to } of redirects) {
    let start = lines.findIndex((l) => l.trim() === SECTION);
    if (start < 0) {
      if (lines.length && lines[lines.length - 1]!.trim() !== '') lines.push('');
      lines.push(SECTION);
      start = lines.length - 1;
    }
    let end = lines.findIndex((l, i) => i > start && /^\s*\[/.test(l));
    if (end < 0) end = lines.length;
    let present = false;
    for (let i = start + 1; i < end; i++) {
      const m = REDIRECT.exec(lines[i]!);
      if (!m) continue;
      if (m[1] === from && m[2] === to) present = true;
      else if (m[2] === from && m[1] !== to) lines[i] = redirectLine(m[1]!, to);
    }
    if (present) continue;
    // Hinter den letzten Eintrag des Abschnitts, nicht hinter Leerzeilen vor dem nächsten.
    let at = end;
    while (at > start + 1 && lines[at - 1]!.trim() === '') at--;
    lines.splice(at, 0, redirectLine(from, to));
  }
  return lines.join(eol) + eol;
}

/** Wo die .cpp zu einem Header üblicherweise liegt: daneben oder unter `Private/` statt `Public/`/`Classes/`. */
export function sourceCandidates(header: string): string[] {
  const cpp = header.replace(/\.h$/, '.cpp');
  const out = [cpp];
  for (const from of ['/Public/', '/Classes/']) {
    if (cpp.includes(from)) out.push(cpp.replace(from, '/Private/'));
  }
  return out;
}

function checkSourcePath(path: string, module: string): void {
  const parts = path.split('/');
  if (parts[0] !== 'Source' || parts[1] !== module || parts.length < 3 || parts.some((p) => !SEGMENT.test(p) || p.includes('..')) || !/\.(h|cpp)$/.test(path)) {
    throw new Error(`Die Datei ${path} liegt nicht im Modul ${module}. Das Tool verschiebt nur Dateien unter Source/${module}/.`);
  }
}

const DECLARATION = /^\s*(UCLASS|USTRUCT|UENUM|UINTERFACE)\s*\(/gm;

export interface ReplaceOptions {
  /** Ordner für die Sicherung relativ zum Projekt, siehe `backupDir`. */
  backupDir: string;
  /** Sucht eine Datei mit diesem Namen unter `Source/<Modul>/`, falls die .cpp nicht neben dem Header liegt. */
  find?: (module: string, fileName: string) => string[];
}

export interface ReplacePlan {
  /** removeFile- und addRedirect-Aktionen. */
  actions: PlanAction[];
  /** Pfade, die verschoben werden. Für den Plan der neuen Dateien gelten sie als frei. */
  removed: Set<string>;
}

/** Plant das Ersetzen. Wirft einen Fehler mit Erklärung, wenn eine alte Klasse sich nicht sicher entfernen lässt. */
export function planReplacements(replacements: Replacement[], read: (path: string) => string | undefined, options: ReplaceOptions): ReplacePlan {
  const actions: PlanAction[] = [];
  const removed = new Set<string>();
  const remove = (path: string) => {
    if (removed.has(path)) return;
    removed.add(path);
    actions.push({ kind: 'removeFile', path, backup: `${options.backupDir}/${path}` });
  };
  const redirects: { from: string; to: string }[] = [];

  for (const r of replacements) {
    if (r.oldHeader) {
      const header = r.oldHeader;
      checkSourcePath(header, r.oldModule);
      const text = read(header);
      if (text !== undefined) {
        const bare = r.oldClass.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
        if (!new RegExp(`\\bclass\\s+(?:\\w+_API\\s+)?${bare}\\b`).test(text)) {
          throw new Error(`${header} enthält die Klasse ${r.oldClass} nicht (mehr). Bitte den Workspace neu laden.`);
        }
        const declarations = text.match(DECLARATION)?.length ?? 0;
        if (declarations > 1) {
          throw new Error(`${header} enthält außer ${r.oldClass} noch weitere Typen (${declarations} UCLASS/USTRUCT/UENUM). Das Tool verschiebt die Datei darum nicht. Bitte ${r.oldClass} vorher in eine eigene Datei verschieben oder von Hand entfernen.`);
        }
        remove(header);

        let source = sourceCandidates(header).find((p) => read(p) !== undefined);
        if (!source && options.find) {
          const name = header.slice(header.lastIndexOf('/') + 1).replace(/\.h$/, '.cpp');
          const found = options.find(r.oldModule, name);
          if (found.length === 1) source = found[0];
          else if (found.length > 1) throw new Error(`Zu ${header} gibt es mehrere ${name} (${found.join(', ')}). Bitte die richtige von Hand entfernen.`);
        }
        if (source && read(source) !== undefined) {
          checkSourcePath(source, r.oldModule);
          remove(source);
        }

        // Stammt die alte Klasse selbst vom Tool, gehört ihre Base mit dazu. Nur Dateien des Tools, nie fremde.
        if (inspectContent(text) === 'user') {
          const dir = header.slice(0, header.lastIndexOf('/'));
          for (const m of text.matchAll(/^#include "(Generated\/[A-Za-z0-9_]+Base)\.h"/gm)) {
            for (const ext of ['.h', '.cpp']) {
              const path = `${dir}/${m[1]}${ext}`;
              const content = read(path);
              if (content === undefined) continue;
              const origin = inspectContent(content);
              if (origin === 'tool' || origin === 'tool-edited') remove(path);
            }
          }
        }
      }
    }
    if (needsRedirect(r)) redirects.push({ from: scriptPath(r.oldModule, r.oldClass), to: scriptPath(r.newModule, r.newClass) });
  }

  if (redirects.length) {
    // Nur Redirects, die noch fehlen. Steht derselbe schon in der Datei, bleibt sie unberührt.
    let text = read(REDIRECT_INI);
    for (const x of redirects) {
      const next = addRedirects(text, [x]);
      if (next.replace(/\r\n/g, '\n').trimEnd() !== (text ?? '').replace(/\r\n/g, '\n').trimEnd()) actions.push({ kind: 'addRedirect', path: REDIRECT_INI, from: x.from, to: x.to });
      text = next;
    }
  }
  return { actions, removed };
}

export interface ReplaceWriteOptions extends PlanOptions, ReplaceOptions {
  replacements?: Replacement[];
}

/**
 * Wie `planFiles`, mit Ersetzen. Reihenfolge der Aktionen: erst verschieben, dann schreiben, dann Redirects.
 * In genau dieser Reihenfolge führen Mock und Plugin sie aus.
 */
export function planWrite(files: GeneratedFile[], target: WriteTarget, read: (path: string) => string | undefined, options: ReplaceWriteOptions): FilePlan {
  const rep = planReplacements(options.replacements ?? [], read, options);
  const placed = files.map((f) => ({ ...f, path: projectPath(target, f) }));
  const plan = planAt(placed, (path) => (rep.removed.has(path) ? undefined : read(path)), options);
  const removes = rep.actions.filter((a) => a.kind === 'removeFile');
  const redirects = rep.actions.filter((a) => a.kind === 'addRedirect');
  return { actions: [...removes, ...plan.actions, ...redirects], needsFullBuild: plan.needsFullBuild || removes.length > 0 || redirects.length > 0 };
}

/**
 * Für die App: Wird eine schon geschriebene eigene Klasse umbenannt oder bekommt sie einen anderen Grundtyp
 * (anderes Präfix), merkt sich die neue Fassung die alte unter `replaces`. Sonst blieben die alten Dateien liegen,
 * und der Build bräche an doppelten oder verwaisten Typen. Zurück auf den alten Namen hebt das wieder auf.
 */
export function trackReplacement(prev: ClassSpec, next: ClassSpec, workspace: Workspace | null | undefined): ClassSpec {
  const own = (cppName: string) => workspace?.cppClasses.some((c) => c.name === cppName && c.bcsOwned) ?? false;
  const prevUser = classNames(prev.name, prev.baseType).user;
  const nextUser = classNames(next.name, next.baseType).user;
  if (next.replaces === nextUser && own(nextUser)) {
    const { replaces: _drop, ...rest } = next;
    return rest;
  }
  if (!next.replaces && prevUser !== nextUser && own(prevUser)) return { ...next, replaces: prevUser };
  return next;
}
