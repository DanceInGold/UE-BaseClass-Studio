import { describe, expect, it } from 'vitest';
import { catalog, project } from './helpers.js';
import { createClass } from '../src/rules.js';
import { generateProject } from '../src/generator.js';
import {
  TERMINAL_CONTENT_TYPES,
  TERMINAL_LAYOUTS,
  TERMINAL_SLOTS,
  createTerminalContent,
  planTerminalWindows,
  terminalContentType,
  terminalContentsOf,
  terminalStarterClasses,
} from '../src/terminal.js';

const standard = TERMINAL_CONTENT_TYPES.filter((t) => t.standard).map((t) => t.feature);

describe('Schnellstart: Terminal mit Standardinhalten', () => {
  it('legt Terminal und die fünf Standardinhalte an, je ein Inhaltstyp', () => {
    const { classes, skipped } = terminalStarterClasses(catalog, project(), standard);
    expect(skipped).toEqual([]);
    expect(classes.map((c) => c.name)).toEqual(['TerminalWidget', 'TerminalMapContent', 'TerminalNavContent', 'TerminalStatusContent', 'TerminalCameraContent', 'TerminalValuesContent']);
    for (const c of classes.slice(1)) {
      const types = TERMINAL_CONTENT_TYPES.filter((t) => c.features[t.feature]);
      expect(types.length, c.name).toBe(1);
      expect(terminalContentType(c)?.className).toBe(c.name);
    }
  });

  it('erzeugt fehlerfreien Code für alle Klassen zusammen', () => {
    const { classes } = terminalStarterClasses(catalog, project(), TERMINAL_CONTENT_TYPES.map((t) => t.feature));
    const r = generateProject(catalog, project(...classes));
    expect(r.issues.filter((i) => i.severity === 'error')).toEqual([]);
    expect(r.files.some((f) => f.path === 'Generated/TerminalHelmContentBase.h')).toBe(true);
  });

  it('nimmt abgewählte Inhalte nicht mit und legt kein zweites Terminal an', () => {
    const existing = project(createClass(catalog, 'terminal', 'BridgeTerminal'));
    const { classes } = terminalStarterClasses(catalog, existing, ['tc_map', 'tc_values']);
    expect(classes.map((c) => c.name)).toEqual(['TerminalMapContent', 'TerminalValuesContent']);
  });

  it('überspringt Inhaltstypen, die das Projekt schon hat, und vergibt freie Namen', () => {
    const existing = project(createClass(catalog, 'terminal', 'TerminalWidget'), createTerminalContent(catalog, 'tc_map', 'MyMap'), createClass(catalog, 'detection', 'TerminalNavContent'));
    const { classes, skipped } = terminalStarterClasses(catalog, existing, ['tc_map', 'tc_nav']);
    expect(skipped.map((s) => s.feature)).toEqual(['tc_map']);
    expect(classes.map((c) => c.name)).toEqual(['TerminalNavContent2']);
  });
});

describe('Rastervorschau des Terminals', () => {
  it('kennt dieselben Standardpositionen wie das Terminal', () => {
    expect(Object.keys(TERMINAL_SLOTS)).toEqual(['Full', 'Left', 'Right', 'Top', 'Bottom', 'TopLeft', 'TopRight', 'BottomLeft', 'BottomRight', 'Center']);
    const terminal = generateProject(catalog, project(createClass(catalog, 'terminal', 'TerminalWidget')));
    const cpp = terminal.files.find((f) => f.path === 'Generated/TerminalWidgetBase.cpp')!.content;
    for (const [name, a] of Object.entries(TERMINAL_SLOTS)) {
      const f = (v: number) => (Number.isInteger(v) ? `${v}.f` : `${v}f`);
      expect(cpp, name).toContain(`{ TEXT("${name}"), ${f(a.minX)}, ${f(a.minY)}, ${f(a.maxX)}, ${f(a.maxY)} },`);
    }
  });

  it('Raster überlappen nicht und decken die Fläche ab', () => {
    for (const layout of TERMINAL_LAYOUTS) {
      const area = layout.slots.reduce((sum, s) => sum + (TERMINAL_SLOTS[s]!.maxX - TERMINAL_SLOTS[s]!.minX) * (TERMINAL_SLOTS[s]!.maxY - TERMINAL_SLOTS[s]!.minY), 0);
      expect(area, layout.id).toBeCloseTo(1);
    }
  });

  it('gibt jedem Fenster einen eigenen Standardinhalt und verteilt den Rest als Reiter', () => {
    const { classes } = terminalStarterClasses(catalog, project(), standard);
    const contents = terminalContentsOf(project(...classes));
    expect(contents.map((c) => c.tab)).toEqual(['Map', 'Navigation', 'Status', 'Camera', 'Values']);
    const plan = planTerminalWindows('bigLeft', contents);
    expect(plan.map((w) => w.slot)).toEqual(['Left', 'TopRight', 'BottomRight']);
    expect(plan.map((w) => w.contents)).toEqual([
      ['TerminalMapContent', 'TerminalCameraContent'],
      ['TerminalNavContent', 'TerminalValuesContent'],
      ['TerminalStatusContent'],
    ]);
    expect(plan.map((w) => w.switchKey)).toEqual(['F1', 'F2', 'F3']);
  });

  it('lässt Fenster ohne Inhalt weg', () => {
    expect(planTerminalWindows('quad', [{ name: 'A', tab: 'Map' }]).map((w) => w.slot)).toEqual(['TopLeft']);
    expect(planTerminalWindows('quad', []).map((w) => w.contents)).toEqual([[]]);
  });
});
