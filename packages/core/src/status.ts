import type { ClassGraph } from './graph.js';
import { GENERATED_DIR, SHARED_HEADER } from './generator.js';
import type { PlanAction } from './plan.js';
import { classNames } from './names.js';
import type { Catalog, ClassStamp, GeneratedFile, GenerateResult, Project, Workspace, WorkspaceCppClass, WrittenState } from './types.js';
import { TOOL_VERSION } from './version.js';

/**
 * Projektübersicht: welche Klasse ist im Projekt aktuell, welche veraltet und warum.
 *
 * Zwei Quellen: der Vermerk `written` in der .bcsproj (mit welchem Stand zuletzt geschrieben wurde, liefert die
 * Gründe, geht auch ohne Editor) und der Plan des Plugins (was wirklich auf der Platte liegt).
 */
export type ClassState =
  /** Im Projekt aktuell. */
  | 'current'
  /** Im Projekt älter als das, was das Tool jetzt erzeugen würde. */
  | 'outdated'
  /** Noch nie ins Projekt geschrieben, oder die Dateien fehlen dort. */
  | 'new'
  /** Ohne Vermerk und ohne Prüfung im Projekt nicht bekannt. */
  | 'unknown'
  /** Lässt sich nicht erzeugen, z. B. weil das Preset fehlt. */
  | 'error';

export interface ClassStatus {
  name: string;
  state: ClassState;
  /** Gründe in Worten, z. B. „Preset Turmsystem v3 → v4“. */
  reasons: string[];
  /** Erzeugte Dateien wurden von Hand geändert und bleiben beim Aktualisieren, wenn man es nicht anders wählt. */
  handEdited?: boolean;
}

/** Was eine Prüfung im Projekt (generate.plan) für die Dateien einer Klasse ergeben hat. */
export interface DiskState {
  /** Klassenname → Zustand der Dateien, die dem Tool gehören. */
  classes: Record<string, { missing: number; outdated: number; handEdited: number; unchanged: number }>;
  /** Zustand der gemeinsamen Typen-Datei, wenn es sie gibt. */
  shared: 'missing' | 'outdated' | 'handEdited' | 'unchanged' | null;
}

export const SHARED_FILE = `${GENERATED_DIR}/${SHARED_HEADER}.h`;

function label(catalog: Catalog, id: string): string {
  return catalog.featureById.get(id)?.label ?? id;
}

/** Vergleicht den Fingerabdruck beim letzten Schreiben mit dem jetzigen und nennt die Unterschiede. */
export function stampReasons(catalog: Catalog, before: ClassStamp, now: ClassStamp): string[] {
  if (before.input === now.input) return [];
  const reasons: string[] = [];
  if (before.tool !== now.tool) reasons.push(`Generator ${before.tool} → ${now.tool}`);
  const presetLabel = catalog.presetById.get(now.preset.id)?.label ?? now.preset.id;
  if (before.preset.id !== now.preset.id) reasons.push(`Preset gewechselt: ${catalog.presetById.get(before.preset.id)?.label ?? before.preset.id} → ${presetLabel}`);
  else if (before.preset.version !== now.preset.version) reasons.push(`Preset ${presetLabel} v${before.preset.version} → v${now.preset.version}`);
  for (const [id, v] of Object.entries(now.features)) {
    const old = before.features[id];
    if (old === undefined) reasons.push(`Baustein ${label(catalog, id)} neu dabei`);
    else if (old !== v) reasons.push(`Baustein ${label(catalog, id)} v${old} → v${v}`);
  }
  for (const id of Object.keys(before.features)) {
    if (!(id in now.features)) reasons.push(`Baustein ${label(catalog, id)} entfernt`);
  }
  if (before.settings !== now.settings) reasons.push('Einstellungen geändert');
  if (before.source !== now.source) reasons.push(now.source ? 'Gelesene Quelle oder ihre Werte geändert' : 'Liest keine Quelle mehr');
  if (!reasons.length) reasons.push('Eingabe geändert');
  return reasons;
}

