import { describe, expect, it } from 'vitest';
import { buildAndStart, type FlowDeps, type Phase } from './buildFlow';
import type { RunResult, UnrealInfo } from './platform';

const info = (patch: Partial<UnrealInfo> = {}, target: string | null = 'ShipEditor'): UnrealInfo => ({
  project: { file: '/P/Ship.uproject', dir: '/P', name: 'Ship', engineAssociation: '5.8', editorTarget: target },
  platform: 'Windows',
  engineDir: '/UE',
  engineError: null,
  editorRunning: null,
  logDir: '/P/Saved/BaseClassStudio/Logs',
  ...patch,
});

function deps(over: Partial<FlowDeps> & { infos?: UnrealInfo[]; codes?: number[] } = {}) {
  const phases: Phase[] = [];
  const calls: string[] = [];
  const infos = over.infos ?? [info()];
  const codes = over.codes ?? [0, 0];
  let i = 0;
  const d: FlowDeps = {
    info: async () => infos[Math.min(i++, infos.length - 1)]!,
    requestClose: async () => {
      calls.push('close');
      return true;
    },
    run: async (step, onLine): Promise<RunResult> => {
      calls.push(step);
      onLine(`${step} läuft`);
      return { code: codes.shift() ?? 0, logFile: `/P/${step}.log`, cancelled: false };
    },
    start: async () => {
      calls.push('start');
      return 42;
    },
    sleep: async () => undefined,
    cancelled: () => false,
    onPhase: (p) => phases.push(p),
    onLine: () => undefined,
    ...over,
  };
  return { d, phases, calls };
}

describe('Bauen und starten', () => {
  it('schließt den Editor, wartet, erzeugt Projektdateien, baut und startet', async () => {
    const { d, phases, calls } = deps({ infos: [info({ editorRunning: 7 }), info({ editorRunning: 7 }), info()] });
    const r = await buildAndStart(d, { projectFiles: true, start: true });
    expect(r.ok).toBe(true);
    expect(calls).toEqual(['close', 'projectfiles', 'build', 'start']);
    expect(phases).toEqual(['check', 'closing', 'projectfiles', 'build', 'starting', 'done']);
  });

  it('bricht nach einem fehlgeschlagenen Build ab und startet den Editor nicht', async () => {
    const { d, calls } = deps({ codes: [2] });
    const r = await buildAndStart(d, { projectFiles: false, start: true });
    expect(r).toMatchObject({ ok: false, phase: 'build', build: { code: 2 } });
    expect(calls).toEqual(['build']);
  });

  it('meldet eine fehlende Engine, bevor etwas passiert', async () => {
    const { d, calls } = deps({ infos: [info({ engineError: 'Unreal Engine 5.8 nicht gefunden' })] });
    const r = await buildAndStart(d, { projectFiles: true, start: true });
    expect(r).toMatchObject({ ok: false, phase: 'check', error: 'Unreal Engine 5.8 nicht gefunden' });
    expect(calls).toEqual([]);
  });

  it('wartet nicht ewig auf den Editor', async () => {
    const { d } = deps({ infos: [info({ editorRunning: 7 })], requestClose: async () => false });
    const r = await buildAndStart(d, { projectFiles: false, start: false, closeTimeoutMs: -1 });
    expect(r).toMatchObject({ ok: false, phase: 'closing' });
  });

  it('baut bei reinen Blueprint-Projekten nichts, startet aber', async () => {
    const { d, calls } = deps({ infos: [info({}, null)] });
    expect((await buildAndStart(d, { projectFiles: true, start: true })).ok).toBe(true);
    expect(calls).toEqual(['start']);
  });

  it('hält beim Abbrechen an', async () => {
    let stop = false;
    const { d, calls, phases } = deps({
      cancelled: () => stop,
      run: async (step) => {
        calls.push(step);
        stop = true;
        return { code: 1, logFile: '', cancelled: true };
      },
    });
    const r = await buildAndStart(d, { projectFiles: true, start: true });
    expect(r.ok).toBe(false);
    expect(calls).toEqual(['projectfiles']);
    expect(phases.at(-1)).toBe('cancelled');
  });
});
