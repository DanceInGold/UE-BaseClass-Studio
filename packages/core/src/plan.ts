import { inspectContent } from './stamp.js';
import type { GeneratedFile } from './types.js';

/**
 * Plan fürs Schreiben ins Projekt (FR-E05): reine Funktion, ändert nichts. Das Mock-Plugin benutzt sie
 * direkt, das Unreal-Plugin bildet dieselben Regeln in C++ nach.
 */
export interface WriteTarget {
  /** Modul des Projekts, z. B. `SpaceGame`. Die Dateien landen unter `Source/<Modul>/`. */
  module: string;
  /** Unterordner im Modul, mit `/`, z. B. `Systems`. Leer heißt direkt im Modulordner. */
  folder: string;
}

export type SkipReason =
  /** Datei gehört dem Nutzer und existiert schon. */
  | 'userOwned'
  /** Inhalt ist schon aktuell. */
  | 'unchanged'
  /** Erzeugte Datei wurde von Hand geändert und soll bleiben. */
  | 'handEdited'
  /** Am Zielort liegt eine Datei, die nicht vom Tool stammt. */
  | 'foreign';

export type PlanAction =
  | { kind: 'createFile'; path: string }
  | { kind: 'overwriteFile'; path: string; handEdited: boolean }
  | { kind: 'skipFile'; path: string; reason: SkipReason }
  /** Datei einer ersetzten Klasse: wird nach `backup` verschoben, nicht gelöscht (replace.ts). */
  | { kind: 'removeFile'; path: string; backup: string }
  /** Core Redirect in `Config/DefaultEngine.ini`, damit Blueprints die neue Klasse finden. */
  | { kind: 'addRedirect'; path: string; from: string; to: string };

export interface PlanOptions {
  /** Was mit erzeugten Dateien passiert, die von Hand geändert wurden. Standard: behalten. */
  handEdited?: 'keep' | 'overwrite';
}

export interface FilePlan {
  actions: PlanAction[];
  /** Ein neuer oder geänderter Header braucht einen vollen Build mit geschlossenem Editor. */
  needsFullBuild: boolean;
}

export const SEGMENT = /^[A-Za-z0-9_][A-Za-z0-9_.-]*$/;

/** Prüft Modul und Ordner und liefert den Zielordner relativ zum Projekt, z. B. `Source/SpaceGame/Systems`. */
export function targetDir(target: WriteTarget): string {
  if (!/^[A-Za-z][A-Za-z0-9_]*$/.test(target.module)) throw new Error(`Ungültiger Modulname: "${target.module}".`);
  const parts = target.folder.replace(/\/$/, '').split('/').filter((p, i, all) => !(p === '' && all.length === 1));
  for (const p of parts) {
    if (!SEGMENT.test(p) || p.includes('..')) throw new Error(`Ungültiger Ordner: "${target.folder}". Erlaubt sind Buchstaben, Ziffern, _, - und Punkte, getrennt mit /.`);
  }
  return ['Source', target.module, ...parts].join('/');
}

/** Pfad einer erzeugten Datei relativ zum Projektordner. */
export function projectPath(target: WriteTarget, file: Pick<GeneratedFile, 'path'>): string {
  const parts = file.path.split('/');
  if (parts.some((p) => !SEGMENT.test(p) || p.includes('..'))) throw new Error(`Ungültiger Dateipfad: "${file.path}".`);
  return `${targetDir(target)}/${file.path}`;
}

/**
 * Vergleicht die erzeugten Dateien mit dem, was schon im Projekt liegt.
 * `read` liefert den Inhalt einer Datei (Pfad relativ zum Projektordner) oder `undefined`, wenn sie fehlt.
 */
export function planFiles(files: GeneratedFile[], target: WriteTarget, read: (path: string) => string | undefined, options: PlanOptions = {}): FilePlan {
  return planAt(files.map((f) => ({ ...f, path: projectPath(target, f) })), read, options);
}

/** Wie `planFiles`, aber die Pfade der Dateien gelten schon so, wie `read` sie versteht. */
export function planAt(files: Pick<GeneratedFile, 'path' | 'content' | 'owner'>[], read: (path: string) => string | undefined, options: PlanOptions = {}): FilePlan {
  const actions: PlanAction[] = [];
  for (const file of files) {
    const path = file.path;
    const existing = read(path);
    if (existing === undefined) {
      actions.push({ kind: 'createFile', path });
      continue;
    }
    if (file.owner === 'user') {
      actions.push({ kind: 'skipFile', path, reason: 'userOwned' });
      continue;
    }
    if (existing.replace(/\r\n/g, '\n') === file.content) {
      actions.push({ kind: 'skipFile', path, reason: 'unchanged' });
      continue;
    }
    const origin = inspectContent(existing);
    if (origin === 'tool') {
      actions.push({ kind: 'overwriteFile', path, handEdited: false });
    } else if (options.handEdited === 'overwrite' && origin === 'tool-edited') {
      actions.push({ kind: 'overwriteFile', path, handEdited: true });
    } else {
      // Fremde Dateien und Dateien des Nutzers überschreibt das Tool nie, auch nicht auf Wunsch.
      actions.push({ kind: 'skipFile', path, reason: origin === 'tool-edited' ? 'handEdited' : origin === 'user' ? 'userOwned' : 'foreign' });
    }
  }
  const needsFullBuild = actions.some((a) => a.kind === 'createFile' || (a.kind === 'overwriteFile' && a.path.endsWith('.h')));
  return { actions, needsFullBuild };
}
