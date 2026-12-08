import { useMemo } from 'react';
import { BASE_INFO, buildGraph, layoutGraph, type GraphEdge, type GraphNode } from '@bcs/core';
import { useStudio } from '../context';

const NODE_W = 230;
const GAP_X = 230;
const GAP_Y = 22;
const PAD = 24;
const HEAD_H = 46;
const LINE_H = 17;
const MAX_OUTPUTS = 5;

const FIND: Record<string, string> = {
  owner: 'am selben Actor',
  tag: 'per Tag',
  class: 'über die Actor-Klasse',
  reference: 'per Referenz',
};

const nodeHeight = (n: GraphNode): number => HEAD_H + (n.outputs.length ? 8 + Math.min(n.outputs.length, MAX_OUTPUTS + 1) * LINE_H : 0);

interface Box {
  node: GraphNode;
  x: number;
  y: number;
  h: number;
}

function place(nodes: GraphNode[], columns: string[][]): { boxes: Map<string, Box>; width: number; height: number } {
  const byId = new Map(nodes.map((n) => [n.id, n]));
  const heights = columns.map((col) => col.reduce((sum, id) => sum + nodeHeight(byId.get(id)!), 0) + GAP_Y * Math.max(0, col.length - 1));
  const tallest = Math.max(0, ...heights);
  const boxes = new Map<string, Box>();
  columns.forEach((col, c) => {
    // Jede Spalte steht für sich mittig, damit Verbindungen möglichst waagerecht laufen.
    let y = PAD + (tallest - heights[c]!) / 2;
    for (const id of col) {
      const node = byId.get(id)!;
      const h = nodeHeight(node);
      boxes.set(id, { node, x: PAD + c * (NODE_W + GAP_X), y, h });
      y += h + GAP_Y;
    }
  });
  return { boxes, width: PAD * 2 + columns.length * NODE_W + Math.max(0, columns.length - 1) * GAP_X, height: PAD * 2 + tallest };
}

function edgePath(from: Box, to: Box): { d: string; labelX: number; labelY: number } {
  const x1 = from.x + NODE_W;
  const y1 = from.y + from.h / 2;
  const x2 = to.x;
  const y2 = to.y + to.h / 2;
  // Liegt der Leser nicht rechts der Quelle (Kreis), holt die Kurve weiter aus.
  const bend = x2 > x1 ? (x2 - x1) / 2 : GAP_X;
  return { d: `M ${x1} ${y1} C ${x1 + bend} ${y1}, ${x2 - bend} ${y2}, ${x2} ${y2}`, labelX: (x1 + x2) / 2, labelY: (y1 + y2) / 2 };
}

const edgeText = (e: GraphEdge): string => `${e.via === 'event' ? 'Event' : 'Timer'}, ${FIND[e.find] ?? e.find}`;

