/** Grundtyp einer Klasse. Entscheidet über Basisklasse, Präfix, Tick und erlaubte Bausteine. */
export type BaseType = 'Actor' | 'ActorComponent' | 'SceneComponent' | 'UserWidget' | 'Pawn' | 'Character';
export const BASE_TYPES: readonly BaseType[] = ['Actor', 'ActorComponent', 'SceneComponent', 'UserWidget', 'Pawn', 'Character'];

/** Grundtypen, die selbst ein Actor sind (Actor, Pawn, Character). */
export function isActorBase(t: BaseType): boolean {
  return t === 'Actor' || t === 'Pawn' || t === 'Character';
}

/** Grundtypen, die ein Component sind. */
export function isComponentBase(t: BaseType): boolean {
  return t === 'ActorComponent' || t === 'SceneComponent';
}

export type MultiplayerStatus = 'ja' | 'eingeschraenkt' | 'nein' | 'lokal';
export interface Multiplayer {
  status: MultiplayerStatus;
  hinweis: string;
}

export type ParamType = 'float' | 'int' | 'bool' | 'string' | 'tag' | 'enum' | 'quelle' | 'felder' | 'wert' | 'flugetappen';
export type ParamValue = string | number | boolean | string[];

export interface ParamDef {
  key: string;
  label: string;
  typ: ParamType;
  standard: ParamValue;
  min?: number;
  max?: number;
  einheit?: string;
  optionen?: { wert: string; label: string }[];
  sichtbarWenn?: { param: string; gleich: unknown };
}

export interface OutputDef {
  typ: string;
  name: string;
  ausdruck: string;
  /** Anfangswert in der Daten-Struct. Nötig für Enums, sonst ergibt sich einer aus dem Typ. */
  standard?: string;
  /** Anzeigename, z. B. „Munition“. Wird zu meta=(DisplayName). */
  label?: string;
  /** Einheit, z. B. „cm“ oder „°“. Wird zu meta=(BcsUnit) und, wenn Unreal sie kennt, zu meta=(Units). */
  einheit?: string;
}

export interface SharedTypeDef {
  key: string;
  code: string;
  /** Header, die der Typ braucht. Stehen in der gemeinsamen Header-Datei vor dem .generated.h. */
  includes?: string[];
}

export interface Slots {
  includesH?: string[];
  includesCpp?: string[];
  forward?: string[];
  publicProperties?: string[];
  publicFunctions?: string[];
  protectedProperties?: string[];
  protectedFunctions?: string[];
  ctor?: string[];
  beginPlay?: string[];
  tick?: string[];
  definitions?: string[];
  /** Code in EndPlay (bzw. NativeDestruct bei Widgets). */
  endPlay?: string[];
  replicated?: string[];
  /** Schnittstellen (I…), die die Klasse zusätzlich zur Unreal-Basisklasse erfüllt. */
  interfaces?: string[];
  sharedTypes?: SharedTypeDef[];
}

export type FeatureGroup = 'system' | 'thema' | 'allgemein';

/** Wertart einer Input Action (Enhanced Input). */
export type InputValueType = 'bool' | 'axis1d' | 'axis2d';

/** Eine Standardtaste einer Input Action. Landet im erzeugten Mapping Context, nie fest in der Logik. */
export interface InputKeyDef {
  /** Name des FKey, z. B. W, SpaceBar, Mouse2D, MouseWheelAxis, Gamepad_Left2D. */
  taste: string;
  /** Achsen umkehren (Modifier Negate), z. B. X oder Y. */
  negieren?: 'X' | 'Y' | 'XY';
  /** X und Y tauschen (Modifier Swizzle YXZ), z. B. für W/S auf einer 2D-Achse. */
  tauschen?: boolean;
}

export interface InputBindingDef {
  ereignis: 'Started' | 'Triggered' | 'Ongoing' | 'Completed' | 'Canceled';
  /** Member-Funktion mit Signatur void Name(const FInputActionValue& Value), kommt aus dem Baustein. */
  funktion: string;
}

