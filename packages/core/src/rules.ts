import type { BaseType, Catalog, ClassSpec, Feature, Issue, Multiplayer, MultiplayerStatus, ParamValue, Preset } from './types.js';
import { BASE_INFO } from './names.js';

export interface FeatureChange {
  featureId: string;
  action: 'enabled' | 'disabled';
  /** Warum das Tool den Baustein mit geändert hat, in Worten für die Oberfläche. */
  reason: string;
}

export interface RuleResult {
  spec: ClassSpec;
  changes: FeatureChange[];
  /** Gesetzt, wenn nichts geändert wurde, weil eine Regel es verbietet. */
  blocked?: string;
}

export interface FeatureAvailability {
  feature: Feature;
  active: boolean;
  available: boolean;
  /** Warum der Baustein gesperrt ist. */
  lockedReason?: string;
  /** Aktive Bausteine, die diesen benötigen. Ausschalten nimmt sie mit. */
  requiredBy: string[];
  /** Aktive Bausteine, mit denen er sich nicht verträgt. */
  conflictsWith: string[];
}

function label(catalog: Catalog, id: string): string {
  return catalog.featureById.get(id)?.label ?? id;
}

function baseList(types: BaseType[]): string {
  const names = types.map((t) => BASE_INFO[t].label);
  return names.length <= 1 ? names.join('') : `${names.slice(0, -1).join(', ')} oder ${names[names.length - 1]}`;
}

export function presetOf(catalog: Catalog, spec: ClassSpec): Preset {
  const p = catalog.presetById.get(spec.preset);
  if (!p) throw new Error(`Unbekanntes Preset ${spec.preset}`);
  return p;
}

/** Alle Bausteine, die eine Klasse dieses Presets anbieten kann, in Code-Reihenfolge. */
export function offeredFeatures(catalog: Catalog, spec: ClassSpec): Feature[] {
  const preset = catalog.presetById.get(spec.preset);
  const themed = (preset?.funktionen ?? []).map((id) => catalog.featureById.get(id)).filter((f): f is Feature => !!f);
  return [
    ...catalog.features.filter((f) => f.gruppe === 'system'),
    ...themed,
    ...catalog.features.filter((f) => f.gruppe === 'allgemein'),
  ];
}

/** Aktive Bausteine in fester Reihenfolge, unabhängig von der Klick-Reihenfolge (FR-G05). */
export function orderedActive(catalog: Catalog, spec: ClassSpec): Feature[] {
  return offeredFeatures(catalog, spec).filter((f) => f.id in spec.features);
}

function lockReason(catalog: Catalog, spec: ClassSpec, f: Feature): string | undefined {
  const preset = catalog.presetById.get(spec.preset);
  if (f.gruppe === 'thema' && !preset?.funktionen.includes(f.id)) return 'Gehört zu einem anderen Preset.';
  if (!f.grundtypen.includes(spec.baseType)) {
    if (f.gruppe === 'system') return 'Die Systembasis gibt es nicht für Widgets.';
    if (f.grundtypen.length === 1 && f.grundtypen[0] === 'UserWidget') return 'Nur für User Widgets.';
    const transform = f.grundtypen.every((t) => BASE_INFO[t].hasTransform);
    return transform
      ? `Braucht eine Transformation, also ${baseList(f.grundtypen)}.`
      : `Nur für ${baseList(f.grundtypen)}.`;
  }
  return undefined;
}

function conflicts(catalog: Catalog, spec: ClassSpec, f: Feature): string[] {
  const out = new Set<string>();
  for (const id of Object.keys(spec.features)) {
    if (id === f.id) continue;
    const other = catalog.featureById.get(id);
    if (f.schliesstAus.includes(id) || other?.schliesstAus.includes(f.id)) out.add(id);
  }
  return [...out].sort();
}

export function availability(catalog: Catalog, spec: ClassSpec): FeatureAvailability[] {
  return offeredFeatures(catalog, spec).map((feature) => {
    const reason = lockReason(catalog, spec, feature);
    const requiredBy = Object.keys(spec.features)
      .filter((id) => catalog.featureById.get(id)?.benoetigt.includes(feature.id))
      .sort();
    return {
      feature,
      active: feature.id in spec.features,
      available: !reason,
      ...(reason ? { lockedReason: reason } : {}),
      requiredBy,
      conflictsWith: conflicts(catalog, spec, feature),
    };
  });
}

