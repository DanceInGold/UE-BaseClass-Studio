import { isActorBase, isComponentBase } from './types.js';
import type { BaseType, Catalog, ClassSpec, ClassStamp, Feature, GeneratedFile, GenerateResult, Issue, ParamDef, ParamValue, Project, Replacement, Workspace, WorkspaceCppClass } from './types.js';
import { BASE_INFO, apiMacro, asciiText, checkClassName, classNames, shortName, tagText, type ClassNames } from './names.js';
import { checkRules, orderedActive, resolvedParams } from './rules.js';
import { renderTemplate, TemplateError } from './template.js';
import { canonicalJson, fnv1a } from './hash.js';
import { stampContent } from './stamp.js';
import { TOOL_NAME, TOOL_VERSION } from './version.js';
import { checkUhtRules, VERIFIED_UNITS } from './uht.js';
import { checkPlacement } from './placement.js';
import { collectInput, renderInput, type InputModel } from './input.js';
import { targetDir } from './plan.js';
import { renderFlightStages } from './flightStages.js';

export const SHARED_HEADER = 'BCS_SharedTypes';
export const GENERATED_DIR = 'Generated';

const NUMERIC = new Set(['bool', 'int32', 'float', 'double', 'uint8', 'int64']);

export interface Output {
  type: string;
  name: string;
  expr: string;
  featureId: string;
  /** Anfangswert in der Daten-Struct, leer wenn der Typ von selbst sauber startet. */
  init: string;
  label?: string;
  unit?: string;
}

export interface SourceField {
  type: string;
  name: string;
}

/** Eine Quelle für „Werte lesen von …“ (FR-S02). */
export interface SourceOption {
  /** `gen:<Klassenname>` oder `cpp:<C++-Klasse>` */
  key: string;
  label: string;
  generated: boolean;
  /** C++-Typ, über den gesucht wird. Bei generierten Klassen die Base. */
  type: string;
  short: string;
  include: string;
  isActor: boolean;
  fields: SourceField[];
  dataStruct?: string;
  event?: string;
}

export interface ValueOption {
  key: string;
  label: string;
  expr: string;
}

interface ClassModel {
  spec: ClassSpec;
  names: ClassNames;
  active: Feature[];
  params: Record<string, Record<string, ParamValue>>;
  outputs: Output[];
  provides: boolean;
  input: InputModel | null;
}

type SlotName =
  | 'includesH' | 'includesCpp' | 'forward' | 'publicProperties' | 'publicFunctions'
  | 'protectedProperties' | 'protectedFunctions' | 'ctor' | 'beginPlay' | 'tick'
  | 'definitions' | 'endPlay' | 'replicated' | 'interfaces';
const SLOT_NAMES: SlotName[] = [
  'includesH', 'includesCpp', 'forward', 'publicProperties', 'publicFunctions',
  'protectedProperties', 'protectedFunctions', 'ctor', 'beginPlay', 'tick', 'definitions', 'endPlay', 'replicated', 'interfaces',
];

interface SharedOut {
  key: string;
  code: string;
  includes: string[];
}

interface Rendered {
  slots: Record<SlotName, string[]>;
  shared: SharedOut[];
}

function emptyRendered(): Rendered {
  return { slots: Object.fromEntries(SLOT_NAMES.map((s) => [s, []])) as unknown as Record<SlotName, string[]>, shared: [] };
}

// ---------------------------------------------------------------------------------------------
// Werte und Ausdrücke je Grundtyp
// ---------------------------------------------------------------------------------------------

const LOCATION: Record<BaseType, string> = {
  Actor: 'GetActorLocation()',
  SceneComponent: 'GetComponentLocation()',
  ActorComponent: 'GetOwner()->GetActorLocation()',
  UserWidget: 'FVector::ZeroVector',
  Pawn: 'GetActorLocation()',
  Character: 'GetActorLocation()',
};
const OWNER: Record<BaseType, string> = {
  Actor: 'this',
  SceneComponent: 'GetOwner()',
  ActorComponent: 'GetOwner()',
  UserWidget: 'GetOwningPlayerPawn()',
  Pawn: 'this',
  Character: 'this',
};
const AUTHORITY: Record<BaseType, string> = {
  Actor: 'HasAuthority()',
  SceneComponent: 'GetOwner()->HasAuthority()',
  ActorComponent: 'GetOwner()->HasAuthority()',
  UserWidget: 'false',
  Pawn: 'HasAuthority()',
  Character: 'HasAuthority()',
};
const FORWARD: Record<BaseType, string> = {
  Actor: 'GetActorForwardVector()',
  SceneComponent: 'GetForwardVector()',
  ActorComponent: 'GetOwner()->GetActorForwardVector()',
  UserWidget: 'FVector::ForwardVector',
  Pawn: 'GetActorForwardVector()',
  Character: 'GetActorForwardVector()',
};

export function floatLiteral(n: number): string {
  if (!Number.isFinite(n)) return '0.f';
  const s = String(n);
  if (/e/i.test(s)) return `${s}f`;
  return s.includes('.') ? `${s}f` : `${s}.f`;
}

function formatParam(def: ParamDef, value: ParamValue | undefined): string | number | boolean {
  const v = value ?? def.standard;
  switch (def.typ) {
    case 'float':
      return floatLiteral(typeof v === 'number' ? v : Number(v));
    case 'int':
      return String(Math.trunc(typeof v === 'number' ? v : Number(v) || 0));
    case 'bool':
      return v === true ? 'true' : 'false';
    case 'tag':
      return tagText(String(v)) || 'None';
    case 'string':
      return asciiText(String(v));
    case 'enum': {
      const s = String(v);
      return def.optionen?.some((o) => o.wert === s) ? s : String(def.standard);
    }
    case 'flugetappen':
      return renderFlightStages(v);
    case 'felder':
      return Array.isArray(v) ? v.join(',') : String(v);
    default:
      return String(v);
  }
}

function defaultInit(type: string, standard?: string): string {
  if (standard) return ` = ${standard}`;
  switch (type) {
    case 'bool': return ' = false';
    case 'int32': case 'int64': case 'uint8': return ' = 0';
    case 'float': return ' = 0.f';
    case 'double': return ' = 0.0';
    case 'FVector': return ' = FVector::ZeroVector';
    case 'FRotator': return ' = FRotator::ZeroRotator';
    case 'FName': return ' = NAME_None';
    default: return '';
  }
}

