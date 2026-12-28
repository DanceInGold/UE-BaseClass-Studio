import type { GeneratedFile, PlanAction, PlanOptions, Replacement, Workspace, WriteTarget } from '@bcs/core';

/**
 * Protokoll zwischen App und Plugin: JSON-RPC 2.0 über eine lokale WebSocket-Verbindung.
 * Beschreibung: docs/08-protokoll-app-plugin.md. Das JSON-Schema in schema/protocol.schema.json
 * beschreibt dieselben Nachrichten für das Plugin. Ein Test hält beide zusammen.
 */
export const PROTOCOL_VERSION = 1;
/** Standard-Port des Plugins. Ist er belegt, nimmt es den nächsten freien. */
export const DEFAULT_PORT = 38510;
/** Hier legt das Plugin Port und Token ab, relativ zum Projektordner. */
export const SESSION_FILE = 'Saved/BaseClassStudio/session.json';

/** Inhalt von `Saved/BaseClassStudio/session.json`. */
export interface SessionFile {
  protocolVersion: number;
  port: number;
  /** Zufällig, wechselt bei jedem Start des Editors. */
  token: string;
  project: string;
  projectDir: string;
  pid: number;
  pluginVersion: string;
}

export const ErrorCode = {
  ParseError: -32700,
  InvalidRequest: -32600,
  MethodNotFound: -32601,
  InvalidParams: -32602,
  InternalError: -32603,
  /** Kein gültiges `session.hello`. */
  NotAuthenticated: -32001,
  IncompatibleProtocol: -32002,
  AssetNotFound: -32010,
  /** Das Projekt hat sich seit `generate.plan` geändert, oder die planId ist unbekannt. */
  PlanStale: -32020,
  PathOutsideProject: -32021,
  /** Zum Beispiel: Play in Editor läuft. */
  EditorBusy: -32030,
} as const;
export type ErrorCodeValue = (typeof ErrorCode)[keyof typeof ErrorCode];

/** Was das Plugin kann. Der Mock und frühe Plugin-Versionen können weniger. */
export type Capability =
  | 'workspace.fast'
  | 'workspace.deep'
  | 'generate'
  | 'restart'
  | 'liveCoding'
  | 'blueprint.attach'
  /** Arbeitsstand (.bcsproj) neben der .uproject lesen und schreiben. */
  | 'project.store'
  /** `generate.plan` versteht `replacements`: vorhandene Klassen sichern, entfernen und per Core Redirect umleiten. */
  | 'generate.replace'
  /** Zonen der Weltkarte (`Content/WorldMap/WorldZones.json`) lesen und schreiben. */
  | 'world.zones'
  /** Kartenpaket des Projekts stückweise lesen. */
  | 'world.map';

export interface HelloParams {
  token: string;
  appVersion: string;
  protocolVersion: number;
}

export interface HelloResult {
  project: string;
  projectDir: string;
  engineVersion: string;
  modules: string[];
  pluginVersion: string;
  protocolVersion: number;
  capabilities: Capability[];
}

export interface SnapshotResult {
  workspace: Workspace;
  /** Fortschritt des tiefen Scans (Component-Bäume, Variablen, Tags). */
  deepScan: { done: number; total: number };
}

export interface PlanParams {
  target: WriteTarget;
  files: Pick<GeneratedFile, 'path' | 'content' | 'owner'>[];
  handEdited?: PlanOptions['handEdited'];
  /** Vorhandene Klassen, die ersetzt werden. Nur, wenn das Plugin `generate.replace` meldet. */
  replacements?: Replacement[];
}

export interface PlanResult {
  /** Nur mit dieser Kennung lässt sich der Plan ausführen. */
  planId: string;
  /** Zielordner relativ zum Projekt, z. B. `Source/SpaceGame/Systems`. */
  targetDir: string;
  actions: PlanAction[];
  needsFullBuild: boolean;
}

export interface ApplyParams {
  planId: string;
}

export interface ApplyResult {
  written: string[];
  skipped: string[];
  /** Verschobene Dateien ersetzter Klassen (Pfad vorher). Die Sicherung steht in der removeFile-Aktion des Plans. */
  removed: string[];
  needsFullBuild: boolean;
}

export interface RestartParams {
  /** Für das Protokoll im Editor, z. B. "Build nach dem Generieren". */
  reason?: string;
}

export interface LiveCodingResult {
  /** `true`: Live Coding kompiliert jetzt. Das Ergebnis zeigt der Editor selbst an. */
  started: boolean;
}

/** Der Arbeitsstand neben der `.uproject` (FR-P11). */
export interface ProjectFile {
  /** Pfad relativ zum Projektordner, z. B. `SpaceGame.bcsproj`. */
  path: string;
  /** Inhalt der Datei. `null`, solange es sie nicht gibt. */
  content: string | null;
}

