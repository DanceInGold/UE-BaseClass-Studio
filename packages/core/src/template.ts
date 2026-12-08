/**
 * Minimale Platzhalter-Sprache für Code-Schnipsel.
 *
 *   {{Path}}                      Wert einsetzen
 *   {{#if Path}}…{{else}}…{{/if}}  Bedingung
 *   {{#unless Path}}…{{/unless}}   negierte Bedingung
 *   {{#each Path}}…{{/each}}       Liste, darin {{this}}, {{this.x}}, {{@index}}, {{@first}}, {{@last}}
 *
 * Bewusst ohne Ausdrücke, Funktionen oder Vergleiche. Was komplexer ist, rechnet der Generator vorab
 * aus und stellt es als Wert in den Kontext. Unbekannte Pfade sind ein Fehler, damit Tippfehler im
 * Katalog sofort auffallen statt stillen Leertext zu erzeugen.
 */

export class TemplateError extends Error {
  constructor(message: string) {
    super(message);
    this.name = 'TemplateError';
  }
}

type Node =
  | { kind: 'text'; value: string }
  | { kind: 'var'; path: string }
  | { kind: 'if'; path: string; negate: boolean; then: Node[]; else: Node[] }
  | { kind: 'each'; path: string; body: Node[] };

const TAG = /\{\{\s*([#/]?)([A-Za-z@][\w.@]*)?\s*([\w.@]*)\s*\}\}/g;
const cache = new Map<string, Node[]>();

export function parseTemplate(source: string): Node[] {
  const cached = cache.get(source);
  if (cached) return cached;

  const root: Node[] = [];
  type Frame = { node: Extract<Node, { kind: 'if' } | { kind: 'each' }>; tag: string; inElse: boolean };
  const stack: Frame[] = [];
  const target = (): Node[] => {
    const top = stack[stack.length - 1];
    if (!top) return root;
    if (top.node.kind === 'each') return top.node.body;
    return top.inElse ? top.node.else : top.node.then;
  };

  let last = 0;
  for (const m of source.matchAll(TAG)) {
    const index = m.index ?? 0;
    if (index > last) target().push({ kind: 'text', value: source.slice(last, index) });
    last = index + m[0].length;
    const sigil = m[1] ?? '';
    const word = m[2] ?? '';
    const arg = m[3] ?? '';

    if (sigil === '#') {
      if (!arg) throw new TemplateError(`{{#${word}}} braucht einen Pfad`);
      if (word === 'if' || word === 'unless') {
        const node: Node = { kind: 'if', path: arg, negate: word === 'unless', then: [], else: [] };
        target().push(node);
        stack.push({ node, tag: word, inElse: false });
      } else if (word === 'each') {
        const node: Node = { kind: 'each', path: arg, body: [] };
        target().push(node);
        stack.push({ node, tag: word, inElse: false });
      } else {
        throw new TemplateError(`Unbekannter Block {{#${word}}}`);
      }
    } else if (sigil === '/') {
      const top = stack.pop();
      if (!top || top.tag !== word) {
        throw new TemplateError(`{{/${word}}} ohne passendes {{#${word}}}`);
      }
    } else if (word === 'else' && !arg) {
      const top = stack[stack.length - 1];
      if (!top || top.node.kind !== 'if' || top.inElse) throw new TemplateError('{{else}} außerhalb von {{#if}}');
      top.inElse = true;
    } else {
      if (!word || arg) throw new TemplateError(`Ungültiger Platzhalter ${m[0]}`);
      target().push({ kind: 'var', path: word });
    }
  }
  if (last < source.length) target().push({ kind: 'text', value: source.slice(last) });
  const open = stack[stack.length - 1];
  if (open) throw new TemplateError(`{{#${open.tag}}} wird nicht geschlossen`);
  const leftover = /\{\{/;
  const check = (nodes: Node[]): void => {
    for (const n of nodes) {
      if (n.kind === 'text' && leftover.test(n.value)) throw new TemplateError('Nicht erkannter Platzhalter im Text');
      if (n.kind === 'if') { check(n.then); check(n.else); }
      if (n.kind === 'each') check(n.body);
    }
  };
  check(root);
  cache.set(source, root);
  return root;
}

interface Scope {
  vars: Record<string, unknown>;
  parent?: Scope;
}

function lookupIn(obj: unknown, parts: string[]): { found: boolean; value: unknown } {
  let current: unknown = obj;
  for (const part of parts) {
    if (current === null || typeof current !== 'object' || !(part in (current as object))) {
      return { found: false, value: undefined };
    }
    current = (current as Record<string, unknown>)[part];
  }
  return { found: true, value: current };
}

function resolve(scope: Scope, path: string): unknown {
  const parts = path.split('.');
  for (let s: Scope | undefined = scope; s; s = s.parent) {
    const r = lookupIn(s.vars, parts);
    if (r.found) return r.value;
  }
  throw new TemplateError(`Unbekannter Platzhalter {{${path}}}`);
}

function truthy(v: unknown): boolean {
  if (Array.isArray(v)) return v.length > 0;
  return Boolean(v);
}

function renderNodes(nodes: Node[], scope: Scope, out: string[]): void {
  for (const node of nodes) {
    switch (node.kind) {
      case 'text':
        out.push(node.value);
        break;
      case 'var': {
        const v = resolve(scope, node.path);
        if (typeof v !== 'string' && typeof v !== 'number' && typeof v !== 'boolean') {
          throw new TemplateError(`{{${node.path}}} ist kein einfacher Wert`);
        }
        out.push(String(v));
        break;
      }
      case 'if': {
        const cond = truthy(resolve(scope, node.path)) !== node.negate;
        renderNodes(cond ? node.then : node.else, scope, out);
        break;
      }
      case 'each': {
        const list = resolve(scope, node.path);
        if (!Array.isArray(list)) throw new TemplateError(`{{#each ${node.path}}} ist keine Liste`);
        list.forEach((item, i) => {
          renderNodes(node.body, {
            vars: { this: item, '@index': i, '@first': i === 0, '@last': i === list.length - 1 },
            parent: scope,
          }, out);
        });
        break;
      }
    }
  }
}

export function renderTemplate(source: string, context: Record<string, unknown>): string {
  const out: string[] = [];
  renderNodes(parseTemplate(source), { vars: context }, out);
  return out.join('');
}