function textExpr(type: string, expr: string): string {
  switch (type) {
    case 'bool': return `FText::FromString(${expr} ? TEXT("Yes") : TEXT("No"))`;
    case 'int32': case 'int64': case 'uint8': return `FText::AsNumber(${expr})`;
    case 'float': case 'double': return `FText::AsNumber(${expr}, &Format)`;
    case 'FName': return `FText::FromName(${expr})`;
    case 'FString': return `FText::FromString(${expr})`;
    case 'FText': return expr;
    default:
      // Listen und Zeiger zeigt ein Text nur als Anzahl bzw. Name, Enums als Zahl.
      if (type.startsWith('TArray<')) return `FText::AsNumber(${expr}.Num())`;
      if (type.startsWith('TObjectPtr<')) return `FText::FromString(GetNameSafe(${expr}))`;
      if (/^E[A-Z]/.test(type)) return `FText::AsNumber(static_cast<int32>(${expr}))`; return `FText::FromString(${expr}.ToString())`;
  }
}

// ---------------------------------------------------------------------------------------------
// Modell pro Klasse
// ---------------------------------------------------------------------------------------------

function baseContext(catalog: Catalog, model: Pick<ClassModel, 'spec' | 'names'>, moduleName: string): Record<string, unknown> {
  const t = model.spec.baseType;
  const has: Record<string, boolean> = {};
  for (const f of catalog.features) has[f.id] = f.id in model.spec.features;
  return {
    Class: model.names.base,
    UserClass: model.names.user,
    Short: model.names.short,
    Api: apiMacro(moduleName),
    Module: moduleName,
    Location: LOCATION[t],
    Owner: OWNER[t],
    OwnerName: isActorBase(t) ? 'GetName()' : 'GetOwner()->GetName()',
    ItemOwnerName: isActorBase(t) ? 'Item.GetName()' : 'Item.GetOwner()->GetName()',
    HasAuthority: AUTHORITY[t],
    Forward: FORWARD[t],
    ModeEnum: `E${model.names.short}Mode`,
    DataStruct: `F${model.names.short}Data`,
    base: {
      actor: isActorBase(t),
      pawn: t === 'Pawn' || t === 'Character',
      character: t === 'Character',
      component: isComponentBase(t),
      actorComponent: t === 'ActorComponent',
      scene: t === 'SceneComponent',
      widget: t === 'UserWidget',
      transform: BASE_INFO[t].hasTransform,
    },
    has,
  };
}

/**
 * Schalter für Bedingungen in Code-Schnipseln: `flag.<baustein>.<parameter>` ist bei Bool-Parametern
 * true oder false, bei Enum-Parametern gibt es `flag.<baustein>.<parameter>.<option>`. Die Vorlagensprache
 * hat keine Vergleiche, deshalb rechnet der Generator das vorab aus.
 */
function paramFlags(model: ClassModel): Record<string, Record<string, unknown>> {
  const out: Record<string, Record<string, unknown>> = {};
  for (const f of model.active) {
    const flags: Record<string, unknown> = {};
    for (const p of f.parameter) {
      const v = model.params[f.id]?.[p.key] ?? p.standard;
      if (p.typ === 'bool') flags[p.key] = v === true;
      else if (p.typ === 'enum') flags[p.key] = Object.fromEntries((p.optionen ?? []).map((o) => [o.wert, o.wert === String(v)]));
    }
    out[f.id] = flags;
  }
  return out;
}

function formattedParams(f: Feature, given: Record<string, ParamValue>): Record<string, string | number | boolean> {
  const out: Record<string, string | number | boolean> = {};
  for (const p of f.parameter) out[p.key] = formatParam(p, given[p.key]);
  return out;
}

function buildModel(catalog: Catalog, spec: ClassSpec, moduleName: string, issues: Issue[]): ClassModel {
  const names = classNames(spec.name, spec.baseType);
  const active = orderedActive(catalog, spec);
  const params: Record<string, Record<string, ParamValue>> = {};
  for (const f of active) params[f.id] = resolvedParams(f, spec.features[f.id]);

  const outputs: Output[] = [];
  if (spec.baseType !== 'UserWidget') {
    const ctx = baseContext(catalog, { spec, names }, moduleName);
    for (const f of active) {
      for (const o of f.ausgaben) {
        let expr = o.ausdruck;
        try {
          expr = renderTemplate(o.ausdruck, { ...ctx, param: formattedParams(f, params[f.id] ?? {}) });
        } catch (e) {
          issues.push({ severity: 'error', code: 'template', className: spec.name, featureId: f.id, message: `${f.label}, Ausgabe ${o.name}: ${(e as Error).message}` });
        }
        if (outputs.some((x) => x.name === o.name)) {
          issues.push({ severity: 'error', code: 'output', className: spec.name, featureId: f.id, message: `Ausgabe ${o.name} kommt doppelt vor.` });
          continue;
        }
        if (o.name === 'Timestamp') {
          issues.push({ severity: 'error', code: 'output', className: spec.name, featureId: f.id, message: 'Eine Ausgabe darf nicht Timestamp heißen.' });
          continue;
        }
        outputs.push({ type: o.typ, name: o.name, expr, featureId: f.id, init: defaultInit(o.typ, o.standard), ...(o.label ? { label: o.label } : {}), ...(o.einheit ? { unit: o.einheit } : {}) });
      }
    }
  }
  const input = spec.baseType === 'UserWidget' ? null : collectInput(active, spec.name, issues);
  return { spec, names, active, params, outputs, provides: outputs.length > 0, input };
}

const ACTOR_KINDS = new Set(['Actor', 'Pawn', 'Character']);
const COMPONENT_KINDS = new Set(['ActorComponent', 'SceneComponent']);