/** Input Action, die der Generator samt Asset-Pfad, Mapping und Ersatz zur Laufzeit erzeugt. */
export interface InputActionDef {
  name: string;
  label: string;
  typ: InputValueType;
  gruppe: string;
  tasten: InputKeyDef[];
  bindungen: InputBindingDef[];
}

/** Gruppe von Input Actions mit eigenem Mapping Context, einzeln an- und abschaltbar. */
export interface InputGroupDef {
  name: string;
  prioritaet: number;
  /** Mapping Context gleich beim PushInput hinzufügen. */
  beimStartAktiv: boolean;
}

/** Baustein, in der Oberfläche „Funktion“. */
export interface Feature {
  schemaVersion: 1;
  id: string;
  version: number;
  label: string;
  beschreibung: string;
  gruppe: FeatureGroup;
  reihenfolge?: number;
  grundtypen: BaseType[];
  benoetigt: string[];
  schliesstAus: string[];
  multiplayer: Multiplayer;
  parameter: ParamDef[];
  ausgaben: OutputDef[];
  slots: Slots;
  eingabeGruppen?: InputGroupDef[];
  eingaben?: InputActionDef[];
  /** Eigener Editor in der App statt einzelner Felder, z. B. der Graph für das Flugprofil. */
  editor?: FeatureEditor;
}

/** Eigene Editoren der App für die Parameter eines Bausteins. */
export type FeatureEditor = 'flugprofil';

export interface Preset {
  schemaVersion: 1;
  id: string;
  version: number;
  label: string;
  beschreibung: string;
  standardGrundtyp: BaseType;
  beispielName?: string;
  klassenGruppe?: string;
  funktionen: string[];
  standardAktiv: string[];
  empfohleneModule?: string[];
  multiplayer: Multiplayer;
}

export interface Catalog {
  presets: Preset[];
  features: Feature[];
  presetById: Map<string, Preset>;
  featureById: Map<string, Feature>;
}

/** Eine Klasse im Arbeitsstand. Parameter, die fehlen, nehmen den Standard des Bausteins. */
export interface ClassSpec {
  name: string;
  preset: string;
  baseType: BaseType;
  features: Record<string, Record<string, ParamValue>>;
  /** Wo die Klasse verwendet werden soll (FR-A04). Ändert den erzeugten Code nicht. */
  placement?: ClassPlacement;
  /**
   * C++-Name einer Klasse, die schon im Projekt liegt und durch diese ersetzt wird, z. B. `UShipMover`.
   * Ihre Dateien wandern beim Schreiben nach `Saved/BaseClassStudio/Replaced/`, und heißt sie anders,
   * zeigen Blueprints per Core Redirect auf die neue Klasse (docs/05-code-generierung.md).
   */
  replaces?: string;
}

export interface ClassPlacement {
  /** Paketpfade der Blueprints: bei Components die Actor-Blueprints, bei Widgets die Widget-Blueprints. */
  blueprints: string[];
}

/** Arbeitsstand mit mehreren Klassen. Wird ab M2 als `.bcsproj` gespeichert. */
export interface Project {
  format: 'bcsproj';
  version: 1;
  /** Name des Unreal-Moduls, daraus entsteht das Export-Makro, z. B. SpaceGame → SPACEGAME_API. */
  module: string;
  /** Unterordner im Modul, in den die Dateien geschrieben werden, z. B. `Systems` (FR-G09). Fehlt er, landen sie direkt im Modulordner. */
  folder?: string;
  classes: ClassSpec[];
  /**
   * Mit welchem Stand jede Klasse zuletzt ins Projekt geschrieben wurde. Die App trägt das beim Schreiben ein.
   * Daraus liest die Projektübersicht, welche Klasse veraltet ist und warum (siehe status.ts).
   */
  written?: WrittenState;
}

