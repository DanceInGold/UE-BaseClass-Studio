import type { CatalogFile, ClassSpec, FeatureChange, Project, Workspace, WrittenState } from '@bcs/core';
import { sampleProject, sampleWorkspace } from './data';

export type Step = 'class' | 'features' | 'interfaces' | 'placement' | 'code' | 'write';
/** Hauptbereich: die Schritte der gewählten Klasse, der Graph aller Klassen (FR-S07), die Projektübersicht oder die Weltkarte. */
export type View = 'steps' | 'graph' | 'overview' | 'world' | 'living';
/** Was die Projektübersicht beim Öffnen gleich tun soll: nur im Projekt prüfen oder auch das Aktualisieren vorbereiten. */
export type OverviewRequest = 'check' | 'update';
export const STEPS: { id: Step; label: string; hint: string }[] = [
  { id: 'class', label: 'Klasse', hint: 'Name, Preset und Grundtyp' },
  { id: 'features', label: 'Funktionen', hint: 'An- und abschalten, Parameter' },
  { id: 'interfaces', label: 'Schnittstellen', hint: 'Ausgaben, Werte lesen, Entscheidung' },
  { id: 'placement', label: 'Platzierung', hint: 'Zielordner und Blueprints' },
  { id: 'code', label: 'Code', hint: 'Dateien prüfen, kopieren, exportieren' },
  { id: 'write', label: 'Schreiben', hint: 'Ins Unreal-Projekt schreiben' },
];

export interface Toast {
  id: number;
  kind: 'info' | 'warn' | 'error';
  text: string;
}

export interface AppState {
  project: Project;
  selected: number;
  step: Step;
  view: View;
  toasts: Toast[];
  extraPresets: CatalogFile[];
  workspace: Workspace | null;
  workspaceName: string;
  showPreview: boolean;
  overviewRequest: OverviewRequest | null;
}

export type Action =
  | { type: 'select'; index: number }
  | { type: 'step'; step: Step }
  | { type: 'view'; view: View }
  | { type: 'addClass'; spec: ClassSpec }
  /** Mehrere Klassen auf einmal, z. B. Terminal mit Standardinhalten. Auswahl und Schritt bleiben. */
  | { type: 'addClasses'; specs: ClassSpec[] }
  | { type: 'removeClass'; index: number }
  | { type: 'updateClass'; index: number; spec: ClassSpec; changes?: FeatureChange[]; labels?: Record<string, string> }
  | { type: 'setModule'; module: string }
  | { type: 'setFolder'; folder: string }
  | { type: 'loadProject'; project: Project }
  | { type: 'markWritten'; written: WrittenState }
  /** Arbeitsstand ersetzen, ohne Auswahl und Schritt zurückzusetzen (z. B. nach dem Zusammenführen mit der Datei im Projekt). */
  | { type: 'mergeProject'; project: Project }
  | { type: 'openOverview'; request: OverviewRequest | null }
  | { type: 'loadWorkspace'; workspace: Workspace | null; name: string }
  | { type: 'addPresets'; files: CatalogFile[] }
  | { type: 'toast'; kind: Toast['kind']; text: string }
  | { type: 'dismiss'; id: number }
  | { type: 'togglePreview' };

const STORAGE_KEY = 'bcs.project.v1';
let toastId = 1;

export function initialState(): AppState {
  let project = sampleProject;
  try {
    const saved = localStorage.getItem(STORAGE_KEY);
    if (saved) {
      const parsed = JSON.parse(saved) as Project;
      if (parsed.format === 'bcsproj' && Array.isArray(parsed.classes)) project = parsed;
    }
  } catch {
    // kaputter Speicherstand: Beispiel nehmen
  }
  return {
    project,
    selected: 0,
    step: 'class',
    view: 'steps',
    toasts: [],
    extraPresets: [],
    workspace: sampleWorkspace,
    workspaceName: 'Beispiel: SpaceGame',
    showPreview: true,
    overviewRequest: null,
  };
}

export function persist(project: Project): void {
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(project));
  } catch {
    // Speicher voll oder gesperrt: still weiter
  }
}

function pushToasts(state: AppState, items: Omit<Toast, 'id'>[]): Toast[] {
  return [...state.toasts, ...items.map((t) => ({ ...t, id: toastId++ }))].slice(-4);
}

export function reducer(state: AppState, action: Action): AppState {
  switch (action.type) {
    case 'select':
      return { ...state, view: 'steps', selected: Math.max(0, Math.min(action.index, state.project.classes.length - 1)) };
    case 'step':
      return { ...state, view: 'steps', step: action.step };
    case 'view':
      return { ...state, view: action.view };
    case 'addClass': {
      const classes = [...state.project.classes, action.spec];
      return { ...state, project: { ...state.project, classes }, selected: classes.length - 1, step: 'class', view: 'steps' };
    }
    case 'addClasses':
      return { ...state, project: { ...state.project, classes: [...state.project.classes, ...action.specs] } };
    case 'removeClass': {
      const classes = state.project.classes.filter((_, i) => i !== action.index);
      return { ...state, project: { ...state.project, classes }, selected: Math.max(0, Math.min(state.selected, classes.length - 1)) };
    }
    case 'updateClass': {
      const classes = state.project.classes.map((c, i) => (i === action.index ? action.spec : c));
      const notes = (action.changes ?? [])
        .filter((c) => c.reason !== 'Eingeschaltet.' && c.reason !== 'Ausgeschaltet.')
        .map((c) => ({
          kind: 'info' as const,
          text: `${action.labels?.[c.featureId] ?? c.featureId} ${c.action === 'enabled' ? 'mit eingeschaltet' : 'mit ausgeschaltet'}: ${c.reason}`,
        }));
      return { ...state, project: { ...state.project, classes }, toasts: notes.length ? pushToasts(state, notes) : state.toasts };
    }
    case 'setModule':
      return { ...state, project: { ...state.project, module: action.module } };
    case 'setFolder': {
      const { folder: _old, ...rest } = state.project;
      return { ...state, project: action.folder ? { ...rest, folder: action.folder } : rest };
    }
    case 'loadProject':
      return { ...state, project: action.project, selected: 0, step: 'class' };
    case 'markWritten':
      return { ...state, project: { ...state.project, written: action.written } };
    case 'mergeProject':
      return { ...state, project: action.project };
    case 'openOverview':
      return { ...state, view: 'overview', overviewRequest: action.request };
    case 'loadWorkspace':
      return { ...state, workspace: action.workspace, workspaceName: action.name };
    case 'addPresets':
      return { ...state, extraPresets: [...state.extraPresets, ...action.files] };
    case 'toast':
      return { ...state, toasts: pushToasts(state, [{ kind: action.kind, text: action.text }]) };
    case 'dismiss':
      return { ...state, toasts: state.toasts.filter((t) => t.id !== action.id) };
    case 'togglePreview':
      return { ...state, showPreview: !state.showPreview };
  }
}