function sourcesFromModels(models: ClassModel[], workspace: Workspace | undefined, self: string): SourceOption[] {
  const out: SourceOption[] = [];
  for (const m of models) {
    if (m.spec.name === self || !m.provides) continue;
    out.push({
      key: `gen:${m.spec.name}`,
      label: `${m.names.user} (generiert)`,
      generated: true,
      type: m.names.base,
      short: m.names.short,
      include: `${m.names.baseFile}.h`,
      isActor: isActorBase(m.spec.baseType),
      fields: m.outputs.map((o) => ({ type: o.type, name: o.name })),
      dataStruct: `F${m.names.short}Data`,
      event: `On${m.names.short}DataChanged`,
    });
  }
  for (const c of workspace?.cppClasses ?? []) {
    if (!ACTOR_KINDS.has(c.kind) && !COMPONENT_KINDS.has(c.kind)) continue;
    const bare = c.name.replace(/^[AU](?=[A-Z])/, '');
    out.push({
      key: `cpp:${c.name}`,
      label: `${c.name} (vorhandenes C++)`,
      generated: false,
      type: c.name,
      short: shortName(bare),
      include: c.include,
      isActor: ACTOR_KINDS.has(c.kind),
      fields: c.properties.map((p) => ({ type: p.type, name: p.name })),
    });
  }
  return out;
}

/** Mögliche Quellen für eine Klasse im Projekt, für die Auswahl in der Oberfläche. */
export function listSources(catalog: Catalog, project: Project, className: string, workspace?: Workspace): SourceOption[] {
  const models = project.classes.map((c) => buildModel(catalog, c, project.module, []));
  return sourcesFromModels(models, workspace, className);
}

/** Werte, nach denen „Entscheidung nach Werten“ schalten kann. */
export function listValueOptions(catalog: Catalog, project: Project, className: string, workspace?: Workspace): ValueOption[] {
  const models = project.classes.map((c) => buildModel(catalog, c, project.module, []));
  const model = models.find((m) => m.spec.name === className);
  if (!model) return [];
  return valueOptions(model, consumeInfo(model, sourcesFromModels(models, workspace, className)).fields);
}

function valueOptions(model: ClassModel, fields: { type: string; name: string; expr: string }[]): ValueOption[] {
  return [
    ...model.outputs.filter((o) => NUMERIC.has(o.type)).map((o) => ({ key: `own:${o.name}`, label: `eigener Wert: ${o.name}`, expr: o.expr })),
    ...fields.filter((f) => NUMERIC.has(f.type)).map((f) => ({ key: `in:${f.name}`, label: `gelesener Wert: ${f.name}`, expr: f.expr })),
  ];
}

interface ConsumeInfo {
  source: SourceOption | null;
  fields: { type: string; name: string; expr: string; init: string; textExpr: string }[];
  missing: string[];
}

/** Wie die Quelle gefunden wird (FR-S03). Die Vorlagensprache kennt kein "und", darum stehen die Kombinationen hier. */
function findContext(mode: string, valid: boolean, sourceIsActor: boolean, widget: boolean): Record<string, boolean> {
  const byTag = valid && mode === 'tag';
  const byClass = valid && mode === 'class';
  const byReference = valid && mode === 'reference';
  // Ungültige Werte meldet schon die Prüfung der Parameter als Fehler.
  const byOwner = valid && !byTag && !byClass && !byReference;
  return {
    byOwner,
    byTag,
    byClass,
    byReference,
    /** Property für die Actor-Klasse: nur nötig, wenn die Quelle ein Component ist. */
    classProp: byClass && !sourceIsActor,
    refPlaced: byReference && !widget,
    refWidget: byReference && widget,
    needsActor: byClass || byReference,
    needsStatics: byTag || byClass,
  };
}

function consumeInfo(model: ClassModel, sources: SourceOption[]): ConsumeInfo {
  const p = model.params.consume;
  if (!p) return { source: null, fields: [], missing: [] };
  const source = sources.find((s) => s.key === p.source) ?? null;
  if (!source) return { source: null, fields: [], missing: [] };
  const wanted = Array.isArray(p.fields) ? p.fields : [];
  const fields = source.fields
    .filter((f) => wanted.includes(f.name))
    .map((f) => {
      const expr = source.generated ? `Last${source.short}Data.${f.name}` : `Src${f.name}`;
      return { type: f.type, name: f.name, expr, init: defaultInit(f.type), textExpr: textExpr(f.type, expr) };
    });
  const missing = wanted.filter((w) => !source.fields.some((f) => f.name === w));
  return { source, fields, missing };
}

// ---------------------------------------------------------------------------------------------
// Rendern
// ---------------------------------------------------------------------------------------------

function renderFeature(f: Feature, ctx: Record<string, unknown>, into: Rendered, issues: Issue[], className: string): void {
  const local: Rendered = emptyRendered();
  try {
    for (const slot of SLOT_NAMES) {
      for (const entry of f.slots[slot] ?? []) {
        const text = renderTemplate(entry, ctx);
        if (text.trim()) local.slots[slot].push(text);
      }
    }
    for (const st of f.slots.sharedTypes ?? []) {
      local.shared.push({ key: renderTemplate(st.key, ctx), code: renderTemplate(st.code, ctx), includes: st.includes ?? [] });
    }
  } catch (e) {
    const msg = e instanceof TemplateError ? e.message : String(e);
    issues.push({ severity: 'error', code: 'template', className, featureId: f.id, message: `${f.label}: ${msg}` });
    return;
  }
  for (const slot of SLOT_NAMES) into.slots[slot].push(...local.slots[slot]);
  into.shared.push(...local.shared);
}

/** Einheit für Code: ASCII, Grad als deg wie in Unreal. */
export function unitText(unit: string): string {
  return asciiText(unit.replace(/°/g, 'deg').replace(/²/g, '2').replace(/³/g, '3'));
}

/**
 * Meta einer Ausgabe in der Daten-Struct: Anzeigename, Einheit für die Werteliste (BcsUnit, beliebig) und
 * Units nur, wenn Unreal sie sicher kennt (sonst bricht UHT ab, siehe uht.ts).
 */
function outputMeta(o: Output): string {
  const parts: string[] = [];
  if (o.label) parts.push(`DisplayName="${asciiText(o.label)}"`);
  if (o.unit) {
    const unit = unitText(o.unit);
    if (VERIFIED_UNITS.includes(unit)) parts.push(`Units="${unit}"`);
    parts.push(`BcsUnit="${unit}"`);
  }
  return parts.length ? `, meta=(${parts.join(', ')})` : '';
}