/**
 * Standard-Bausteine des Presets, die an der Klasse aus sind und sich einschalten lassen. Neue Klassen bekommen sie
 * von selbst, bestehende nicht: Kommt mit einer Preset-Version ein Baustein dazu, bleibt er dort aus.
 */
export function missingStandardFeatures(catalog: Catalog, spec: ClassSpec): Feature[] {
  const standard = catalog.presetById.get(spec.preset)?.standardAktiv ?? [];
  return availability(catalog, spec)
    .filter((a) => standard.includes(a.feature.id) && !a.active && !enableFeature(catalog, spec, a.feature.id).blocked)
    .map((a) => a.feature);
}

/** Standardwerte aller Parameter eines Bausteins. */
export function defaultParams(f: Feature): Record<string, ParamValue> {
  const out: Record<string, ParamValue> = {};
  for (const p of f.parameter) out[p.key] = Array.isArray(p.standard) ? [...p.standard] : p.standard;
  return out;
}

/** Parameter mit Standardwerten aufgefüllt. */
export function resolvedParams(f: Feature, given: Record<string, ParamValue> | undefined): Record<string, ParamValue> {
  return { ...defaultParams(f), ...(given ?? {}) };
}

function clone(spec: ClassSpec): ClassSpec {
  return { ...spec, features: Object.fromEntries(Object.entries(spec.features).map(([k, v]) => [k, { ...v }])) };
}

/** Schaltet einen Baustein ein, samt Abhängigkeiten (FR-P06, FR-P07, FR-P08). */
export function enableFeature(catalog: Catalog, spec: ClassSpec, id: string): RuleResult {
  const f = catalog.featureById.get(id);
  if (!f) return { spec, changes: [], blocked: `Unbekannter Baustein ${id}.` };
  if (id in spec.features) return { spec, changes: [] };

  // Alle nötigen Bausteine sammeln und vorab prüfen, damit nichts halb eingeschaltet wird.
  const toEnable: { id: string; because: string | null }[] = [];
  const seen = new Set<string>();
  const collect = (fid: string, because: string | null): string | undefined => {
    if (seen.has(fid) || fid in spec.features) return undefined;
    seen.add(fid);
    const feat = catalog.featureById.get(fid);
    if (!feat) return `Unbekannter Baustein ${fid}.`;
    const reason = lockReason(catalog, spec, feat);
    if (reason) return because ? `${label(catalog, because)} benötigt ${feat.label}: ${reason}` : reason;
    for (const dep of feat.benoetigt) {
      const problem = collect(dep, fid);
      if (problem) return problem;
    }
    toEnable.push({ id: fid, because });
    return undefined;
  };
  const problem = collect(id, null);
  if (problem) return { spec, changes: [], blocked: problem };

  const ids = new Set([...Object.keys(spec.features), ...toEnable.map((t) => t.id)]);
  for (const t of toEnable) {
    const feat = catalog.featureById.get(t.id)!;
    for (const other of ids) {
      const o = catalog.featureById.get(other);
      if (feat.schliesstAus.includes(other) || o?.schliesstAus.includes(t.id)) {
        return { spec, changes: [], blocked: `${feat.label} verträgt sich nicht mit ${label(catalog, other)}.` };
      }
    }
  }

  const next = clone(spec);
  const changes: FeatureChange[] = [];
  for (const t of toEnable) {
    next.features[t.id] = {};
    if (t.because) {
      changes.push({ featureId: t.id, action: 'enabled', reason: `${label(catalog, t.because)} benötigt ${label(catalog, t.id)}.` });
    } else {
      changes.push({ featureId: t.id, action: 'enabled', reason: 'Eingeschaltet.' });
    }
  }
  return { spec: next, changes };
}

/** Schaltet einen Baustein aus und alle, die ihn benötigen (FR-P06). */
export function disableFeature(catalog: Catalog, spec: ClassSpec, id: string): RuleResult {
  if (!(id in spec.features)) return { spec, changes: [] };
  const next = clone(spec);
  const changes: FeatureChange[] = [];
  const remove = (fid: string, because: string | null): void => {
    if (!(fid in next.features)) return;
    delete next.features[fid];
    changes.push({
      featureId: fid,
      action: 'disabled',
      reason: because ? `${label(catalog, fid)} benötigt ${label(catalog, because)}.` : 'Ausgeschaltet.',
    });
    for (const other of Object.keys(next.features).sort()) {
      if (catalog.featureById.get(other)?.benoetigt.includes(fid)) remove(other, fid);
    }
  };
  remove(id, null);
  return { spec: next, changes };
}

