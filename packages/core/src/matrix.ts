import type { BaseType, Catalog, ClassSpec, Project } from './types.js';
import { availability, createClass, disableFeature, enableFeature, setBaseType } from './rules.js';
import { listSources, listValueOptions } from './generator.js';

/**
 * Stellt Klassen für die Build-Testmatrix zusammen (NFR-01, docs/05-code-generierung.md):
 * je Preset und erlaubtem Grundtyp die Standardauswahl, "alles an", jeden Baustein allein und
 * paarweise Kombinationen aller Bausteine, die zusammen erlaubt sind. Alle Klassen landen in einem Projekt, damit ein Build
 * pro Runde reicht.
 */
export function buildMatrixProject(catalog: Catalog, moduleName = 'BcsMatrix'): Project {
  const classes: ClassSpec[] = [];
  const add = (spec: ClassSpec): void => {
    const key = `${spec.preset}|${spec.baseType}|${Object.keys(spec.features).sort().join(',')}`;
    if (seen.has(key)) return;
    seen.add(key);
    classes.push({ ...spec, name: `M${String(classes.length + 1).padStart(3, '0')}${cap(spec.preset)}${shortBase(spec.baseType)}` });
  };
  const seen = new Set<string>();

  for (const preset of catalog.presets) {
    const bases = new Set<BaseType>([preset.standardGrundtyp, 'Actor', 'ActorComponent', 'SceneComponent', 'UserWidget']);
    for (const base of bases) {
      const def = createClass(catalog, preset.id, 'X', base);
      if (base !== preset.standardGrundtyp && !Object.keys(def.features).length && preset.funktionen.length) continue;
      add(def);
      add(allOn(catalog, def));
    }
    // Paarweise: jedes Paar erlaubter Bausteine einmal gemeinsam an
    for (const base of bases) {
      const start = setBaseType(catalog, { name: 'X', preset: preset.id, baseType: preset.standardGrundtyp, features: {} }, base).spec;
      const ids = availability(catalog, start).filter((a) => a.available).map((a) => a.feature.id);
      // Jeder Baustein einmal allein (mit seinen Abhängigkeiten), damit auch "ohne die anderen" gebaut wird
      for (const id of ids) add(enableFeature(catalog, start, id).spec);
      for (let i = 0; i < ids.length; i++) {
        for (let j = i + 1; j < ids.length; j++) {
          let s = enableFeature(catalog, start, ids[i]!).spec;
          const r = enableFeature(catalog, s, ids[j]!);
          if (r.blocked) continue;
          s = r.spec;
          if (pairCovered(classes, preset.id, base, ids[i]!, ids[j]!)) continue;
          add(s);
        }
      }
    }
  }
  addParameterVariants(catalog, classes);
  const project: Project = { format: 'bcsproj', version: 1, module: moduleName, classes };
  wireInputs(catalog, project);
  return project;
}

/** Verbindet "Werte lesen" mit einer generierten Quelle und "Entscheidung" mit einem Wert, damit auch dieser Code gebaut wird. */
const FIND_MODES = ['owner', 'tag', 'class', 'reference'] as const;

function wireInputs(catalog: Catalog, project: Project): void {
  let wired = 0;
  for (const c of project.classes) {
    if ('consume' in c.features) {
      const usable = listSources(catalog, project, c.name).filter((s) => s.generated && s.key !== `gen:${c.name}`);
      // Reihum jede Art, die Quelle zu finden (FR-S03), abwechselnd mit einem Component und einem Actor als Quelle,
      // damit die Matrix alle Zweige baut.
      const find = FIND_MODES[wired % FIND_MODES.length]!;
      const wantActor = Math.floor(wired / FIND_MODES.length) % 2 === 1;
      const src = usable.find((s) => s.isActor === wantActor) ?? usable[0];
      wired++;
      if (src) c.features.consume = { ...c.features.consume, source: src.key, fields: src.fields.map((f) => f.name), find };
    }
  }
  for (const c of project.classes) {
    if ('decide' in c.features) {
      const opts = listValueOptions(catalog, project, c.name);
      const pick = opts.find((o) => o.key.startsWith('in:')) ?? opts[0];
      if (pick) c.features.decide = { ...c.features.decide, value: pick.key };
    }
  }
}

/**
 * Die Paar-Kombinationen oben ändern keine Parameter. Hier kommen die Parameter dazu, die anderen
 * Code erzeugen: Filter der Zielsuche (Tag, Klasse, beides, keiner) und das Ziel von „Auf Ziel ausrichten“
 * aus einer gelesenen Ausgabe, auch zusammen mit einem Ausrichtungspunkt von außen.
 */
function addParameterVariants(catalog: Catalog, classes: ClassSpec[]): void {
  const extra: ClassSpec[] = [];
  const detection = allOn(catalog, createClass(catalog, 'detection', 'X', 'SceneComponent'));
  const filters: Record<string, boolean>[] = [
    { useTag: false, useClass: true },
    { useTag: true, useClass: true },
    { useTag: false, useClass: false },
  ];
  for (const f of filters) {
    extra.push({ ...detection, features: { ...detection.features, finder: { ...detection.features.finder, ...f } } });
  }
  // Turmsystem mit Entscheidung (Mode) und gelesenen Werten: Zweige in CheckFire und LogTurret
  let turret = createClass(catalog, 'turret', 'X', 'SceneComponent');
  for (const id of ['consume', 'decide', 'tu_heat']) turret = enableFeature(catalog, turret, id).spec;
  extra.push(turret);
  // Turmsystem nur mit Grundgerüst, ohne Auslösen und ohne Zustand
  let bare = createClass(catalog, 'turret', 'X', 'SceneComponent');
  for (const id of ['tu_fire', 'tu_ammo', 'tu_zones', 'tu_debug', 'sys_state', 'sys_power']) bare = disableFeature(catalog, bare, id).spec;
  extra.push(bare);
  extra.forEach((spec, i) => classes.push({ ...spec, name: `MV${String(i + 1).padStart(2, '0')}${cap(spec.preset)}` }));
}

function allOn(catalog: Catalog, spec: ClassSpec): ClassSpec {
  let s = spec;
  for (const a of availability(catalog, s)) {
    if (a.available) s = enableFeature(catalog, s, a.feature.id).spec;
  }
  return s;
}

function pairCovered(classes: ClassSpec[], preset: string, base: BaseType, a: string, b: string): boolean {
  return classes.some((c) => c.preset === preset && c.baseType === base && a in c.features && b in c.features);
}

function cap(s: string): string {
  return s.charAt(0).toUpperCase() + s.slice(1);
}

function shortBase(t: BaseType): string {
  return { Actor: 'Actor', ActorComponent: 'Component', SceneComponent: 'SceneComponent', UserWidget: 'Widget', Pawn: 'Pawn', Character: 'Character' }[t];
}