/** Daten-Struct, Getter, Event und PublishData für Klassen mit Ausgaben (FR-S01). */
function renderProvider(model: ClassModel, api: string, rep: boolean, into: Rendered): void {
  const S = model.names.short;
  const D = `F${S}Data`;
  const E = `FOn${S}DataChanged`;
  const ev = `On${S}DataChanged`;
  const C = model.names.base;
  const fields = model.outputs
    .map((o) => `\tUPROPERTY(BlueprintReadOnly, Category="Data"${outputMeta(o)})\n\t${o.type} ${o.name}${o.init};\n`)
    .join('\n');
  into.shared.push({
    key: D,
    includes: [],
    code: `/** Outputs of ${C}. Marked BcsData, so the value list of a terminal offers its fields in the editor. */\nUSTRUCT(BlueprintType, meta=(BcsData))\nstruct ${api} ${D}\n{\n\tGENERATED_BODY()\n\n${fields}\n\tUPROPERTY(BlueprintReadOnly, Category="Data")\n\tdouble Timestamp = 0.0;\n};\n\nDECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(${E}, const ${D}&, Data);`,
  });
  const s = into.slots;
  s.publicProperties.push(
    `UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Output", meta=(ClampMin="0.01", Units="s"))\nfloat DataInterval = 0.1f;`,
    `UPROPERTY(BlueprintAssignable, Category="Output")\n${E} ${ev};`,
  );
  s.publicFunctions.push(`UFUNCTION(BlueprintPure, Category="Output")\n${D} GetData() const { return Data; }`);
  s.protectedProperties.push(
    `UPROPERTY(${rep ? 'ReplicatedUsing=OnRep_Data, ' : ''}VisibleInstanceOnly, BlueprintReadOnly, Category="Output")\n${D} Data;`,
    'FTimerHandle DataTimer;',
  );
  s.protectedFunctions.push('void PublishData();');
  if (rep) s.protectedFunctions.push('UFUNCTION()\nvoid OnRep_Data();');
  s.beginPlay.push('GetWorld()->GetTimerManager().SetTimer(DataTimer, this, &ThisClass::PublishData, DataInterval, true, 0.f);');
  s.includesCpp.push('Engine/World.h', 'TimerManager.h');

  const assign = model.outputs.map((o) => `\tNewData.${o.name} = ${o.expr};\n`).join('');
  const compare = model.outputs.map((o) => `NewData.${o.name} != Data.${o.name}`).join('\n\t\t|| ');
  const auth = (rep ? `\tif (!${AUTHORITY[model.spec.baseType]})\n\t{\n\t\treturn;\n\t}\n` : '')
    + (isComponentBase(model.spec.baseType) ? '\tif (!IsBcsEnabled())\n\t{\n\t\treturn;\n\t}\n' : '');
  s.definitions.push(
    `void ${C}::PublishData()\n{\n${auth}\t${D} NewData;\n${assign}\tconst bool bChanged = ${compare};\n\tif (!bChanged)\n\t{\n\t\treturn;\n\t}\n\tNewData.Timestamp = GetWorld()->GetTimeSeconds();\n\tData = NewData;\n\t${ev}.Broadcast(Data);\n}`,
  );
  if (rep) {
    s.definitions.push(`void ${C}::OnRep_Data()\n{\n\t${ev}.Broadcast(Data);\n}`);
    s.replicated.push('Data');
  }
}

function indent(text: string, tabs = 1): string {
  const pad = '\t'.repeat(tabs);
  return text
    .split('\n')
    .map((l) => (l.length === 0 || l.startsWith('#') ? l : pad + l))
    .join('\n');
}

function uniq(list: string[]): string[] {
  return [...new Set(list)];
}

function tickSignature(t: BaseType): { decl: string; def: (cls: string) => string; superCall: string } {
  switch (t) {
    case 'Actor':
    case 'Pawn':
    case 'Character':
      return { decl: 'virtual void Tick(float DeltaTime) override;', def: (c) => `void ${c}::Tick(float DeltaTime)`, superCall: 'Super::Tick(DeltaTime);' };
    case 'UserWidget':
      return {
        decl: 'virtual void NativeTick(const FGeometry& MyGeometry, float DeltaTime) override;',
        def: (c) => `void ${c}::NativeTick(const FGeometry& MyGeometry, float DeltaTime)`,
        superCall: 'Super::NativeTick(MyGeometry, DeltaTime);',
      };
    default:
      return {
        decl: 'virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;',
        def: (c) => `void ${c}::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)`,
        superCall: 'Super::TickComponent(DeltaTime, TickType, ThisTickFunction);',
      };
  }
}

/**
 * An/Aus-Schalter für jede Klasse. Components: `bStartEnabled` im Details-Panel, `SetComponentEnabled`,
 * `IsComponentEnabled` und `bcs.<Kurzname>.Enable`. Aus heißt deaktiviert (Activate/Deactivate): kein Tick,
 * Timer der Bausteine fragen `IsBcsEnabled()` und tun nichts. Andere Grundtypen bekommen nur `IsBcsEnabled()`,
 * damit Bausteine überall dieselbe Abfrage nutzen.
 */
function renderEnableSwitch(t: BaseType, cls: string, short: string, into: Rendered): void {
  const s = into.slots;
  if (!isComponentBase(t)) {
    s.protectedFunctions.push('/** Always true here. Components return IsActive(), so their timers pause while switched off. */\nbool IsBcsEnabled() const { return true; }');
    return;
  }
  s.publicProperties.push('/** Simple on/off switch. Off: no tick, no timers, no output. Same as Activate/Deactivate. At runtime: SetComponentEnabled or bcs.' + short + '.Enable 0|1. */\nUPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Component")\nbool bStartEnabled = true;');
  s.publicFunctions.push(
    '/** Switches the whole component on or off. */\nUFUNCTION(BlueprintCallable, Category="Component")\nvoid SetComponentEnabled(bool bEnabled);',
    'UFUNCTION(BlueprintPure, Category="Component")\nbool IsComponentEnabled() const { return IsActive(); }',
  );
  s.protectedFunctions.push('bool IsBcsEnabled() const { return IsActive(); }');
  s.ctor.push('bAutoActivate = true;');
  s.beginPlay.push('if (!bStartEnabled)\n{\n\tSetComponentEnabled(false);\n}');
  s.includesCpp.push('HAL/IConsoleManager.h', 'UObject/UObjectIterator.h');
  s.definitions.push(
    `void ${cls}::SetComponentEnabled(bool bEnabled)\n{\n\tif (bEnabled)\n\t{\n\t\tActivate(false);\n\t}\n\telse\n\t{\n\t\tDeactivate();\n\t}\n}`,
    `#if !UE_BUILD_SHIPPING\nstatic FAutoConsoleCommandWithWorldAndArgs G${short}EnableCommand(\n\tTEXT("bcs.${short}.Enable"),\n\tTEXT("bcs.${short}.Enable <0|1|toggle> [ActorFilter]: switch every ${short} on or off."),\n\tFConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)\n{\n\tconst FString Mode = Args.Num() > 0 ? Args[0] : FString(TEXT("toggle"));\n\tconst FString Filter = Args.Num() > 1 ? Args[1] : FString();\n\tfor (TObjectIterator<${cls}> It; It; ++It)\n\t{\n\t\tif (It->IsTemplate() || It->GetWorld() != World || !It->GetOwner())\n\t\t{\n\t\t\tcontinue;\n\t\t}\n\t\tif (!Filter.IsEmpty() && !It->GetOwner()->GetName().Contains(Filter))\n\t\t{\n\t\t\tcontinue;\n\t\t}\n\t\tconst bool bOn = Mode == TEXT("toggle") ? !It->IsComponentEnabled() : FCString::Atoi(*Mode) != 0;\n\t\tIt->SetComponentEnabled(bOn);\n\t\tUE_LOG(LogTemp, Display, TEXT("%s.%s: %s"), *It->GetOwner()->GetName(), *It->GetName(), bOn ? TEXT("enabled") : TEXT("disabled"));\n\t}\n}));\n#endif`,
  );
}

