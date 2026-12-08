import { listSources } from './generator.js';
import { classNames } from './names.js';
import type { BaseType, Catalog, Project, Workspace } from './types.js';

/** Ein Knoten im Klassen-Graph (FR-S07). */
export interface GraphNode {
  /** `gen:<Klassenname>`, `cpp:<C++-Klasse>` oder `missing:<Schlüssel>`. */
  id: string;
  /** Name, wie er in C++ heißt, z. B. `UShipDetectionComponent`. */
  label: string;
  /** `generated`: Klasse aus dem Arbeitsstand. `cpp`: vorhandenes C++ im Projekt. `missing`: Quelle, die es nicht mehr gibt. */
  kind: 'generated' | 'cpp' | 'missing';
  baseType?: BaseType;
  /** Name des Presets, zur Anzeige. */
  preset?: string;
  /** Position in `project.classes`, nur bei generierten Klassen. */
  index?: number;
  /** Werte, die diese Klasse anbietet. */
  outputs: string[];
}

/** Eine Verbindung: `to` liest Werte von `from`. */
export interface GraphEdge {
  from: string;
  to: string;
  /** Generierte Quellen senden ein Event, vorhandenes C++ wird per Timer gelesen (FR-S04). */
  via: 'event' | 'timer';
  /** Wie die Quelle gefunden wird: owner, tag, class oder reference (FR-S03). */
  find: string;
  fields: string[];
}

export interface ClassGraph {
  nodes: GraphNode[];
  edges: GraphEdge[];
}

/** Alle Klassen des Arbeitsstands und wer von wem liest. Vorhandenes C++ erscheint nur, wenn es jemand liest. */
export function buildGraph(catalog: Catalog, project: Project, workspace?: Workspace): ClassGraph {
  const nodes: GraphNode[] = [];
  const edges: GraphEdge[] = [];
  const byId = new Map<string, GraphNode>();
  const add = (node: GraphNode): void => {
    if (byId.has(node.id)) return;
    byId.set(node.id, node);
    nodes.push(node);
  };

  // Ohne Namen gefragt, schließt listSources keine Klasse aus und liefert die Ausgaben aller Anbieter.
  const providers = listSources(catalog, project, '', workspace);
  project.classes.forEach((spec, index) => {
    const self = providers.find((s) => s.key === `gen:${spec.name}`);
    add({
      id: `gen:${spec.name}`,
      label: classNames(spec.name, spec.baseType).user,
      kind: 'generated',
      baseType: spec.baseType,
      preset: catalog.presetById.get(spec.preset)?.label ?? spec.preset,
      index,
      outputs: self?.fields.map((f) => f.name) ?? [],
    });
  });

  for (const spec of project.classes) {
    const consume = spec.features.consume;
    const key = typeof consume?.source === 'string' ? consume.source : '';
    if (!consume || !key) continue;
    const source = listSources(catalog, project, spec.name, workspace).find((s) => s.key === key);
    if (!source) {
      add({ id: `missing:${key}`, label: key.replace(/^(gen|cpp):/, ''), kind: 'missing', outputs: [] });
    } else if (!source.generated) {
      add({ id: key, label: source.type, kind: 'cpp', outputs: source.fields.map((f) => f.name) });
    }
    edges.push({
      from: source ? key : `missing:${key}`,
      to: `gen:${spec.name}`,
      via: source && !source.generated ? 'timer' : 'event',
      find: typeof consume.find === 'string' ? consume.find : 'owner',
      fields: Array.isArray(consume.fields) ? consume.fields : [],
    });
  }
  return { nodes, edges };
}

/**
 * Ordnet die Knoten in Spalten: Quellen links, Leser rechts daneben. Eine Klasse steht eine Spalte rechts
 * von ihrer am weitesten rechts stehenden Quelle. Lesen zwei Klassen im Kreis voneinander, wird die Kante
 * ignoriert, die den Kreis schließt.
 */
export function layoutGraph(graph: ClassGraph): string[][] {
  const incoming = new Map<string, string[]>();
  for (const n of graph.nodes) incoming.set(n.id, []);
  for (const e of graph.edges) incoming.get(e.to)?.push(e.from);

  const layer = new Map<string, number>();
  const onPath = new Set<string>();
  const depth = (id: string): number => {
    const known = layer.get(id);
    if (known !== undefined) return known;
    onPath.add(id);
    let d = 0;
    for (const from of incoming.get(id) ?? []) {
      if (onPath.has(from)) continue;
      d = Math.max(d, depth(from) + 1);
    }
    onPath.delete(id);
    layer.set(id, d);
    return d;
  };

  const columns: string[][] = [];
  for (const n of graph.nodes) (columns[depth(n.id)] ??= []).push(n.id);
  // Lücken können nicht entstehen, weil jede Spalte > 0 eine Quelle in der Spalte davor hat.
  return columns;
}