/** Wechselt den Grundtyp und schaltet ab, was nicht mehr passt (FR-P07). */
export function setBaseType(catalog: Catalog, spec: ClassSpec, baseType: BaseType): RuleResult {
  let current: ClassSpec = { ...clone(spec), baseType };
  const changes: FeatureChange[] = [];
  for (const id of Object.keys(spec.features)) {
    const f = catalog.featureById.get(id);
    if (!f || f.grundtypen.includes(baseType) || !(id in current.features)) continue;
    const r = disableFeature(catalog, current, id);
    current = r.spec;
    for (const c of r.changes) {
      changes.push(c.featureId === id ? { ...c, reason: `Passt nicht zu ${BASE_INFO[baseType].label}.` } : c);
    }
  }
  return { spec: current, changes };
}

/** Parameter in der Klasse, die ihr Baustein nicht mehr kennt, z. B. nach einer neuen Version des Bausteins. */
export function unknownParams(catalog: Catalog, spec: ClassSpec, featureId?: string): { featureId: string; key: string }[] {
  const out: { featureId: string; key: string }[] = [];
  for (const [id, given] of Object.entries(spec.features)) {
    if (featureId && id !== featureId) continue;
    const f = catalog.features.find((x) => x.id === id);
    if (!f) continue;
    for (const key of Object.keys(given ?? {})) {
      if (!f.parameter.some((p) => p.key === key)) out.push({ featureId: id, key });
    }
  }
  return out;
}

/** Entfernt Parameter, die ihr Baustein nicht mehr kennt. Alle anderen Werte bleiben. */
export function removeUnknownParams(catalog: Catalog, spec: ClassSpec, featureId?: string): ClassSpec {
  const stale = unknownParams(catalog, spec, featureId);
  if (stale.length === 0) return spec;
  const next = clone(spec);
  for (const { featureId: id, key } of stale) delete next.features[id]![key];
  return next;
}

/** Setzt einen Parameter. Unbekannte Bausteine oder Parameter werden ignoriert. */
export function setParam(spec: ClassSpec, featureId: string, key: string, value: ParamValue): ClassSpec {
  if (!(featureId in spec.features)) return spec;
  const next = clone(spec);
  next.features[featureId] = { ...next.features[featureId], [key]: value };
  return next;
}

/** Neue Klasse aus einem Preset (FR-P03). */
export function createClass(catalog: Catalog, presetId: string, name?: string, baseType?: BaseType): ClassSpec {
  const preset = catalog.presetById.get(presetId);
  if (!preset) throw new Error(`Unbekanntes Preset ${presetId}`);
  const spec: ClassSpec = { name: name ?? preset.beispielName ?? 'NewClass', preset: presetId, baseType: preset.standardGrundtyp, features: {} };
  let current = spec;
  for (const id of preset.standardAktiv) current = enableFeature(catalog, current, id).spec;
  if (baseType && baseType !== current.baseType) current = setBaseType(catalog, current, baseType).spec;
  return current;
}

/** Wechselt das Preset und übernimmt dessen Standardauswahl. Name bleibt. */
export function changePreset(catalog: Catalog, spec: ClassSpec, presetId: string): ClassSpec {
  return createClass(catalog, presetId, spec.name);
}

const MP_RANK: Record<MultiplayerStatus, number> = { ja: 0, lokal: 0, eingeschraenkt: 1, nein: 2 };