/** Graph aller Klassen des Arbeitsstands und ihrer Verbindungen (FR-S07). */
export function ClassGraphView() {
  const { catalog, project, workspace, result, dispatch } = useStudio();
  const graph = useMemo(() => buildGraph(catalog, project, workspace ?? undefined), [catalog, project, workspace]);
  const { boxes, width, height } = useMemo(() => place(graph.nodes, layoutGraph(graph)), [graph]);

  if (!project.classes.length) return <div className="empty-state">Noch keine Klasse. Links mit „Neue Klasse“ anfangen.</div>;

  const open = (n: GraphNode) => {
    if (n.index === undefined) return;
    dispatch({ type: 'select', index: n.index });
    dispatch({ type: 'step', step: 'interfaces' });
  };

  return (
    <div className="graph">
      <div className="graph-head">
        <h2>Graph</h2>
        <p className="muted">
          {graph.nodes.filter((n) => n.kind === 'generated').length} Klassen, {graph.edges.length} {graph.edges.length === 1 ? 'Verbindung' : 'Verbindungen'}.
          Ein Pfeil zeigt von der Quelle zum Leser. Klick auf eine Klasse öffnet ihre Schnittstellen.
        </p>
      </div>
      <div className="graph-canvas">
        <svg width={width} height={height} viewBox={`0 0 ${width} ${height}`} role="group" aria-label="Klassen und ihre Verbindungen">
          <defs>
            <marker id="graph-arrow" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse">
              <path d="M 0 0 L 10 5 L 0 10 z" className="graph-arrow" />
            </marker>
          </defs>
          {graph.edges.map((e, i) => {
            const from = boxes.get(e.from);
            const to = boxes.get(e.to);
            if (!from || !to) return null;
            const p = edgePath(from, to);
            const broken = from.node.kind === 'missing';
            return (
              <g key={i} className={`graph-edge ${e.via} ${broken ? 'broken' : ''}`}>
                <path d={p.d} markerEnd="url(#graph-arrow)" />
                <text x={p.labelX} y={p.labelY - 6} textAnchor="middle">
                  <title>{e.fields.length ? `Liest: ${e.fields.join(', ')}` : 'Noch kein Wert ausgewählt'}</title>
                  {broken ? 'Quelle fehlt' : edgeText(e)}
                </text>
                {!broken && (
                  <text x={p.labelX} y={p.labelY + 12} textAnchor="middle" className="graph-edge-fields">
                    {e.fields.length === 0 ? 'kein Wert gewählt' : e.fields.length === 1 ? e.fields[0] : `${e.fields.length} Werte`}
                  </text>
                )}
              </g>
            );
          })}
          {[...boxes.values()].map(({ node, x, y, h }) => {
            const issues = node.kind === 'generated' ? result.issues.filter((i) => `gen:${i.className}` === node.id) : [];
            const errors = issues.filter((i) => i.severity === 'error').length;
            const warnings = issues.filter((i) => i.severity === 'warning').length;
            const clickable = node.index !== undefined;
            const meta = node.kind === 'generated' ? `${node.preset} · ${BASE_INFO[node.baseType!].label}` : node.kind === 'cpp' ? 'vorhandenes C++' : 'gibt es nicht mehr';
            const shown = node.outputs.slice(0, MAX_OUTPUTS);
            return (
              <g
                key={node.id}
                className={`graph-node ${node.kind} ${clickable ? 'clickable' : ''}`}
                transform={`translate(${x} ${y})`}
                {...(clickable
                  ? {
                      role: 'button',
                      tabIndex: 0,
                      'aria-label': `${node.label}, ${meta}. Schnittstellen öffnen`,
                      onClick: () => open(node),
                      onKeyDown: (ev: React.KeyboardEvent) => {
                        if (ev.key === 'Enter' || ev.key === ' ') {
                          ev.preventDefault();
                          open(node);
                        }
                      },
                    }
                  : {})}
              >
                <rect width={NODE_W} height={h} rx={8} />
                <text x={12} y={20} className="graph-node-name">{node.label.length > 26 ? `${node.label.slice(0, 25)}…` : node.label}</text>
                <text x={12} y={37} className="graph-node-meta">{meta}</text>
                {errors + warnings > 0 && (
                  <g transform={`translate(${NODE_W - 22} 16)`} className={errors ? 'graph-count err' : 'graph-count warn'}>
                    <title>{errors ? `${errors} Fehler` : `${warnings} Hinweise`}</title>
                    <circle r={9} />
                    <text textAnchor="middle" y={4}>{errors || warnings}</text>
                  </g>
                )}
                {node.outputs.length > 0 && <line x1={0} x2={NODE_W} y1={HEAD_H} y2={HEAD_H} />}
                {shown.map((o, i) => <text key={o} x={12} y={HEAD_H + 8 + (i + 1) * LINE_H - 4} className="graph-node-out">{o}</text>)}
                {node.outputs.length > MAX_OUTPUTS && (
                  <text x={12} y={HEAD_H + 8 + (MAX_OUTPUTS + 1) * LINE_H - 4} className="graph-node-meta">und {node.outputs.length - MAX_OUTPUTS} weitere</text>
                )}
              </g>
            );
          })}
        </svg>
      </div>
      <ul className="graph-legend">
        <li><span className="swatch generated" /> Klasse aus dem Arbeitsstand, darunter die Werte, die sie anbietet</li>
        <li><span className="swatch cpp" /> vorhandenes C++ aus dem Projekt</li>
        <li><span className="swatch line" /> liest über ein Event</li>
        <li><span className="swatch line dashed" /> liest per Timer</li>
      </ul>
    </div>
  );
}