/** Status jeder Klasse allein aus dem Vermerk in der .bcsproj, ohne Blick ins Projekt. */
export function recordedStatus(catalog: Catalog, project: Project, result: GenerateResult): ClassStatus[] {
  const written = project.written;
  return project.classes.map((spec): ClassStatus => {
    const now = result.stamps?.[spec.name];
    if (!now) return { name: spec.name, state: 'error', reasons: [catalog.presetById.has(spec.preset) ? 'Lässt sich nicht erzeugen.' : `Preset ${spec.preset} gibt es nicht.`] };
    if (!written) return { name: spec.name, state: 'unknown', reasons: ['Kein Vermerk, mit welchem Stand geschrieben wurde. Die Prüfung im Projekt zeigt es.'] };
    const before = written.classes[spec.name];
    if (!before) return { name: spec.name, state: 'new', reasons: ['Noch nicht ins Projekt geschrieben.'] };
    const reasons = stampReasons(catalog, before, now);
    return { name: spec.name, state: reasons.length ? 'outdated' : 'current', reasons };
  });
}

/** Fasst die Aktionen eines Plans pro Klasse zusammen. `files` sind die geplanten Dateien, in derselben Reihenfolge. */
export function diskState(files: Pick<GeneratedFile, 'path' | 'owner' | 'className'>[], actions: PlanAction[]): DiskState {
  const state: DiskState = { classes: {}, shared: null };
  files.forEach((file, i) => {
    const a = actions[i];
    if (!a || file.owner !== 'tool') return;
    if (a.kind !== 'createFile' && a.kind !== 'overwriteFile' && a.kind !== 'skipFile') return;
    const kind = a.kind === 'createFile' ? 'missing' : a.kind === 'overwriteFile' ? 'outdated' : a.reason === 'handEdited' || a.reason === 'foreign' ? 'handEdited' : 'unchanged';
    if (!file.className) {
      if (file.path === SHARED_FILE || file.path.endsWith(`/${SHARED_FILE}`)) state.shared = kind;
      return;
    }
    const c = (state.classes[file.className] ??= { missing: 0, outdated: 0, handEdited: 0, unchanged: 0 });
    c[kind]++;
  });
  return state;
}

/** Status aus Vermerk und Prüfung im Projekt. Die Platte gewinnt, der Vermerk liefert die Gründe. */
export function mergeStatus(recorded: ClassStatus[], disk: DiskState | null): ClassStatus[] {
  if (!disk) return recorded;
  return recorded.map((r): ClassStatus => {
    if (r.state === 'error') return r;
    const d = disk.classes[r.name];
    if (!d) return r;
    const handEdited = d.handEdited > 0 ? { handEdited: true } : {};
    if (d.missing > 0 && d.unchanged + d.outdated + d.handEdited === 0) return { name: r.name, state: 'new', reasons: ['Noch nicht im Projekt.'], ...handEdited };
    if (d.missing > 0 || d.outdated > 0) {
      const reasons = r.state === 'outdated' ? [...r.reasons] : [];
      if (d.missing > 0) reasons.push(`${d.missing} ${d.missing === 1 ? 'Datei fehlt' : 'Dateien fehlen'} im Projekt`);
      if (!reasons.length) reasons.push(`${d.outdated} ${d.outdated === 1 ? 'Datei weicht' : 'Dateien weichen'} vom jetzigen Stand ab`);
      return { name: r.name, state: 'outdated', reasons, ...handEdited };
    }
    if (d.handEdited > 0) return { name: r.name, state: 'current', reasons: ['Von Hand geänderte Dateien, das Tool lässt sie stehen.'], ...handEdited };
    return { name: r.name, state: 'current', reasons: [] };
  });
}

export interface UpdateGroup {
  /** Alle Klassen, die zusammen aktualisiert werden, in der Reihenfolge des Arbeitsstands. */
  names: string[];
  /** Klassen, die nicht gewählt waren, aber mit müssen, und warum. */
  added: { name: string; because: string }[];
}

/**
 * Welche Klassen mit aktualisiert werden müssen, damit das Projekt danach kompiliert.
 * Mit muss jede veraltete Klasse, die Werte einer gewählten liest oder deren Werte eine gewählte liest,
 * und weiter so. Ändert sich die gemeinsame Typen-Datei, müssen alle veralteten Klassen mit, die dort Typen haben.
 */
