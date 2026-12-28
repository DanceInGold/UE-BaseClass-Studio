import { randomBytes } from 'node:crypto';
import { closeSync, existsSync, mkdirSync, openSync, readdirSync, readFileSync, readSync, renameSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { dirname, join, relative, resolve, sep } from 'node:path';
import { WebSocketServer, type WebSocket } from 'ws';
import { addRedirects, backupDir, MAX_MAP_READ, parseZones, planWrite, targetDir, WORLD_MAP_DIR, ZONES_FILE, type PlanAction, type Workspace } from '@bcs/core';
import {
  APP_ORIGINS,
  DEFAULT_PORT,
  ErrorCode,
  PROTOCOL_VERSION,
  SESSION_FILE,
  type ApplyResult,
  type EventName,
  type Events,
  type HelloResult,
  type MethodName,
  type Methods,
  type PlanParams,
  type PlanResult,
  type SessionFile,
} from '@bcs/protocol';

/**
 * Mock des Unreal-Plugins. Spricht dasselbe Protokoll, schreibt echte Dateien in einen Ordner und
 * simuliert den Neustart des Editors. Was der Mock tut, muss das Plugin auch tun.
 */
export interface MockOptions {
  /** Ordner, der das Unreal-Projekt spielt. Hier landen `Source/...` und `Saved/BaseClassStudio/session.json`. */
  projectDir: string;
  workspace: Workspace;
  /** 0 nimmt irgendeinen freien Port. Standard: 38510, sonst der nächste freie. */
  port?: number;
  /** Zusätzlich erlaubte Origins, z. B. die App im Browser. */
  extraOrigins?: readonly string[];
  /** So lange ist der "Editor" bei einem Neustart weg. */
  restartDelayMs?: number;
  /** Neues Token bei jedem Neustart, wie im echten Editor. Für die App im Browser abschaltbar. */
  rotateToken?: boolean;
  /** Antworten als Binär-Frames mit UTF-8 schicken, so wie der WebSocket-Server von Unreal. Standard: Text. */
  binaryFrames?: boolean;
  /** Festes Token statt eines zufälligen, nur für die Entwicklung. */
  token?: string;
  log?: (line: string) => void;
}

export interface MockPlugin {
  readonly port: number;
  readonly token: string;
  readonly sessionFile: string;
  /** Anzahl angemeldeter Apps. */
  readonly clients: number;
  /** Schickt `workspace.changed` an alle angemeldeten Apps. */
  emit<E extends EventName>(method: E, params: Events[E]): void;
  /** Simuliert den Neustart des Editors. Löst auf, wenn der Server wieder da ist. */
  restart(): Promise<void>;
  close(): Promise<void>;
}

class RpcError extends Error {
  constructor(readonly code: number, message: string, readonly close = false) {
    super(message);
  }
}

interface StoredPlan {
  result: PlanResult;
  files: PlanParams['files'];
  /** Inhalt jeder Zieldatei zum Zeitpunkt des Plans, `null` wenn sie fehlte. */
  seen: Map<string, string | null>;
}

const PLUGIN_VERSION = '0.1.0-mock';

export async function startMockPlugin(options: MockOptions): Promise<MockPlugin> {
  const projectDir = resolve(options.projectDir);
  const log = options.log ?? (() => {});
  const origins = new Set<string>([...APP_ORIGINS, ...(options.extraOrigins ?? [])]);
  const sessionFile = join(projectDir, ...SESSION_FILE.split('/'));
  const plans = new Map<string, StoredPlan>();
  const authed = new Set<WebSocket>();
  let token = options.token ?? randomBytes(24).toString('hex');
  let server: WebSocketServer | undefined;
  let port = 0;
  let closed = false;
  let restarting: Promise<void> | undefined;

  const post = (socket: WebSocket, text: string) => socket.send(options.binaryFrames ? Buffer.from(text, 'utf8') : text);

  /** Löst einen Pfad relativ zum Projekt auf und stellt sicher, dass er nicht hinausführt. */
  function inProject(path: string): string {
    const abs = resolve(projectDir, ...path.split('/'));
    const rel = relative(projectDir, abs);
    if (rel === '' || rel.startsWith('..') || rel.includes(`..${sep}`) || resolve(projectDir, rel) !== abs) {
      throw new RpcError(ErrorCode.PathOutsideProject, `Pfad liegt außerhalb des Projektordners: ${path}`);
    }
    return abs;
  }

  /** Der Arbeitsstand liegt neben der .uproject und heißt wie das Projekt (FR-P11). */
  const projectFile = `${options.workspace.project}.bcsproj`;
  const zonesFile = `${WORLD_MAP_DIR}/${ZONES_FILE}`;

  function read(path: string): string | undefined {
    const abs = inProject(path);
    return existsSync(abs) ? readFileSync(abs, 'utf8') : undefined;
  }

  const handlers: { [M in MethodName]: (params: Methods[M]['params'], socket: WebSocket) => Methods[M]['result'] } = {
    'session.hello': (params, socket) => {
      if (params.protocolVersion !== PROTOCOL_VERSION) {
        throw new RpcError(ErrorCode.IncompatibleProtocol, `Protokollversion ${params.protocolVersion} passt nicht zu ${PROTOCOL_VERSION}. App und Plugin auf denselben Stand bringen.`, true);
      }
      if (params.token !== token) throw new RpcError(ErrorCode.NotAuthenticated, 'Token ist falsch. Es wechselt bei jedem Start des Editors.', true);
      authed.add(socket);
      log(`App ${params.appVersion} angemeldet`);
      const hello: HelloResult = {
        project: options.workspace.project,
        projectDir,
        engineVersion: options.workspace.engineVersion,
        modules: options.workspace.modules,
        pluginVersion: PLUGIN_VERSION,
        protocolVersion: PROTOCOL_VERSION,
        capabilities: ['workspace.fast', 'generate', 'restart', 'liveCoding', 'project.store', 'generate.replace', 'world.zones', 'world.map'],
      };
      return hello;
    },
    'session.ping': () => ({ time: Date.now() }),
    'workspace.getSnapshot': () => {
      const total = options.workspace.blueprints.length;
      return { workspace: options.workspace, deepScan: { done: total, total } };
    },
    'generate.plan': (params) => {
      let dir: string;
      try {
        dir = targetDir(params.target);
        if (!options.workspace.modules.includes(params.target.module)) throw new Error(`Modul "${params.target.module}" gibt es im Projekt nicht.`);
        const seen = new Map<string, string | null>();
        const plan = planWrite(params.files.map((f) => ({ ...f })), params.target, (path) => {
          const content = read(path);
          seen.set(path, content ?? null);
          return content;
        }, { handEdited: params.handEdited ?? 'keep', replacements: params.replacements ?? [], backupDir: backupDir(new Date()), find: findInModule });
        const result: PlanResult = { planId: randomBytes(8).toString('hex'), targetDir: dir, actions: plan.actions, needsFullBuild: plan.needsFullBuild };
        plans.clear(); // nur der jüngste Plan gilt
        plans.set(result.planId, { result, files: params.files, seen });
        log(`Plan ${result.planId}: ${summary(plan.actions)}`);
        return result;
      } catch (e) {
        if (e instanceof RpcError) throw e;
        throw new RpcError(ErrorCode.PathOutsideProject, (e as Error).message);
      }
    },
    'generate.apply': (params) => {
      const plan = plans.get(params.planId);
      if (!plan) throw new RpcError(ErrorCode.PlanStale, 'Diesen Plan gibt es nicht mehr. Bitte neu planen.');
      plans.delete(params.planId);
      for (const [path, before] of plan.seen) {
        if ((read(path) ?? null) !== before) throw new RpcError(ErrorCode.PlanStale, `Das Projekt hat sich seit dem Plan geändert (${path}). Bitte neu planen.`);
      }
      const dir = plan.result.targetDir;
      const result: ApplyResult = { written: [], skipped: [], removed: [], needsFullBuild: plan.result.needsFullBuild };
      const redirects: { from: string; to: string; path: string }[] = [];
      for (const action of plan.result.actions) {
        if (action.kind === 'skipFile') {
          result.skipped.push(action.path);
          continue;
        }
        if (action.kind === 'removeFile') {
          // Verschieben statt löschen: die alte Klasse bleibt unter Saved/ erhalten.
          const backup = inProject(action.backup);
          mkdirSync(dirname(backup), { recursive: true });
          renameSync(inProject(action.path), backup);
          result.removed.push(action.path);
          continue;
        }
        if (action.kind === 'addRedirect') {
          redirects.push(action);
          continue;
        }
        const file = plan.files.find((f) => `${dir}/${f.path}` === action.path);
        if (!file) throw new RpcError(ErrorCode.InternalError, `Plan und Dateien passen nicht zusammen: ${action.path}`);
        const abs = inProject(action.path);
        mkdirSync(dirname(abs), { recursive: true });
        writeFileSync(abs, file.content, 'utf8');
        result.written.push(action.path);
      }
      for (const path of new Set(redirects.map((r) => r.path))) {
        writeFileSync(inProject(path), addRedirects(read(path), redirects.filter((r) => r.path === path)), 'utf8');
        result.written.push(path);
      }
      log(`Plan ${params.planId} ausgeführt: ${result.written.length} geschrieben, ${result.skipped.length} übersprungen`);
      return result;
    },
    'project.load': () => ({ path: projectFile, content: read(projectFile) ?? null }),
    'project.save': (params) => {
      let parsed: unknown;
      try {
        parsed = JSON.parse(params.content);
      } catch {
        throw new RpcError(ErrorCode.InvalidParams, 'Der Arbeitsstand ist kein gültiges JSON.');
      }
      if ((parsed as { format?: unknown } | null)?.format !== 'bcsproj') throw new RpcError(ErrorCode.InvalidParams, 'Das ist kein Arbeitsstand von UE BaseClass Studio.');
      writeFileSync(inProject(projectFile), params.content, 'utf8');
      log(`Arbeitsstand gespeichert: ${projectFile}`);
      return { path: projectFile };
    },
    'world.loadZones': () => {
      const dir = inProject(WORLD_MAP_DIR);
      return { path: zonesFile, content: read(zonesFile) ?? null, map: existsSync(dir) && readdirSync(dir).some((f) => f.endsWith('.bcsmap')) };
    },
    'world.saveZones': (params) => {
      try {
        parseZones(params.content);
      } catch (e) {
        throw new RpcError(ErrorCode.InvalidParams, (e as Error).message);
      }
      const abs = inProject(zonesFile);
      mkdirSync(dirname(abs), { recursive: true });
      writeFileSync(abs, params.content, 'utf8');
      log(`Zonen gespeichert: ${zonesFile}`);
      return { path: zonesFile };
    },
    'world.readMap': ({ ranges }) => {
      const dir = inProject(WORLD_MAP_DIR);
      const maps = existsSync(dir) ? readdirSync(dir).filter((f) => f.endsWith('.bcsmap')) : [];
      const name = maps.find((f) => f === 'World.bcsmap') ?? maps[0];
      if (!name) return { size: 0, modified: 0, data: [] };
      const { size, mtimeMs } = statSync(join(dir, name));
      if (!Array.isArray(ranges) || ranges.some((r) => !(r.at >= 0 && r.length >= 0 && r.at + r.length <= size)) || ranges.reduce((n, r) => n + r.length, 0) > MAX_MAP_READ) {
        throw new RpcError(ErrorCode.InvalidParams, 'Ausschnitt liegt außerhalb der Karte oder ist zu groß.');
      }
      const file = openSync(join(dir, name), 'r');
      try {
        const data = ranges.map(({ at, length }) => {
          const part = Buffer.alloc(length);
          readSync(file, part, 0, length, at);
          return part.toString('base64');
        });
        return { size, modified: Math.floor(mtimeMs / 1000), data };
      } finally {
        closeSync(file);
      }
    },
    'editor.liveCoding': () => {
      // Der Mock kompiliert nichts. Er bestätigt nur, wie das Plugin unter Windows.
      log('Live Coding angestoßen');
      return { started: true };
    },
    'editor.requestRestart': (params) => {
      log(`Neustart angefordert${params.reason ? `: ${params.reason}` : ''}`);
      // Erst antworten, dann schließen.
      setTimeout(() => void api.restart(), 10);
      return { accepted: true };
    },
  };

  function summary(actions: PlanAction[]): string {
    const n = (kind: PlanAction['kind']) => actions.filter((a) => a.kind === kind).length;
    return `${n('createFile')} neu, ${n('overwriteFile')} überschreiben, ${n('skipFile')} übersprungen, ${n('removeFile')} ersetzt, ${n('addRedirect')} Redirects`;
  }

  /** Alle Dateien mit diesem Namen unter Source/<Modul>/, Pfade relativ zum Projekt. */
  function findInModule(module: string, fileName: string): string[] {
    const out: string[] = [];
    const walk = (rel: string) => {
      const abs = inProject(rel);
      if (!existsSync(abs)) return;
      for (const entry of readdirSync(abs, { withFileTypes: true })) {
        if (entry.isDirectory()) walk(`${rel}/${entry.name}`);
        else if (entry.name === fileName) out.push(`${rel}/${entry.name}`);
      }
    };
    walk(`Source/${module}`);
    return out.sort();
  }

  function onMessage(socket: WebSocket, text: string): void {
    let msg: { id?: unknown; method?: unknown; params?: unknown };
    try {
      msg = JSON.parse(text) as typeof msg;
    } catch {
      post(socket, JSON.stringify({ jsonrpc: '2.0', id: null, error: { code: ErrorCode.ParseError, message: 'Kein gültiges JSON.' } }));
      return;
    }
    const id = typeof msg.id === 'number' ? msg.id : null;
    const fail = (code: number, message: string) => post(socket, JSON.stringify({ jsonrpc: '2.0', id, error: { code, message } }));
    if (id === null || typeof msg.method !== 'string') return fail(ErrorCode.InvalidRequest, 'Anfrage ohne id oder Methode.');
    const method = msg.method as MethodName;
    if (!Object.hasOwn(handlers, method)) return fail(ErrorCode.MethodNotFound, `Unbekannte Methode: ${msg.method}`);
    if (method !== 'session.hello' && !authed.has(socket)) {
      fail(ErrorCode.NotAuthenticated, 'Erst mit session.hello anmelden.');
      socket.close();
      return;
    }
    try {
      const handler = handlers[method] as (params: unknown, socket: WebSocket) => unknown;
      const result = handler(msg.params ?? {}, socket);
      post(socket, JSON.stringify({ jsonrpc: '2.0', id, result }));
    } catch (e) {
      if (e instanceof RpcError) {
        fail(e.code, e.message);
        if (e.close) socket.close();
      } else {
        fail(ErrorCode.InternalError, (e as Error).message);
      }
    }
  }

  function listen(wanted: number): Promise<WebSocketServer> {
    return new Promise((resolveServer, reject) => {
      const tryPort = (candidate: number, attemptsLeft: number) => {
        const wss = new WebSocketServer({
          host: '127.0.0.1',
          port: candidate,
          // Browser schicken immer einen Origin. Nur die App darf hinein, keine fremde Webseite.
          verifyClient: (info: { origin?: string }) => !info.origin || origins.has(info.origin),
        });
        wss.once('listening', () => resolveServer(wss));
        wss.once('error', (err: NodeJS.ErrnoException) => {
          if (err.code === 'EADDRINUSE' && candidate !== 0 && attemptsLeft > 0) tryPort(candidate + 1, attemptsLeft - 1);
          else reject(err);
        });
      };
      tryPort(wanted, 20);
    });
  }

  async function open(wanted: number): Promise<void> {
    const wss = await listen(wanted);
    server = wss;
    const address = wss.address();
    port = typeof address === 'object' && address ? address.port : wanted;
    wss.on('connection', (socket) => {
      socket.on('message', (data) => onMessage(socket, String(data)));
      socket.on('close', () => authed.delete(socket));
    });
    const session: SessionFile = { protocolVersion: PROTOCOL_VERSION, port, token, project: options.workspace.project, projectDir, pid: process.pid, pluginVersion: PLUGIN_VERSION };
    mkdirSync(dirname(sessionFile), { recursive: true });
    writeFileSync(sessionFile, `${JSON.stringify(session, null, 2)}\n`, 'utf8');
    log(`lauscht auf 127.0.0.1:${port}`);
  }

  async function shut(): Promise<void> {
    const wss = server;
    server = undefined;
    rmSync(sessionFile, { force: true });
    if (!wss) return;
    for (const socket of wss.clients) socket.terminate();
    authed.clear();
    await new Promise<void>((done) => wss.close(() => done()));
  }

  const api: MockPlugin = {
    get port() {
      return port;
    },
    get token() {
      return token;
    },
    sessionFile,
    get clients() {
      return authed.size;
    },
    emit(method, params) {
      const text = JSON.stringify({ jsonrpc: '2.0', method, params });
      for (const socket of authed) post(socket, text);
    },
    restart() {
      if (closed) return Promise.resolve();
      restarting ??= (async () => {
        api.emit('editor.closing', { restart: true });
        await new Promise((r) => setTimeout(r, 20));
        const samePort = port;
        await shut();
        plans.clear();
        log('Editor ist zu');
        await new Promise((r) => setTimeout(r, options.restartDelayMs ?? 1500));
        if (closed) return;
        if (options.rotateToken ?? true) token = randomBytes(24).toString('hex');
        await open(samePort);
        log('Editor ist wieder da');
      })().finally(() => {
        restarting = undefined;
      });
      return restarting;
    },
    async close() {
      closed = true;
      api.emit('editor.closing', { restart: false });
      await shut();
    },
  };

  await open(options.port ?? DEFAULT_PORT);
  return api;
}
