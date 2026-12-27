import { Ajv2020 } from 'ajv/dist/2020.js';
import type { Catalog, Feature, Issue, Preset } from './types.js';
import { parseTemplate, TemplateError } from './template.js';
import { checkUhtRules } from './uht.js';

export interface CatalogSchemas {
  common: object;
  preset: object;
  baustein: object;
}

export interface CatalogFile {
  /** Datei- oder Anzeigename, erscheint in Fehlermeldungen. */
  name: string;
  data: unknown;
}

export interface LoadedCatalog {
  catalog: Catalog;
  issues: Issue[];
}

/** Ordnet eine Datei anhand ihres Inhalts zu: Presets haben `standardGrundtyp`, Bausteine `slots`. */
function kindOf(data: unknown): 'preset' | 'baustein' | null {
  if (!data || typeof data !== 'object') return null;
  if ('standardGrundtyp' in data) return 'preset';
  if ('slots' in data) return 'baustein';
  return null;
}

export function createCatalogValidator(schemas: CatalogSchemas) {
  const ajv = new Ajv2020({ allErrors: true, strict: false });
  ajv.addSchema(schemas.common, 'common.schema.json');
  const validatePreset = ajv.compile(schemas.preset);
  const validateFeature = ajv.compile(schemas.baustein);

  return (file: CatalogFile): { kind: 'preset' | 'baustein' | null; errors: string[] } => {
    const kind = kindOf(file.data);
    if (!kind) return { kind, errors: ['Weder Preset noch Baustein (es fehlt standardGrundtyp bzw. slots).'] };
    const validate = kind === 'preset' ? validatePreset : validateFeature;
    if (validate(file.data)) return { kind, errors: [] };
    const errors = (validate.errors ?? []).map((e) => `${e.instancePath || '/'} ${e.message ?? ''}`.trim());
    return { kind, errors };
  };
}

/**
 * Baut den Katalog aus Dateien. Bei gleicher ID gewinnt die später übergebene Datei, so lassen sich
 * mitgelieferte Presets von Projekt- oder Nutzer-Presets überschreiben (docs/04-preset-system.md).
 * Ohne Schemas wird nur die Logik geprüft (für schnelle Tests im Browser).
 */
export function loadCatalog(files: CatalogFile[], schemas?: CatalogSchemas): LoadedCatalog {
  const issues: Issue[] = [];
  const validator = schemas ? createCatalogValidator(schemas) : null;
  const presets = new Map<string, Preset>();
  const features = new Map<string, Feature>();

  for (const file of files) {
    if (validator) {
      const { kind, errors } = validator(file);
      if (errors.length) {
        for (const e of errors) issues.push({ severity: 'error', code: 'schema', message: `${file.name}: ${e}` });
        continue;
      }
      if (kind === 'preset') presets.set((file.data as Preset).id, file.data as Preset);
      else features.set((file.data as Feature).id, file.data as Feature);
    } else {
      const kind = kindOf(file.data);
      if (kind === 'preset') presets.set((file.data as Preset).id, file.data as Preset);
      else if (kind === 'baustein') features.set((file.data as Feature).id, file.data as Feature);
      else issues.push({ severity: 'error', code: 'schema', message: `${file.name}: weder Preset noch Baustein` });
    }
  }

  const catalog = buildCatalog([...presets.values()], [...features.values()]);
  issues.push(...checkCatalog(catalog));
  return { catalog, issues };
}

const groupRank = { system: 0, thema: 1, allgemein: 2 } as const;

export function buildCatalog(presets: Preset[], features: Feature[]): Catalog {
  const sortedFeatures = [...features].sort(
    (a, b) => groupRank[a.gruppe] - groupRank[b.gruppe] || (a.reihenfolge ?? 1000) - (b.reihenfolge ?? 1000) || a.id.localeCompare(b.id),
  );
  const sortedPresets = [...presets].sort((a, b) => presetOrder(a.id) - presetOrder(b.id) || a.label.localeCompare(b.label));
  return {
    presets: sortedPresets,
    features: sortedFeatures,
    presetById: new Map(sortedPresets.map((p) => [p.id, p])),
    featureById: new Map(sortedFeatures.map((f) => [f.id, f])),
  };
}

/** Mitgelieferte Presets in der Reihenfolge des Katalogs, eigene danach alphabetisch. */
const BUILTIN_ORDER = ['detection', 'turret', 'nav', 'drive', 'power', 'display', 'terminal', 'terminal_content', 'health', 'contact_damage', 'ship_movement', 'sinking', 'terminal_station', 'drone_camera', 'camera', 'crew_character', 'airport', 'aircraft', 'effect', 'world', 'spawner', 'ship_ai', 'main_menu', 'none'];
function presetOrder(id: string): number {
  const i = BUILTIN_ORDER.indexOf(id);
  return i < 0 ? BUILTIN_ORDER.length : i;
}