export function updateGroup(project: Project, graph: ClassGraph, status: ClassStatus[], selection: string[], options: { sharedChanged?: boolean } = {}): UpdateGroup {
  const pending = new Set(status.filter((s) => s.state === 'outdated' || s.state === 'new').map((s) => s.name));
  const chosen = new Set(selection);
  const added = new Map<string, string>();
  const queue = [...selection];
  const take = (name: string, because: string) => {
    if (chosen.has(name) || !pending.has(name)) return;
    chosen.add(name);
    added.set(name, because);
    queue.push(name);
  };
  const run = () => {
    while (queue.length) {
      const name = queue.shift()!;
      for (const e of graph.edges) {
        const from = e.from.replace(/^gen:/, '');
        const to = e.to.replace(/^gen:/, '');
        if (!e.from.startsWith('gen:')) continue;
        if (from === name) take(to, `liest Werte von ${name}`);
        if (to === name) take(from, `${name} liest Werte von dieser Klasse`);
      }
    }
  };
  run();
  if (options.sharedChanged) {
    const providers = new Set(graph.nodes.filter((n) => n.kind === 'generated' && n.outputs.length > 0).map((n) => n.id.replace(/^gen:/, '')));
    for (const name of providers) take(name, 'hat Typen in der gemeinsamen Typen-Datei, die sich ändert');
    run();
  }
  return {
    names: project.classes.map((c) => c.name).filter((n) => chosen.has(n)),
    added: [...added].map(([name, because]) => ({ name, because })),
  };
}

/** Trägt ein, dass diese Klassen jetzt mit dem aktuellen Stand im Projekt liegen. */
export function markWritten(project: Project, result: GenerateResult, names: string[]): WrittenState {
  const classes: Record<string, ClassStamp> = {};
  const keep = new Set(project.classes.map((c) => c.name));
  for (const [name, stamp] of Object.entries(project.written?.classes ?? {})) if (keep.has(name)) classes[name] = stamp;
  for (const name of names) {
    const stamp = result.stamps?.[name];
    if (stamp) classes[name] = stamp;
  }
  return { tool: TOOL_VERSION, classes };
}

export interface MergeResult {
  project: Project;
  /** Klassen, die aus `from` neu dazukamen. */
  added: string[];
  /** Klassen, die durch die Fassung aus `from` ersetzt wurden (nur bei `replace`). */
  replaced: string[];
}

/**
 * Führt zwei Arbeitsstände zusammen, damit Klassen nicht verloren gehen, wenn nur ein Teil des Projekts geschrieben wird.
 * `keep`: Klassen aus `into` bleiben, aus `from` kommen nur die dazu, die es in `into` noch nicht gibt.
 * `replace`: Klassen aus `from` ersetzen gleichnamige in `into`.
 * Modul und Ordner kommen aus `into`. Vermerke (`written`) wandern mit ihrer Klasse.
 */
export function mergeProjects(into: Project, from: Project, mode: 'keep' | 'replace'): MergeResult {
  const classes = [...into.classes];
  const stamps: Record<string, ClassStamp> = { ...(into.written?.classes ?? {}) };
  const added: string[] = [];
  const replaced: string[] = [];
  for (const spec of from.classes) {
    const i = classes.findIndex((c) => c.name === spec.name);
    const stamp = from.written?.classes[spec.name];
    if (i < 0) {
      classes.push(spec);
      added.push(spec.name);
    } else if (mode === 'replace') {
      classes[i] = spec;
      replaced.push(spec.name);
      delete stamps[spec.name];
    } else continue;
    if (stamp) stamps[spec.name] = stamp;
  }
  const folder = into.folder ?? from.folder;
  const hasStamps = Object.keys(stamps).length > 0 || !!into.written;
  const project: Project = {
    ...into,
    ...(folder ? { folder } : {}),
    classes,
    ...(hasStamps ? { written: { tool: into.written?.tool ?? from.written?.tool ?? TOOL_VERSION, classes: stamps } } : {}),
  };
  return { project, added, replaced };
}

/** Eigene Klassen im Projekt, die das Tool angelegt hat, die aber im Arbeitsstand fehlen. */
export function untrackedClasses(project: Project, workspace: Workspace | null | undefined): WorkspaceCppClass[] {
  const known = new Set(project.classes.map((c) => classNames(c.name, c.baseType).user));
  return (workspace?.cppClasses ?? []).filter((c) => c.bcsOwned && !known.has(c.name));
}
