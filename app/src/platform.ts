import type { Credentials } from '@bcs/protocol';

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