/** Prüft Verweise, Zyklen und Templates. Läuft in CI über den mitgelieferten Katalog. */
export function checkCatalog(catalog: Catalog): Issue[] {
  const issues: Issue[] = [];
  const err = (message: string, featureId?: string): void => {
    issues.push({ severity: 'error', code: 'catalog', message, ...(featureId ? { featureId } : {}) });
  };

  for (const f of catalog.features) {
    for (const ref of [...f.benoetigt, ...f.schliesstAus]) {
      if (!catalog.featureById.has(ref)) err(`Baustein ${f.id} verweist auf unbekannten Baustein ${ref}`, f.id);
    }
    for (const dep of f.benoetigt) {
      const d = catalog.featureById.get(dep);
      if (d && !f.grundtypen.every((t) => d.grundtypen.includes(t))) {
        err(`Baustein ${f.id} erlaubt Grundtypen, die seine Abhängigkeit ${dep} nicht erlaubt`, f.id);
      }
    }
    const keys = new Set<string>();
    for (const p of f.parameter) {
      if (keys.has(p.key)) err(`Baustein ${f.id}: Parameter ${p.key} doppelt`, f.id);
      keys.add(p.key);
    }
    // Input Actions: Gruppe muss im selben Baustein stehen, Namen eindeutig, keine Widgets
    const groups = new Set<string>();
    const addGroups = (id: string, seen: Set<string>): void => {
      const x = catalog.featureById.get(id);
      if (!x || seen.has(id)) return;
      seen.add(id);
      for (const g of x.eingabeGruppen ?? []) groups.add(g.name);
      for (const dep of x.benoetigt) addGroups(dep, seen);
    };
    addGroups(f.id, new Set());
    const actionNames = new Set<string>();
    for (const a of f.eingaben ?? []) {
      if (!groups.has(a.gruppe)) err(`Baustein ${f.id}: Eingabe ${a.name} nennt Gruppe ${a.gruppe}, die weder er noch ein benötigter Baustein anlegt`, f.id);
      if (actionNames.has(a.name)) err(`Baustein ${f.id}: Eingabe ${a.name} doppelt`, f.id);
      actionNames.add(a.name);
    }
    if ((f.eingaben?.length || f.eingabeGruppen?.length) && f.grundtypen.includes('UserWidget')) {
      err(`Baustein ${f.id}: Eingaben gibt es nicht für User Widgets`, f.id);
    }
    const sources: string[] = [];
    for (const list of Object.values(f.slots)) {
      for (const entry of list as (string | { key: string; code: string })[]) {
        if (typeof entry === 'string') sources.push(entry);
        else sources.push(entry.key, entry.code);
      }
    }
    for (const o of f.ausgaben) sources.push(o.ausdruck);
    for (const s of sources) {
      try {
        parseTemplate(s);
      } catch (e) {
        err(`Baustein ${f.id}: ${e instanceof TemplateError ? e.message : String(e)}`, f.id);
      }
      for (const finding of checkUhtRules(s)) err(`Baustein ${f.id}: ${finding.message}`, f.id);
    }
  }

  // Zyklen in "benoetigt"
  const state = new Map<string, 1 | 2>();
  const visit = (id: string, path: string[]): void => {
    if (state.get(id) === 2) return;
    if (state.get(id) === 1) {
      err(`Zyklische Abhängigkeit: ${[...path, id].join(' → ')}`, id);
      return;
    }
    state.set(id, 1);
    for (const dep of catalog.featureById.get(id)?.benoetigt ?? []) visit(dep, [...path, id]);
    state.set(id, 2);
  };
  for (const f of catalog.features) visit(f.id, []);

  for (const p of catalog.presets) {
    for (const id of [...p.funktionen, ...p.standardAktiv, ...(p.empfohleneModule ?? [])]) {
      if (!catalog.featureById.has(id)) err(`Preset ${p.id} verweist auf unbekannten Baustein ${id}`);
    }
    for (const id of p.funktionen) {
      const f = catalog.featureById.get(id);
      if (f && f.gruppe !== 'thema') err(`Preset ${p.id}: ${id} steht in funktionen, ist aber kein Themen-Baustein`);
    }
    for (const id of p.standardAktiv) {
      const f = catalog.featureById.get(id);
      if (!f) continue;
      if (!f.grundtypen.includes(p.standardGrundtyp)) err(`Preset ${p.id}: Standard-Baustein ${id} passt nicht zum Grundtyp ${p.standardGrundtyp}`);
      if (f.gruppe === 'thema' && !p.funktionen.includes(id)) err(`Preset ${p.id}: Standard-Baustein ${id} gehört zu einem anderen Preset`);
      for (const dep of f.benoetigt) {
        if (!p.standardAktiv.includes(dep)) err(`Preset ${p.id}: Standard-Baustein ${id} benötigt ${dep}, das nicht standardmäßig aktiv ist`);
      }
    }
  }
  return issues;
}