/** Schlechtester Multiplayer-Status der aktiven Bausteine (FR-P15). */
export function classMultiplayer(catalog: Catalog, spec: ClassSpec): Multiplayer & { limitedBy: string[] } {
  const active = orderedActive(catalog, spec);
  if (!active.length) return { status: 'ja', hinweis: 'Keine Funktionen aktiv.', limitedBy: [] };
  const worst = Math.max(...active.map((f) => MP_RANK[f.multiplayer.status]));
  const limitedBy = active.filter((f) => MP_RANK[f.multiplayer.status] === worst && worst > 0).map((f) => f.id);
  if (worst === 0) {
    const allLocal = spec.baseType === 'UserWidget' || active.every((f) => f.multiplayer.status === 'lokal');
    return { status: allLocal ? 'lokal' : 'ja', hinweis: allLocal ? 'Läuft nur lokal und verträgt sich mit Multiplayer.' : 'Mit dem Baustein Replikation multiplayerfähig.', limitedBy };
  }
  const first = catalog.featureById.get(limitedBy[0]!)!;
  return { status: worst === 1 ? 'eingeschraenkt' : 'nein', hinweis: first.multiplayer.hinweis, limitedBy };
}

/**
 * Prüft eine Klasse gegen die Regeln, z. B. nach dem Laden einer Datei, die von Hand geändert wurde.
 * Gibt Fehler zurück, ändert aber nichts.
 */
export function checkRules(catalog: Catalog, spec: ClassSpec): Issue[] {
  const issues: Issue[] = [];
  const base = { className: spec.name };
  if (!catalog.presetById.has(spec.preset)) {
    issues.push({ ...base, severity: 'error', code: 'preset', message: `Unbekanntes Preset ${spec.preset}.` });
    return issues;
  }
  for (const id of Object.keys(spec.features)) {
    const f = catalog.featureById.get(id);
    if (!f) {
      issues.push({ ...base, severity: 'error', code: 'feature', featureId: id, message: `Unbekannter Baustein ${id}.` });
      continue;
    }
    const reason = lockReason(catalog, spec, f);
    if (reason) issues.push({ ...base, severity: 'error', code: 'locked', featureId: id, message: `${f.label}: ${reason}` });
    for (const dep of f.benoetigt) {
      if (!(dep in spec.features)) {
        issues.push({ ...base, severity: 'error', code: 'requires', featureId: id, message: `${f.label} benötigt ${label(catalog, dep)}.` });
      }
    }
    for (const other of conflicts(catalog, spec, f)) {
      if (other > id) issues.push({ ...base, severity: 'error', code: 'excludes', featureId: id, message: `${f.label} verträgt sich nicht mit ${label(catalog, other)}.` });
    }
    const given = spec.features[id] ?? {};
    for (const key of Object.keys(given)) {
      if (!f.parameter.some((p) => p.key === key)) {
        issues.push({ ...base, severity: 'warning', code: 'unknown-param', featureId: id, message: `${f.label}: unbekannter Parameter ${key} wird ignoriert.` });
      }
    }
    for (const p of f.parameter) {
      const v = given[p.key];
      if (v === undefined) continue;
      if ((p.typ === 'float' || p.typ === 'int') && (typeof v !== 'number' || !Number.isFinite(v))) {
        issues.push({ ...base, severity: 'error', code: 'param', featureId: id, message: `${f.label}: ${p.label} muss eine Zahl sein.` });
      } else if (typeof v === 'number') {
        if (p.typ === 'int' && !Number.isInteger(v)) issues.push({ ...base, severity: 'error', code: 'param', featureId: id, message: `${f.label}: ${p.label} muss eine ganze Zahl sein.` });
        if (p.min !== undefined && v < p.min) issues.push({ ...base, severity: 'warning', code: 'param', featureId: id, message: `${f.label}: ${p.label} ist kleiner als ${p.min}.` });
        if (p.max !== undefined && v > p.max) issues.push({ ...base, severity: 'warning', code: 'param', featureId: id, message: `${f.label}: ${p.label} ist größer als ${p.max}.` });
      }
      if (p.typ === 'bool' && typeof v !== 'boolean') issues.push({ ...base, severity: 'error', code: 'param', featureId: id, message: `${f.label}: ${p.label} muss ja oder nein sein.` });
      if (p.typ === 'flugetappen' && typeof v !== 'string') issues.push({ ...base, severity: 'error', code: 'param', featureId: id, message: `${f.label}: ${p.label} muss eine Etappenliste sein.` });
      if (p.typ === 'enum' && !p.optionen?.some((o) => o.wert === v)) issues.push({ ...base, severity: 'error', code: 'param', featureId: id, message: `${f.label}: ${p.label} hat einen ungültigen Wert.` });
    }
  }
  return issues;
}
