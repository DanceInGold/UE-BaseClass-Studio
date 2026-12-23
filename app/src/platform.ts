import type { Credentials, SocketLike } from '@bcs/protocol';

/** Tauri lehnt mit dem Text aus Rust ab, nicht mit einem Error. Die Oberfläche erwartet überall `.message`. */
const asError = (e: unknown): Error => (e instanceof Error ? e : new Error(typeof e === 'string' ? e : JSON.stringify(e)));

async function invokeCmd<T>(cmd: string, args: Record<string, unknown>): Promise<T> {
  const { invoke } = await import('@tauri-apps/api/core');
  try {
    return await invoke<T>(cmd, args);
  } catch (e) {
    throw asError(e);
  }
}

/** Läuft die Oberfläche in der Desktop-Hülle (Tauri) oder im Browser? */
export const isDesktop = typeof window !== 'undefined' && '__TAURI_INTERNALS__' in window;

/**
 * Liest Port und Token aus `Saved/BaseClassStudio/session.json` im Projektordner.
 * Das kann nur die Desktop-Hülle, der Browser darf nicht auf die Platte.
 */
export async function readSession(projectDir: string): Promise<Credentials> {
  return invokeCmd<Credentials>('read_session', { projectDir });
}

/** Was die Desktop-Hülle über Projekt und Engine weiß (Tauri-Befehl `unreal_info`). */
export interface UnrealInfo {
  project: { file: string; dir: string; name: string; engineAssociation: string; editorTarget: string | null };
  platform: string;
  engineDir: string | null;
  /** Warum die Engine nicht gefunden wurde. */
  engineError: string | null;
  /** Prozess-ID des Editors, der das Projekt offen hat. */
  editorRunning: number | null;
  logDir: string;
}

export interface RunResult {
  code: number;
  logFile: string;
  cancelled: boolean;
}

export type UnrealStep = 'projectfiles' | 'build';

const ENGINE_KEY = 'bcs.engineDir.v1';

/** Ordner der Engine aus den Einstellungen. Leer: aus der .uproject, UE_ROOT oder dem Standardort. */
export function engineDirSetting(): string {
  try {
    return localStorage.getItem(ENGINE_KEY) ?? '';
  } catch {
    return '';
  }
}

export function setEngineDirSetting(dir: string): void {
  try {
    if (dir.trim()) localStorage.setItem(ENGINE_KEY, dir.trim());
    else localStorage.removeItem(ENGINE_KEY);
  } catch {
    // Speicher gesperrt: dann gilt der Ordner nur bis zum Schließen.
  }
}


const engineArg = () => engineDirSetting() || null;

export function unrealInfo(project: string): Promise<UnrealInfo> {
  return invokeCmd('unreal_info', { project, engineDir: engineArg() });
}

/** Projektdateien erzeugen oder bauen. Jede Zeile der Ausgabe kommt sofort über `onLine`. */
export async function unrealRun(project: string, step: UnrealStep, onLine: (line: string) => void): Promise<RunResult> {
  const { Channel, invoke } = await import('@tauri-apps/api/core');
  const channel = new Channel<string>();
  channel.onmessage = onLine;
  try {
    return await invoke<RunResult>('unreal_run', { project, engineDir: engineArg(), step, config: null, onLine: channel });
  } catch (e) {
    throw asError(e);
  }
}

export function unrealCancel(): Promise<boolean> {
  return invokeCmd('unreal_cancel', {});
}

export function unrealStartEditor(project: string): Promise<number> {
  return invokeCmd('unreal_start_editor', { project, engineDir: engineArg() });
}

/** Projekt, mit dem die App gestartet wurde (`--project`), etwa vom Plugin aus. */
export function launchProject(): Promise<string | null> {
  return invokeCmd('launch_project', {});
}

/** Ansicht, mit der die App gestartet wurde (`--view world`), etwa vom Plugin aus. */
export function launchView(): Promise<string | null> {
  return invokeCmd('launch_view', {});
}

/** Wo die Desktop-App protokolliert, wie sie den Editor sucht (`verbindung.log`). */
export function diagLogFile(): Promise<string | null> {
  return invokeCmd('diag_log_file', {});
}

type SocketEvent = { type: 'open' } | { type: 'message'; data: string } | { type: 'error'; message: string } | { type: 'close'; reason: string };

/**
 * WebSocket zum Plugin, in der Desktop-Hülle aus Rust geöffnet (`bridge_open`). WebView2 unter Windows
 * sperrt `ws://127.0.0.1` aus der Oberfläche heraus (Local Network Access), WebKit unter macOS nicht.
 * Aus Rust gilt die Sperre auf keinem System.
 */
export function desktopSocket(url: string): SocketLike {
  const port = Number(/:(\d+)\/?$/.exec(url)?.[1]);
  let id: number | null = null;
  let closeWanted = false;
  const socket: SocketLike = {
    readyState: 0,
    binaryType: 'arraybuffer',
    onopen: null,
    onclose: null,
    onerror: null,
    onmessage: null,
    send(data: string) {
      if (id === null || socket.readyState !== 1) throw new Error('Die Verbindung zum Editor ist nicht offen.');
      void invokeCmd('bridge_send', { id, data }).catch(() => undefined);
    },
    close() {
      if (socket.readyState >= 2) return;
      socket.readyState = 2;
      closeWanted = true;
      if (id !== null) void invokeCmd('bridge_close', { id }).catch(() => undefined);
    },
  };
  void (async () => {
    const { Channel, invoke } = await import('@tauri-apps/api/core');
    const channel = new Channel<SocketEvent>();
    channel.onmessage = (ev) => {
      if (ev.type === 'open') {
        socket.readyState = 1;
        socket.onopen?.({});
      } else if (ev.type === 'message') {
        socket.onmessage?.({ data: ev.data });
      } else if (ev.type === 'error') {
        socket.onerror?.({ message: ev.message });
      } else {
        socket.readyState = 3;
        socket.onclose?.({ reason: ev.reason });
      }
    };
    try {
      id = await invoke<number>('bridge_open', { port, onEvent: channel });
      if (closeWanted) void invokeCmd('bridge_close', { id }).catch(() => undefined);
    } catch (e) {
      socket.readyState = 3;
      socket.onerror?.({ message: asError(e).message });
      socket.onclose?.({ reason: asError(e).message });
    }
  })();
  return socket;
}
