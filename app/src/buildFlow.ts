import type { RunResult, UnrealInfo, UnrealStep } from './platform';

/**
 * Ablauf „Bauen und starten“ (M2b): Editor schließen → warten, bis er weg ist → Projektdateien →
 * Build → Editor starten. Ohne React und ohne Tauri, damit er sich testen lässt. Was mit dem System
 * spricht, kommt über `FlowDeps` herein.
 */
export type Phase = 'check' | 'closing' | 'projectfiles' | 'build' | 'starting' | 'done' | 'failed' | 'cancelled';

export interface FlowDeps {
  info: () => Promise<UnrealInfo>;
  /** Bittet das Plugin, den Editor zu schließen. `false`, wenn keine Verbindung besteht oder es ablehnt. */
  requestClose: () => Promise<boolean>;
  run: (step: UnrealStep, onLine: (line: string) => void) => Promise<RunResult>;
  start: () => Promise<number>;
  sleep: (ms: number) => Promise<void>;
  /** `true`, sobald der Benutzer abbricht. */
  cancelled: () => boolean;
  onPhase: (phase: Phase, note?: string) => void;
  onLine: (line: string) => void;
}

export interface FlowOptions {
  projectFiles: boolean;
  start: boolean;
  /** So lange wartet der Ablauf, bis der Editor zu ist. Er fragt vielleicht nach ungespeicherten Änderungen. */
  closeTimeoutMs?: number;
  pollMs?: number;
}

export interface FlowResult {
  ok: boolean;
  phase: Phase;
  error?: string;
  build?: RunResult;
}

export async function buildAndStart(deps: FlowDeps, opts: FlowOptions): Promise<FlowResult> {
  const poll = opts.pollMs ?? 1000;
  const fail = (phase: Phase, error: string): FlowResult => {
    deps.onPhase('failed', error);
    return { ok: false, phase, error };
  };
  const stopped = (phase: Phase): FlowResult => {
    deps.onPhase('cancelled');
    return { ok: false, phase, error: 'Abgebrochen.' };
  };

  deps.onPhase('check');
  let info: UnrealInfo;
  try {
    info = await deps.info();
  } catch (e) {
    return fail('check', (e as Error).message ?? String(e));
  }
  if (info.engineError) return fail('check', info.engineError);

  // 1. Editor schließen. Mit Verbindung über das Plugin, sonst muss der Benutzer es tun.
  if (info.editorRunning) {
    const asked = await deps.requestClose().catch(() => false);
    deps.onPhase('closing', asked ? 'Der Editor schließt sich. Fragt er nach ungespeicherten Änderungen, bitte dort antworten.' : 'Bitte den Unreal-Editor schließen. Danach geht es von selbst weiter.');
    const until = Date.now() + (opts.closeTimeoutMs ?? 300_000);
    while (info.editorRunning) {
      if (deps.cancelled()) return stopped('closing');
      if (Date.now() > until) return fail('closing', 'Der Editor läuft noch. Bitte schließen und noch einmal starten.');
      await deps.sleep(poll);
      info = await deps.info();
    }
  }

  // 2. und 3. Projektdateien und Build. Ohne C++-Code gibt es nichts zu bauen.
  let build: RunResult | undefined;
  if (info.project.editorTarget) {
    const steps: UnrealStep[] = opts.projectFiles ? ['projectfiles', 'build'] : ['build'];
    for (const step of steps) {
      if (deps.cancelled()) return stopped(step);
      deps.onPhase(step);
      let r: RunResult;
      try {
        r = await deps.run(step, deps.onLine);
      } catch (e) {
        return fail(step, (e as Error).message ?? String(e));
      }
      if (r.cancelled || deps.cancelled()) return stopped(step);
      if (r.code !== 0) {
        const what = step === 'build' ? 'Der Build ist fehlgeschlagen' : 'Die Projektdateien ließen sich nicht erzeugen';
        deps.onPhase('failed', `${what} (Exit ${r.code}). Log: ${r.logFile}`);
        return { ok: false, phase: step, error: `${what} (Exit ${r.code}).`, ...(step === 'build' ? { build: r } : {}) };
      }
      if (step === 'build') build = r;
    }
  }

  // 4. Editor starten. Verbinden übernimmt die Oberfläche.
  if (opts.start) {
    if (deps.cancelled()) return stopped('starting');
    deps.onPhase('starting');
    try {
      await deps.start();
    } catch (e) {
      return fail('starting', (e as Error).message ?? String(e));
    }
  }
  deps.onPhase('done');
  return { ok: true, phase: 'done', ...(build ? { build } : {}) };
}