interface ClassOutput {
  files: GeneratedFile[];
  shared: (SharedOut & { className: string })[];
  stamp: ClassStamp;
}

function generateClass(
  catalog: Catalog,
  project: Project,
  model: ClassModel,
  sources: SourceOption[],
  issues: Issue[],
): ClassOutput {
  const { spec, names } = model;
  const t = spec.baseType;
  const api = apiMacro(project.module);
  const widget = t === 'UserWidget';
  const preset = catalog.presetById.get(spec.preset);
  const rep = 'rep' in spec.features;

  const consume = consumeInfo(model, sources);
  if ('consume' in spec.features) {
    if (!consume.source) {
      issues.push({ severity: 'warning', code: 'source', className: spec.name, featureId: 'consume', message: '„Werte lesen von …“ hat keine gültige Quelle. Es wird kein Lese-Code erzeugt.' });
    } else {
      if (!consume.fields.length) issues.push({ severity: 'warning', code: 'source', className: spec.name, featureId: 'consume', message: '„Werte lesen von …“: noch kein Wert ausgewählt.' });
      for (const m of consume.missing) issues.push({ severity: 'warning', code: 'source', className: spec.name, featureId: 'consume', message: `Die Quelle hat keinen Wert ${m} (mehr).` });
    }
  }
  if ('ui_bind' in spec.features && !consume.fields.length) {
    issues.push({ severity: 'warning', code: 'source', className: spec.name, featureId: 'ui_bind', message: '„Gelesene Werte anzeigen“ braucht mindestens einen gelesenen Wert.' });
  }

  let decide = { expr: '0.f', label: 'no value selected' };
  if ('decide' in spec.features) {
    const want = String(model.params.decide?.value ?? '');
    const opt = valueOptions(model, consume.fields).find((o) => o.key === want);
    if (opt) decide = { expr: `static_cast<float>(${opt.expr})`, label: want.replace(/^own:/, '').replace(/^in:/, 'read ') };
    else issues.push({ severity: 'warning', code: 'decide', className: spec.name, featureId: 'decide', message: '„Entscheidung nach Werten“: bitte einen Wert wählen. Bis dahin vergleicht sie 0.' });
  }

  // Ziel für „Auf Ziel ausrichten“: eigene Zielsuche oder eine gelesene Ausgabe (z. B. SelectedTarget).
  let aim = { expr: 'GetBestTarget()', input: false };
  if ('rotate' in spec.features) {
    if (model.params.rotate?.targetFrom === 'input') {
      const field = consume.fields.find((f) => f.type === 'TObjectPtr<AActor>' || f.type === 'AActor*');
      if (field) aim = { expr: field.type === 'AActor*' ? field.expr : `${field.expr}.Get()`, input: true };
      else {
        aim = { expr: 'nullptr', input: true };
        issues.push({ severity: 'warning', code: 'aim', className: spec.name, featureId: 'rotate', message: '„Auf Ziel ausrichten“ soll ein gelesenes Ziel nutzen, aber „Werte lesen von …“ liest keinen Actor (z. B. SelectedTarget). Es wird nicht gedreht.' });
      }
    } else if (!('finder' in spec.features)) {
      aim = { expr: 'nullptr', input: false };
      issues.push({ severity: 'warning', code: 'aim', className: spec.name, featureId: 'rotate', message: '„Auf Ziel ausrichten“ hat ohne „Ziele mit Tag finden“ kein Ziel. Entweder die Zielsuche einschalten oder das Ziel von einem gelesenen Wert nehmen.' });
    }
  }

  const src = consume.source;
  const ctxBase = {
    ...baseContext(catalog, model, project.module),
    provides: model.provides,
    src: {
      valid: !!src,
      generated: !!src?.generated,
      polled: !!src && !src.generated,
      type: src?.type ?? '',
      short: src?.short ?? '',
      var: src ? `${src.short}Source` : '',
      include: src?.include ?? '',
      isActor: !!src?.isActor,
      dataStruct: src?.dataStruct ?? '',
      event: src?.event ?? '',
    },
    find: findContext(String(model.params.consume?.find ?? 'owner'), !!src, !!src?.isActor, widget),
    fields: consume.fields,
    decide,
    aim,
    flag: paramFlags(model),
    params: Object.fromEntries(model.active.map((f) => [f.id, formattedParams(f, model.params[f.id] ?? {})])),
  };

  // Replizierte Properties vorab sammeln, damit der Baustein "rep" sie kennt.
  const repProps: string[] = [];
  if (rep) {
    for (const f of model.active) {
      for (const r of f.slots.replicated ?? []) {
        const name = renderTemplate(r, { ...ctxBase, param: ctxBase.params[f.id] });
        if (name.trim()) repProps.push(name.trim());
      }
    }
    if (model.provides) repProps.push('Data');
  }

  const out = emptyRendered();
  for (const f of model.active) {
    renderFeature(f, { ...ctxBase, repProps, param: ctxBase.params[f.id] ?? {} }, out, issues, spec.name);
  }
  if (model.provides) renderProvider(model, api, rep, out);
  if (model.input) {
    const inp = renderInput(model.input, names.base, names.short, OWNER[t]);
    for (const k of Object.keys(inp) as (keyof typeof inp)[]) out.slots[k].push(...inp[k]);
  }
  renderEnableSwitch(t, names.base, names.short, out);

  const s = out.slots;
  const tick = s.tick;
  const begin = widget ? 'NativeConstruct' : 'BeginPlay';
  const sig = tickSignature(t);
  const usesShared = out.shared.length > 0 || !!src?.generated;

  const hashInput = canonicalJson({
    tool: TOOL_VERSION,
    module: project.module,
    name: spec.name,
    baseType: t,
    preset: { id: spec.preset, version: preset?.version ?? 0 },
    features: model.active.map((f) => ({ id: f.id, version: f.version, params: model.params[f.id] })),
    source: src ? { key: src.key, fields: src.fields } : null,
  });
  const hash = fnv1a(hashInput);
  const stamp: ClassStamp = {
    tool: TOOL_VERSION,
    preset: { id: spec.preset, version: preset?.version ?? 0 },
    features: Object.fromEntries(model.active.map((f) => [f.id, f.version])),
    input: hash,
    settings: fnv1a(canonicalJson({ module: project.module, name: spec.name, baseType: t, params: model.active.map((f) => ({ id: f.id, params: model.params[f.id] })) })),
    source: src ? fnv1a(canonicalJson({ key: src.key, fields: src.fields })) : '',
  };
  const banner = [
    `// Generated by ${TOOL_NAME} ${TOOL_VERSION} - preset ${spec.preset} v${preset?.version ?? 0} - input ${hash}`,
    `// Do not edit. Put your own logic into ${names.user}.`,
  ];

  // ---- Header der Base
  const ucls = 'UCLASS(Abstract)';
  const pub: string[] = [];
  if (!widget) pub.push(`${names.base}();`);
  const pubProps = s.publicProperties;
  const pubFuncs = s.publicFunctions;
  const body: string[] = ['public:'];
  if (pub.length) body.push(indent(pub.join('\n')), '');
  if (pubProps.length) body.push(indent(pubProps.join('\n\n')), '');
  if (pubFuncs.length) body.push(indent(pubFuncs.join('\n\n')), '');
  const end = widget ? 'NativeDestruct' : 'EndPlay';
  body.push('protected:', indent(`virtual void ${begin}() override;`));
  if (s.endPlay.length) body.push(indent(widget ? 'virtual void NativeDestruct() override;' : 'virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;'));
  if (tick.length) body.push(indent(sig.decl));
  if (s.protectedProperties.length) body.push('', indent(s.protectedProperties.join('\n\n')));
  if (s.protectedFunctions.length) body.push('', indent(s.protectedFunctions.join('\n\n')));

  const forward = uniq(s.forward.map((x) => x.trim()));
  const header = [
    ...banner,
    '#pragma once',
    '',
    '#include "CoreMinimal.h"',
    `#include "${BASE_INFO[t].include}"`,
    ...(usesShared ? [`#include "${SHARED_HEADER}.h"`] : []),
    ...uniq(s.includesH).map((i) => `#include "${i}"`),
    `#include "${names.baseFile}.generated.h"`,
    '',
    ...(forward.length ? [...forward.map((f) => `class ${f};`), ''] : []),
    ucls,
    `class ${api} ${names.base} : public ${BASE_INFO[t].cppClass}${uniq(s.interfaces.map((i) => i.trim()).filter(Boolean)).map((i) => `, public ${i}`).join('')}`,
    '{',
    '\tGENERATED_BODY()',
    '',
    ...body,
    '};',
    '',
  ].join('\n');

  // ---- Quelle der Base
  const ctorBody = widget ? [] : [
    `${names.base}::${names.base}()`,
    '{',
    `\t${isActorBase(t) ? 'PrimaryActorTick' : 'PrimaryComponentTick'}.bCanEverTick = ${tick.length ? 'true' : 'false'};`,
    ...s.ctor.map((l) => indent(l)),
    '}',
    '',
  ];
  const beginBody = [`void ${names.base}::${begin}()`, '{', `\tSuper::${begin}();`, ...s.beginPlay.map((l) => indent(l)), '}', ''];
  const endBody = !s.endPlay.length ? [] : widget
    ? [`void ${names.base}::NativeDestruct()`, '{', ...s.endPlay.map((l) => indent(l)), `\tSuper::NativeDestruct();`, '}', '']
    : [`void ${names.base}::${end}(const EEndPlayReason::Type EndPlayReason)`, '{', ...s.endPlay.map((l) => indent(l)), `\tSuper::${end}(EndPlayReason);`, '}', ''];
  const tickBody = tick.length ? [sig.def(names.base), '{', `\t${sig.superCall}`, ...tick.map((l) => indent(l)), '}', ''] : [];
  const defs = s.definitions.length ? [s.definitions.join('\n\n'), ''] : [];
  const cppCode = [...ctorBody, ...beginBody, ...endBody, ...tickBody, ...defs].join('\n');

  // Includes, die sich aus der Verwendung ergeben (IWYU), plus die der Bausteine.
  const autoIncludes: string[] = [];
  if (cppCode.includes('GetWorld()')) autoIncludes.push('Engine/World.h');
  if (cppCode.includes('GetTimerManager()')) autoIncludes.push('TimerManager.h');
  if (!isActorBase(t) && /GetOwner\(\)|AActor/.test(cppCode)) autoIncludes.push('GameFramework/Actor.h');
  const cppIncludes = uniq([...s.includesCpp, ...autoIncludes].map((i) => i.trim()).filter(Boolean)).sort();

  const cpp = [
    ...banner,
    `#include "${names.baseFile}.h"`,
    '',
    ...cppIncludes.map((i) => `#include "${i}"`),
    ...(cppIncludes.length ? [''] : []),
    cppCode,
  ].join('\n').replace(/\n{3,}/g, '\n\n');

  // ---- Eigene Unterklasse (gehört dem Nutzer)
  const group = preset?.klassenGruppe ?? 'Custom';
  const userUclass = isActorBase(t)
    ? 'UCLASS(Blueprintable)'
    : widget
      ? 'UCLASS()'
      : `UCLASS(ClassGroup=(${group}), Blueprintable, meta=(BlueprintSpawnableComponent))`;
  const userBanner = `// Created once by ${TOOL_NAME}. This file is yours and is never overwritten.`;
  const userHeader = [
    userBanner,
    '#pragma once',
    '',
    '#include "CoreMinimal.h"',
    `#include "${GENERATED_DIR}/${names.baseFile}.h"`,
    `#include "${names.name}.generated.h"`,
    '',
    userUclass,
    `class ${api} ${names.user} : public ${names.base}`,
    '{',
    '\tGENERATED_BODY()',
    '};',
    '',
  ].join('\n');
  const userCpp = [userBanner, `#include "${names.name}.h"`, ''].join('\n');

  return {
    files: [
      { path: `${GENERATED_DIR}/${names.baseFile}.h`, content: header, owner: 'tool', className: spec.name },
      { path: `${GENERATED_DIR}/${names.baseFile}.cpp`, content: cpp, owner: 'tool', className: spec.name },
      { path: `${names.name}.h`, content: userHeader, owner: 'user', className: spec.name },
      { path: `${names.name}.cpp`, content: userCpp, owner: 'user', className: spec.name },
    ],
    shared: out.shared.map((x) => ({ ...x, className: spec.name })),
    stamp,
  };
}