/** Zonen der Weltkarte in `Content/WorldMap/WorldZones.json`. `content` ist `null`, solange es die Datei nicht gibt. */
export interface ZonesResult {
  path: string;
  content: string | null;
  /** Liegt ein Kartenpaket (`*.bcsmap`) im selben Ordner? Ohne Paket hat das Spiel keine Küsten. */
  map: boolean;
}

export interface ZonesSaveParams {
  content: string;
}

export interface MapReadParams {
  /** Ausschnitte der Datei in Byte. Leer: nur Größe und Stand. Zusammen höchstens `MAX_MAP_READ`. */
  ranges: { at: number; length: number }[];
}

/** Ausschnitte aus dem Kartenpaket des Projekts. */
export interface MapReadResult {
  /** Größe in Byte. 0: Im Projekt liegt kein Paket. */
  size: number;
  /** Zeitpunkt der letzten Änderung. Wechselt er, gelten schon gelesene Stücke nicht mehr. */
  modified: number;
  /** Je Ausschnitt der Inhalt in Base64. */
  data: string[];
}

export interface ProjectSaveParams {
  /** Der Arbeitsstand als JSON-Text, so wie er in der Datei stehen soll. */
  content: string;
}

/** Anfragen der App an das Plugin: Methode, dann Parameter und Ergebnis. */
export interface Methods {
  'session.hello': { params: HelloParams; result: HelloResult };
  'session.ping': { params: Record<string, never>; result: { time: number } };
  'workspace.getSnapshot': { params: Record<string, never>; result: SnapshotResult };
  'generate.plan': { params: PlanParams; result: PlanResult };
  'generate.apply': { params: ApplyParams; result: ApplyResult };
  'editor.requestRestart': { params: RestartParams; result: { accepted: boolean } };
  /** Live Coding im Editor anstoßen, wenn sich nur .cpp-Dateien geändert haben. Nur mit Fähigkeit `liveCoding`. */
  'editor.liveCoding': { params: Record<string, never>; result: LiveCodingResult };
  'project.load': { params: Record<string, never>; result: ProjectFile };
  'project.save': { params: ProjectSaveParams; result: { path: string } };
  'world.loadZones': { params: Record<string, never>; result: ZonesResult };
  'world.saveZones': { params: ZonesSaveParams; result: { path: string } };
  'world.readMap': { params: MapReadParams; result: MapReadResult };
}
export type MethodName = keyof Methods;

/** Events des Plugins an die App (Nachrichten ohne `id`). */
export interface Events {
  'workspace.changed': { changed: string[] };
  'workspace.scanProgress': { done: number; total: number };
  'editor.closing': { restart: boolean };
}
export type EventName = keyof Events;

/**
 * Was in diesem Protokollstand umgesetzt ist. Die übrigen Methoden aus der Doku
 * (workspace.getBlueprint, workspace.getLevel, workspace.validate, editor.focusAsset,
 * actions.completed) kommen mit Meilenstein 3.
 */
export const METHODS: readonly MethodName[] = ['session.hello', 'session.ping', 'workspace.getSnapshot', 'generate.plan', 'generate.apply', 'editor.requestRestart', 'editor.liveCoding', 'project.load', 'project.save', 'world.loadZones', 'world.saveZones', 'world.readMap'];
export const EVENTS: readonly EventName[] = ['workspace.changed', 'workspace.scanProgress', 'editor.closing'];

export interface RpcRequest<M extends MethodName = MethodName> {
  jsonrpc: '2.0';
  id: number;
  method: M;
  params: Methods[M]['params'];
}
export interface RpcSuccess {
  jsonrpc: '2.0';
  id: number;
  result: unknown;
}
export interface RpcFailure {
  jsonrpc: '2.0';
  id: number | null;
  error: { code: number; message: string; data?: unknown };
}
export interface RpcEvent<E extends EventName = EventName> {
  jsonrpc: '2.0';
  method: E;
  params: Events[E];
}
export type RpcMessage = RpcRequest | RpcSuccess | RpcFailure | RpcEvent;

/** Origins, von denen das Plugin Verbindungen annimmt. Fremde Webseiten bleiben draußen. */
export const APP_ORIGINS: readonly string[] = ['tauri://localhost', 'http://tauri.localhost', 'https://tauri.localhost'];
/** Zusätzlich im Entwicklungsmodus: die App im Browser (`pnpm dev`). */
export const DEV_ORIGINS: readonly string[] = ['http://localhost:1420', 'http://127.0.0.1:1420'];
