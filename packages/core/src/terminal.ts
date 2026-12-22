/**
 * Schnellstart und Rastervorschau für das Terminal (Konzept Terminal, Schritt 4).
 *
 * Reine Funktionen ohne Oberfläche, damit App und Tests dieselbe Logik nutzen. Der Generator braucht dafür
 * nichts Neues: Jeder Inhalt ist eine normale Klasse mit dem Preset Terminal-Inhalt und genau einem Inhaltstyp.
 */
import { createClass, disableFeature, enableFeature } from './rules.js';
import type { Catalog, ClassSpec, Project } from './types.js';

/** Preset des Terminals und der Inhalte. */
export const TERMINAL_PRESET = 'terminal';
export const TERMINAL_CONTENT_PRESET = 'terminal_content';

/** Ein Inhaltstyp: Baustein, Name im Reiter (Label im generierten Code) und Klassenname für den Schnellstart. */
export interface TerminalContentType {
  feature: string;
  /** Name des Inhalts im Reiter, wie `Label` im generierten Code. */
  tab: string;
  label: string;
  className: string;
  /** Im Schnellstart vorausgewählt. */
  standard: boolean;
}

/** Alle Inhaltstypen in der Reihenfolge des Presets. Der erste ist der Standard des Presets Terminal-Inhalt. */
export const TERMINAL_CONTENT_TYPES: TerminalContentType[] = [
  { feature: 'tc_map', tab: 'Map', label: 'Kontaktkarte', className: 'TerminalMapContent', standard: true },
  { feature: 'tc_nav', tab: 'Navigation', label: 'Lageanzeige', className: 'TerminalNavContent', standard: true },
  { feature: 'tc_status', tab: 'Status', label: 'Live-Status', className: 'TerminalStatusContent', standard: true },
  // Vor der Kamerasicht: Die Steuerung enthält sie, der erste Treffer zählt (terminalContentType)
  { feature: 'tc_control', tab: 'Control', label: 'Steuerung mit der Maus', className: 'TerminalControlContent', standard: false },
  { feature: 'tc_camera', tab: 'Camera', label: 'Kamerasicht', className: 'TerminalCameraContent', standard: true },
  { feature: 'tc_values', tab: 'Values', label: 'Werteliste', className: 'TerminalValuesContent', standard: true },
  { feature: 'tc_gauges', tab: 'Gauges', label: 'Anzeigen (Drehung, Balken, Text, Lampe)', className: 'TerminalGaugesContent', standard: false },
  { feature: 'tc_queue', tab: 'Tasks', label: 'Aufgaben-Warteschlange', className: 'TerminalTasksContent', standard: false },
  { feature: 'tc_helm', tab: 'Helm', label: 'HELM', className: 'TerminalHelmContent', standard: false },
  { feature: 'tc_atc', tab: 'Tower', label: 'Tower (Flugverkehr)', className: 'TerminalTowerContent', standard: false },
  { feature: 'tc_aircraft', tab: 'Aircraft', label: 'Flugzeugliste mit Status', className: 'TerminalAircraftContent', standard: false },
];

/** Inhaltstyp einer Klasse, wenn sie ein Terminal-Inhalt ist. */
export function terminalContentType(spec: ClassSpec): TerminalContentType | undefined {
  if (spec.preset !== TERMINAL_CONTENT_PRESET) return undefined;
  return TERMINAL_CONTENT_TYPES.find((t) => spec.features[t.feature]);
}

/** Legt einen Inhalt an: Preset Terminal-Inhalt, Standardtyp aus, gewünschter Typ an. */
export function createTerminalContent(catalog: Catalog, feature: string, name: string): ClassSpec {
  let spec = createClass(catalog, TERMINAL_CONTENT_PRESET, name);
  for (const other of TERMINAL_CONTENT_TYPES) {
    if (other.feature !== feature && spec.features[other.feature]) spec = disableFeature(catalog, spec, other.feature).spec;
  }
  const on = enableFeature(catalog, spec, feature);
  if (on.blocked) throw new Error(`${name}: ${feature} lässt sich nicht einschalten: ${on.blocked}`);
  return on.spec;
}

export interface TerminalStarterResult {
  /** Neu anzulegende Klassen. */
  classes: ClassSpec[];
  /** Inhaltstypen, die das Projekt schon hat und deshalb nicht noch einmal angelegt werden. */
  skipped: TerminalContentType[];
}

/**
 * Klassen für „Terminal mit Standardinhalten“. Legt das Terminal an, wenn das Projekt noch keins hat, und je
 * gewähltem Typ einen Inhalt, den es im Projekt noch nicht gibt. Namen, die schon vergeben sind, bekommen eine Zahl.
 */