/** Bausteine, die Konsolenbefehle und CVar unter bcs.<Kurzname> anlegen (Konvention aus der Projektanweisung). */
export function isDebugFeature(id: string): boolean {
  return id === 'debug' || id.endsWith('_debug');
}

function checkProject(catalog: Catalog, project: Project, models: ClassModel[], workspace: Workspace | undefined): Issue[] {
  const issues: Issue[] = [];
  if (!/^[A-Za-z][A-Za-z0-9_]*$/.test(project.module)) {
    issues.push({ severity: 'error', code: 'module', message: `Ungültiger Modulname „${project.module}“.` });
  }
  const existing = new Map((workspace?.cppClasses ?? []).map((c) => [c.name, c]));
  const seenNames = new Map<string, number>();
  const seenShort = new Map<string, string>();
  for (const m of models) {
    const { spec, names } = m;
    for (const p of checkClassName(spec.name)) issues.push({ severity: p.severity, code: 'name', className: spec.name, message: p.message });
    seenNames.set(spec.name, (seenNames.get(spec.name) ?? 0) + 1);
    for (const n of [names.user, names.base]) {
      const found = existing.get(n);
      // Eigene, früher erzeugte Klassen werden aktualisiert, ausgewählte vorhandene ersetzt (replace.ts).
      if (!found || found.bcsOwned || spec.replaces === n) continue;
      issues.push({
        severity: 'error',
        code: 'name',
        className: spec.name,
        message: `${n} gibt es im Projekt schon${found.header ? ` (${found.header})` : ''}. Unter „Ersetzt vorhandene Klasse“ auswählen, damit das Tool sie ersetzt, oder einen anderen Namen wählen.`,
      });
    }
    // Debug-Bausteine (`debug` und `<x>_debug`) registrieren Konsolenbefehle bcs.<Kurzname>.*, die dürfen nicht doppelt sein.
    const needsShort = m.provides || !!m.input || isComponentBase(spec.baseType) || 'decide' in spec.features || Object.keys(spec.features).some(isDebugFeature);
    if (needsShort) {
      const other = seenShort.get(names.short);
      if (other && other !== spec.name) {
        issues.push({ severity: 'error', code: 'name', className: spec.name, message: `Kurzname ${names.short} kollidiert mit ${other}. Struct, Event und Enum würden doppelt heißen.` });
      } else seenShort.set(names.short, spec.name);
    }
    issues.push(...checkRules(catalog, spec));
  }
  for (const [name, count] of seenNames) {
    if (count > 1) issues.push({ severity: 'error', code: 'name', className: name, message: `Der Klassenname ${name} ist doppelt vergeben.` });
  }
  return issues;
}