/** Fingerabdruck einer Klasse beim Erzeugen: Versionen und Teil-Prüfsummen der Eingabe. */
export interface ClassStamp {
  /** Version des Tools. */
  tool: string;
  preset: { id: string; version: number };
  /** Aktive Bausteine mit ihrer Version. */
  features: Record<string, number>;
  /** Prüfsumme über die ganze Eingabe, steht auch als `input` im Kopfkommentar der Base. */
  input: string;
  /** Prüfsumme über Name, Modul, Grundtyp und Parameter. */
  settings: string;
  /** Prüfsumme über die gelesene Quelle und ihre Felder. Leer, wenn die Klasse nichts liest. */
  source: string;
}

/** Stand beim letzten Schreiben ins Projekt. */
export interface WrittenState {
  /** Version des Tools beim letzten Schreiben. Pro Klasse steht sie im Fingerabdruck. */
  tool: string;
  classes: Record<string, ClassStamp>;
}

export interface WorkspaceProperty {
  type: string;
  name: string;
}

export interface WorkspaceCppClass {
  name: string;
  kind: BaseType | 'Pawn' | 'Character' | 'Object';
  /** Pfad für #include, wie er im Projekt funktioniert. */
  include: string;
  module: string;
  properties: WorkspaceProperty[];
  /** Header relativ zum Projektordner, z. B. `Source/SpaceGame/Systems/Radar.h`. Braucht das Ersetzen. */
  header?: string;
  /** Eigene Klasse, die das Tool einmal angelegt hat (Kopf `Created once by`). Neu-Generieren ersetzt sie nicht, sondern aktualisiert ihre Base. */
  bcsOwned?: boolean;
}

export interface WorkspaceComponent {
  name: string;
  class: string;
  parent?: string;
}

export interface WorkspaceBlueprint {
  name: string;
  path: string;
  parent: string;
  levels: string[];
  tags: string[];
  components: WorkspaceComponent[];
  variables: string[];
}

/** Schnappschuss eines Unreal-Projekts. In M1 aus einer Datei, ab M2 vom Plugin. */
export interface Workspace {
  format: 'bcs-workspace';
  version: 1;
  project: string;
  engineVersion: string;
  modules: string[];
  levels: string[];
  blueprints: WorkspaceBlueprint[];
  widgets: { name: string; path: string; parent: string }[];
  cppClasses: WorkspaceCppClass[];
}

export type Severity = 'error' | 'warning' | 'info';
export interface Issue {
  severity: Severity;
  message: string;
  className?: string;
  featureId?: string;
  code: string;
}

export interface GeneratedFile {
  /** Pfad relativ zum Zielordner im Modul, mit `/`. */
  path: string;
  content: string;
  /** `tool`: bei jedem Generieren neu. `user`: nur anlegen, wenn die Datei fehlt. */
  owner: 'tool' | 'user';
  className?: string;
}

export interface GenerateResult {
  files: GeneratedFile[];
  issues: Issue[];
  /** Fingerabdruck jeder erzeugten Klasse, nach Klassenname. */
  stamps?: Record<string, ClassStamp>;
  /** Vorhandene Klassen, die beim Schreiben ersetzt werden (siehe replace.ts). */
  replacements: Replacement[];
}

/** Eine vorhandene Klasse im Projekt, die eine generierte Klasse ablöst. */
export interface Replacement {
  /** Name der generierten Klasse ohne Präfix, wie in `.bcsproj`. */
  className: string;
  /** C++-Name der neuen Klasse, z. B. `UShipMovementComponent`. */
  newClass: string;
  newModule: string;
  /** C++-Name der vorhandenen Klasse. */
  oldClass: string;
  oldModule: string;
  /** Header der vorhandenen Klasse relativ zum Projektordner. Fehlt er, bleiben ihre Dateien liegen. */
  oldHeader?: string;
}
