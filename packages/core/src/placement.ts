import { classNames } from './names.js';
import { isComponentBase } from './types.js';
import type { ClassSpec, Issue, Project, Workspace } from './types.js';

/** Ein Blueprint, in dem eine Klasse verwendet werden kann (FR-A04). */
export interface PlacementTarget {
  /** Paketpfad, z. B. `/Game/Ships/BP_PlayerShip`. */
  path: string;
  name: string;
  /** Elternklasse des Blueprints, wie das Plugin sie meldet. */
  parent: string;
  /** Laut Workspace hängt die Klasse schon dort (Component vorhanden bzw. Widget umgehängt). */
  present: boolean;
}

const isComponent = (spec: ClassSpec): boolean => isComponentBase(spec.baseType);

/**
 * Wohin eine Klasse kann: Components an Actor-Blueprints, Widgets als Elternklasse von Widget-Blueprints.
 * Actors bekommen kein Ziel. Für sie legt man im Editor einen Blueprint mit der Klasse als Elternklasse an.
 */
export function placementTargets(spec: ClassSpec, workspace: Workspace | undefined): PlacementTarget[] {
  if (!workspace) return [];
  const user = classNames(spec.name, spec.baseType).user;
  if (isComponent(spec)) {
    return workspace.blueprints.map((b) => ({
      path: b.path,
      name: b.name,
      parent: b.parent,
      present: b.components.some((c) => c.class === user),
    }));
  }
  if (spec.baseType === 'UserWidget') {
    return workspace.widgets.map((w) => ({ path: w.path, name: w.name, parent: w.parent, present: w.parent === user }));
  }
  return [];
}

/** Blueprints, die für die Klasse eingeplant sind. */
export function plannedBlueprints(spec: ClassSpec): string[] {
  return spec.placement?.blueprints ?? [];
}

/** Setzt oder entfernt einen Blueprint in der Planung. Eine leere Planung verschwindet aus der Klasse. */
export function togglePlacement(spec: ClassSpec, path: string, on: boolean): ClassSpec {
  const current = plannedBlueprints(spec).filter((p) => p !== path);
  const blueprints = on ? [...current, path] : current;
  const { placement: _old, ...rest } = spec;
  return blueprints.length ? { ...rest, placement: { blueprints } } : rest;
}

/**
 * Prüft die Planung gegen Workspace und Schnittstellen:
 * - eingeplante Blueprints, die es im Projekt nicht (mehr) gibt,
 * - Leser, die ihre Quelle „am selben Actor“ suchen, obwohl die Quelle dort nicht eingeplant ist.
 */
export function checkPlacement(project: Project, workspace: Workspace | undefined): Issue[] {
  const issues: Issue[] = [];
  const nameOf = (path: string): string => path.slice(path.lastIndexOf('/') + 1);

  for (const spec of project.classes) {
    const planned = plannedBlueprints(spec);
    if (!planned.length) continue;

    if (workspace) {
      const known = new Set(placementTargets(spec, workspace).map((t) => t.path));
      for (const path of planned) {
        if (!known.has(path)) {
          issues.push({ severity: 'warning', code: 'placement', className: spec.name, message: `Platzierung: ${nameOf(path)} gibt es im Projekt nicht (mehr) oder passt nicht zum Grundtyp.` });
        }
      }
    }

    const consume = spec.features.consume;
    const sourceKey = typeof consume?.source === 'string' ? consume.source : '';
    const find = consume?.find ?? 'owner';
    if (!isComponent(spec) || !sourceKey.startsWith('gen:') || find !== 'owner') continue;
    const source = project.classes.find((c) => `gen:${c.name}` === sourceKey);
    if (!source || !isComponent(source)) continue;
    const sourcePlanned = new Set(plannedBlueprints(source));
    if (!sourcePlanned.size) continue;
    for (const path of planned) {
      if (!sourcePlanned.has(path)) {
        issues.push({
          severity: 'warning',
          code: 'placement',
          className: spec.name,
          featureId: 'consume',
          message: `Platzierung: ${spec.name} sucht ${source.name} am selben Actor, aber an ${nameOf(path)} ist ${source.name} nicht eingeplant.`,
        });
      }
    }
  }
  return issues;
}