const KIND_GROUP: Record<string, string> = {
  ActorComponent: 'Component',
  SceneComponent: 'Component',
  Actor: 'Actor',
  Pawn: 'Actor',
  Character: 'Actor',
  UserWidget: 'Widget',
};

/**
 * Welche vorhandenen Klassen beim Schreiben ersetzt werden (replace.ts):
 * - die mit `replaces` gewählte Klasse,
 * - eine früher erzeugte Klasse gleichen Namens, die noch in einem anderen Ordner liegt (Zielordner gewechselt).
 */
function resolveReplacements(project: Project, models: ClassModel[], workspace: Workspace | undefined, issues: Issue[]): Replacement[] {
  const out: Replacement[] = [];
  const classes = new Map((workspace?.cppClasses ?? []).map((c) => [c.name, c]));
  const generated = new Set(models.map((m) => m.names.user));
  const claimed = new Map<string, string>();
  let dir: string | undefined;
  try {
    dir = targetDir({ module: project.module, folder: project.folder ?? '' });
  } catch {
    dir = undefined; // ungültiger Ordner meldet die Platzierung
  }

  for (const { spec, names } of models) {
    const newHeader = dir ? `${dir}/${names.name}.h` : undefined;
    const add = (old: WorkspaceCppClass) => {
      const other = claimed.get(old.name);
      if (other && other !== spec.name) {
        issues.push({ severity: 'error', code: 'replace', className: spec.name, message: `${old.name} wird schon von ${other} ersetzt.` });
        return;
      }
      claimed.set(old.name, spec.name);
      out.push({ className: spec.name, newClass: names.user, newModule: project.module, oldClass: old.name, oldModule: old.module, ...(old.header ? { oldHeader: old.header } : {}) });
    };

    const same = classes.get(names.user);
    const moved = same?.bcsOwned && same.header && newHeader && same.header !== newHeader;
    if (!spec.replaces || spec.replaces === names.user) {
      if (moved) {
        add(same!);
        issues.push({ severity: 'info', code: 'replace', className: spec.name, message: `${names.user} liegt noch unter ${same!.header}. Die alten Dateien wandern beim Schreiben nach Saved/BaseClassStudio/Replaced/.` });
      } else if (spec.replaces && same && !same.bcsOwned) {
        add(same);
        issues.push({ severity: 'info', code: 'replace', className: spec.name, message: `Ersetzt das vorhandene ${names.user}. Blueprints behalten die Klasse, Werte gleichnamiger Properties bleiben.` });
      }
      continue;
    }

    if (generated.has(spec.replaces)) {
      issues.push({ severity: 'error', code: 'replace', className: spec.name, message: `${spec.replaces} wird in diesem Arbeitsstand noch erzeugt und lässt sich darum nicht ersetzen. Die Klasse vorher entfernen.` });
      continue;
    }
    if (!workspace) continue; // ohne Workspace lässt sich nichts prüfen, der Plan im Editor prüft selbst
    const old = classes.get(spec.replaces);
    if (!old) {
      issues.push({ severity: 'warning', code: 'replace', className: spec.name, message: `${spec.replaces} gibt es im Projekt nicht (mehr). Es wird nichts ersetzt.` });
      continue;
    }
    add(old);
    if (moved && same) add(same);
    const oldGroup = KIND_GROUP[old.kind] ?? old.kind;
    const newGroup = KIND_GROUP[spec.baseType] ?? spec.baseType;
    if (oldGroup !== newGroup) {
      issues.push({ severity: 'warning', code: 'replace', className: spec.name, message: `${old.name} ist ein ${old.kind}, ${names.user} ein ${spec.baseType}. Blueprints, die ${old.name} verwenden, passen danach nicht mehr dazu.` });
    }
    if (!old.header) {
      issues.push({ severity: 'warning', code: 'replace', className: spec.name, message: `Der Workspace kennt den Header von ${old.name} nicht. Seine Dateien bitte selbst entfernen, der Redirect wird trotzdem eingetragen.` });
    }
    issues.push({
      severity: 'info',
      code: 'replace',
      className: spec.name,
      message: `Ersetzt ${old.name}: alte Dateien wandern nach Saved/BaseClassStudio/Replaced/, ${old.module === project.module && old.name.slice(1) === names.user.slice(1) ? 'Blueprints behalten die Klasse' : `ein Core Redirect lässt Blueprints auf ${names.user} zeigen`}. Werte gleichnamiger Properties bleiben erhalten.`,
    });
  }
  return out;
}