export function terminalStarterClasses(catalog: Catalog, project: Project, features: string[]): TerminalStarterResult {
  const taken = new Set(project.classes.map((c) => c.name));
  const unique = (base: string) => {
    let name = base;
    for (let i = 2; taken.has(name); i++) name = `${base}${i}`;
    taken.add(name);
    return name;
  };
  const classes: ClassSpec[] = [];
  const skipped: TerminalContentType[] = [];
  if (!project.classes.some((c) => c.preset === TERMINAL_PRESET)) classes.push(createClass(catalog, TERMINAL_PRESET, unique('TerminalWidget')));
  const existing = new Set(project.classes.map((c) => terminalContentType(c)?.feature).filter(Boolean));
  for (const type of TERMINAL_CONTENT_TYPES) {
    if (!features.includes(type.feature)) continue;
    if (existing.has(type.feature)) {
      skipped.push(type);
      continue;
    }
    classes.push(createTerminalContent(catalog, type.feature, unique(type.className)));
  }
  return { classes, skipped };
}

/** Standardpositionen des Terminals als Anteile der Fläche, wie `GetStandardAnchors` im Baustein tm_core. */
export const TERMINAL_SLOTS: Record<string, { minX: number; minY: number; maxX: number; maxY: number }> = {
  Full: { minX: 0, minY: 0, maxX: 1, maxY: 1 },
  Left: { minX: 0, minY: 0, maxX: 0.5, maxY: 1 },
  Right: { minX: 0.5, minY: 0, maxX: 1, maxY: 1 },
  Top: { minX: 0, minY: 0, maxX: 1, maxY: 0.5 },
  Bottom: { minX: 0, minY: 0.5, maxX: 1, maxY: 1 },
  TopLeft: { minX: 0, minY: 0, maxX: 0.5, maxY: 0.5 },
  TopRight: { minX: 0.5, minY: 0, maxX: 1, maxY: 0.5 },
  BottomLeft: { minX: 0, minY: 0.5, maxX: 0.5, maxY: 1 },
  BottomRight: { minX: 0.5, minY: 0.5, maxX: 1, maxY: 1 },
  Center: { minX: 0.25, minY: 0.25, maxX: 0.75, maxY: 0.75 },
};

/** Raster aus Standardpositionen, die sich nicht überlappen. */
export interface TerminalLayout {
  id: string;
  label: string;
  slots: string[];
}

export const TERMINAL_LAYOUTS: TerminalLayout[] = [
  { id: 'bigLeft', label: 'Groß links, zwei rechts', slots: ['Left', 'TopRight', 'BottomRight'] },
  { id: 'quad', label: '2 × 2', slots: ['TopLeft', 'TopRight', 'BottomLeft', 'BottomRight'] },
  { id: 'split', label: 'Links und rechts', slots: ['Left', 'Right'] },
  { id: 'stack', label: 'Oben und unten', slots: ['Top', 'Bottom'] },
  { id: 'full', label: 'Ein Fenster', slots: ['Full'] },
];

/** Ein Fenster des Vorschlags: so in `Windows` eintragen. */
export interface TerminalWindowPlan {
  slot: string;
  /** Klassennamen der Inhalte, der erste ist der Standard. */
  contents: string[];
  /** Reiter-Namen in derselben Reihenfolge. */
  tabs: string[];
  switchKey: string;
}

/**
 * Verteilt die Inhalte auf die Fenster eines Rasters. Jedes Fenster bekommt der Reihe nach einen eigenen
 * Standardinhalt. Gibt es mehr Inhalte als Fenster, kommen die übrigen reihum als weitere Reiter dazu.
 * Gibt es weniger, bleiben die letzten Fenster leer und fallen weg.
 */
export function planTerminalWindows(layoutId: string, contents: { name: string; tab: string }[]): TerminalWindowPlan[] {
  const layout = TERMINAL_LAYOUTS.find((l) => l.id === layoutId) ?? TERMINAL_LAYOUTS[0]!;
  const windows: TerminalWindowPlan[] = layout.slots.slice(0, Math.max(1, Math.min(layout.slots.length, contents.length))).map((slot, i) => ({
    slot,
    contents: [],
    tabs: [],
    switchKey: `F${i + 1}`,
  }));
  contents.forEach((c, i) => {
    const w = windows[i % windows.length]!;
    w.contents.push(c.name);
    w.tabs.push(c.tab);
  });
  return windows;
}

/** Die Inhalte eines Projekts in der Reihenfolge der Typen, für die Vorschau. */
export function terminalContentsOf(project: Project): { name: string; tab: string; type: TerminalContentType }[] {
  const out: { name: string; tab: string; type: TerminalContentType }[] = [];
  for (const type of TERMINAL_CONTENT_TYPES) {
    for (const c of project.classes) {
      if (terminalContentType(c)?.feature === type.feature) out.push({ name: c.name, tab: type.tab, type });
    }
  }
  return out;
}