/**
 * Erzeugt alle Dateien eines Arbeitsstands. Reine Funktion: gleiche Eingabe ergibt Byte für Byte
 * gleiche Ausgabe (FR-G05). Pfade sind relativ zum Zielordner im Modul.
 */
export function generateProject(catalog: Catalog, project: Project, workspace?: Workspace): GenerateResult {
  const issues: Issue[] = [];
  const models = project.classes
    .filter((c) => catalog.presetById.has(c.preset))
    .map((c) => buildModel(catalog, c, project.module, issues));
  issues.unshift(...checkProject(catalog, project, models, workspace));
  const replacements = resolveReplacements(project, models, workspace, issues);
  for (const c of project.classes) {
    if (!catalog.presetById.has(c.preset)) issues.push({ severity: 'error', code: 'preset', className: c.name, message: `Unbekanntes Preset ${c.preset}.` });
  }

  const files: GeneratedFile[] = [];
  const stamps: Record<string, ClassStamp> = {};
  const shared = new Map<string, { code: string; className: string; includes: string[] }>();
  for (const m of models) {
    const sources = sourcesFromModels(models, workspace, m.spec.name);
    const result = generateClass(catalog, project, m, sources, issues);
    files.push(...result.files);
    stamps[m.spec.name] = result.stamp;
    for (const st of result.shared) {
      const prev = shared.get(st.key);
      if (!prev) shared.set(st.key, { code: st.code, className: st.className, includes: st.includes });
      else if (prev.code !== st.code) {
        issues.push({ severity: 'error', code: 'shared', className: st.className, message: `Gemeinsamer Typ ${st.key} ist in ${prev.className} anders definiert.` });
      }
    }
  }

  if (shared.size) {
    const body = [...shared.values()].map((v) => v.code).join('\n\n');
    const sharedIncludes = uniq([...shared.values()].flatMap((v) => v.includes).map((i) => i.trim()).filter(Boolean));
    const content = [
      `// Generated by ${TOOL_NAME} ${TOOL_VERSION} - shared types - input ${fnv1a(body)}`,
      '// Do not edit. Data structs, events and enums of all generated classes.',
      '#pragma once',
      '',
      '#include "CoreMinimal.h"',
      ...sharedIncludes.map((i) => `#include "${i}"`),
      `#include "${SHARED_HEADER}.generated.h"`,
      '',
      body,
      '',
    ].join('\n');
    files.push({ path: `${GENERATED_DIR}/${SHARED_HEADER}.h`, content, owner: 'tool' });
  }

  // Prüfsumme in den Kopfkommentar, damit Änderungen von Hand auffallen (FR-G06, siehe stamp.ts)
  for (const f of files) {
    if (f.owner === 'tool') f.content = stampContent(f.content);
  }

  // Regeln des Unreal Header Tool, die erst ein echter Build melden würde (siehe uht.ts)
  for (const f of files) {
    for (const finding of checkUhtRules(f.content)) {
      issues.push({ severity: 'error', code: 'uht', ...(f.className ? { className: f.className } : {}), message: `${f.path}, Zeile ${finding.line}: ${finding.message}` });
    }
  }

  issues.push(...checkPlacement(project, workspace));

  return { files, issues, replacements, stamps };
}

/** Bequemer Einstieg für eine einzelne Klasse, z. B. für die Live-Vorschau. */
export function generateClassFiles(catalog: Catalog, project: Project, className: string, workspace?: Workspace): GenerateResult {
  const all = generateProject(catalog, project, workspace);
  return {
    files: all.files.filter((f) => f.className === className || !f.className),
    issues: all.issues.filter((i) => !i.className || i.className === className),
    replacements: all.replacements.filter((r) => r.className === className),
    ...(all.stamps?.[className] ? { stamps: { [className]: all.stamps[className]! } } : {}),
  };
}

/** Ausgaben einer Klasse, also die Felder ihrer Daten-Struct (FR-S01). Widgets haben keine. */
export function classOutputs(catalog: Catalog, project: Project, className: string): Output[] {
  const spec = project.classes.find((c) => c.name === className);
  if (!spec || !catalog.presetById.has(spec.preset)) return [];
  return buildModel(catalog, spec, project.module, []).outputs;
}
