import { useEffect, useMemo, useState } from 'react';
import { targetDir, type PlanAction, type SkipReason } from '@bcs/core';
import type { ApplyResult, PlanResult } from '@bcs/protocol';
import { useStudio } from '../context';
import { ConnectDialog } from './Connection';

const SKIP: Record<SkipReason, string> = {
  userOwned: 'gehört dir, bleibt unberührt',
  unchanged: 'ist schon aktuell',
  handEdited: 'wurde von Hand geändert, bleibt',
  foreign: 'stammt nicht vom Tool, bleibt',
};

function describe(a: PlanAction): { cls: string; verb: string; note: string } {
  if (a.kind === 'createFile') return { cls: 'create', verb: 'Neu', note: '' };
  if (a.kind === 'overwriteFile') return { cls: a.handEdited ? 'danger' : 'overwrite', verb: 'Überschreiben', note: a.handEdited ? 'deine Änderungen von Hand gehen verloren' : 'erzeugte Datei, wird aktualisiert' };
  return { cls: 'skip', verb: 'Bleibt', note: SKIP[a.reason] };
}

/** Schritt 5: Dateien ins Unreal-Projekt schreiben. Erst der Plan, dann die Bestätigung (FR-E05). */
export function StepWrite() {
  const { project, result, bridge, dispatch } = useStudio();
  const { status, hello } = bridge.connection;
  const connected = status === 'connected';
  const [dialog, setDialog] = useState(false);
  const [plan, setPlan] = useState<PlanResult | null>(null);
  const [done, setDone] = useState<ApplyResult | null>(null);
  const [overwriteEdited, setOverwriteEdited] = useState(false);
  const [busy, setBusy] = useState<'plan' | 'apply' | 'restart' | null>(null);
  const [failure, setFailure] = useState<string | null>(null);

  const folder = project.folder ?? '';
  const errors = result.issues.filter((i) => i.severity === 'error');
  const target = useMemo(() => {
    try {
      return { dir: targetDir({ module: project.module, folder }), error: null as string | null };
    } catch (e) {
      return { dir: null, error: (e as Error).message };
    }
  }, [project.module, folder]);
  const moduleUnknown = connected && hello && !hello.modules.includes(project.module);

  // Ein Plan gilt nur für genau den Stand, für den er erstellt wurde.
  useEffect(() => {
    setPlan(null);
    setFailure(null);
  }, [result, folder, project.module, status]);

  const makePlan = async (handEdited: boolean) => {
    setBusy('plan');
    setFailure(null);
    setDone(null);
    try {
      setPlan(await bridge.request('generate.plan', {
        target: { module: project.module, folder },
        files: result.files.map(({ path, content, owner }) => ({ path, content, owner })),
        handEdited: handEdited ? 'overwrite' : 'keep',
      }));
    } catch (e) {
      setPlan(null);
      setFailure((e as Error).message);
    } finally {
      setBusy(null);
    }
  };

  const apply = async () => {
    if (!plan) return;
    setBusy('apply');
    setFailure(null);
    try {
      const r = await bridge.request('generate.apply', { planId: plan.planId });
      setDone(r);
      setPlan(null);
      dispatch({ type: 'toast', kind: 'info', text: r.written.length ? `${r.written.length} Dateien nach ${plan.targetDir} geschrieben.` : 'Nichts zu schreiben, alles war schon aktuell.' });
    } catch (e) {
      setPlan(null);
      setFailure(`${(e as Error).message} Bitte den Plan neu erstellen.`);
    } finally {
      setBusy(null);
    }
  };

  const restart = async () => {
    setBusy('restart');
    try {
      await bridge.request('editor.requestRestart', { reason: 'Neue Klassen von UE BaseClass Studio' });
    } catch (e) {
      setFailure((e as Error).message);
    } finally {
      setBusy(null);
    }
  };

  const groups = plan
    ? {
        create: plan.actions.filter((a) => a.kind === 'createFile'),
        overwrite: plan.actions.filter((a) => a.kind === 'overwriteFile'),
        skip: plan.actions.filter((a) => a.kind === 'skipFile'),
      }
    : null;
  const keptEdited = plan?.actions.filter((a) => a.kind === 'skipFile' && a.reason === 'handEdited').length ?? 0;
  const willWrite = groups ? groups.create.length + groups.overwrite.length : 0;

  return (
    <div className="step">
      <section className="card">
        <h2>Ziel im Projekt</h2>
        <p className="muted">Alle {project.classes.length} Klassen des Arbeitsstands landen im selben Ordner des Moduls. Der Ordner wird in der Projektdatei gespeichert.</p>
        <div className="field-row">
          <label className="field">
            Modul
            <input value={project.module} spellCheck={false} onChange={(e) => dispatch({ type: 'setModule', module: e.target.value.trim() })} />
          </label>
          <label className="field field-grow">
            Ordner im Modul
            <input value={folder} spellCheck={false} placeholder="z. B. Systems (leer: direkt im Modulordner)" onChange={(e) => dispatch({ type: 'setFolder', folder: e.target.value.trim().replace(/\\/g, '/') })} />
          </label>
        </div>
        {target.dir && <p className="target-path">Zielordner: <code>{target.dir}/</code></p>}
        {target.error && <div className="issue error">{target.error}</div>}
        {moduleUnknown && hello && (
          <div className="issue warning">
            Das Modul <code>{project.module}</code> gibt es im verbundenen Projekt nicht. Vorhanden:{' '}
            {hello.modules.map((m) => <button key={m} className="link" onClick={() => dispatch({ type: 'setModule', module: m })}>{m}</button>)}
          </div>
        )}
      </section>

      <section className="card">
        <h2>Ins Projekt schreiben</h2>
        {!connected ? (
          <>
            <p className="muted">
              {status === 'reconnecting'
                ? 'Der Editor ist gerade nicht erreichbar. Sobald er wieder da ist, geht es hier weiter.'
                : 'Dafür braucht die App eine Verbindung zum Unreal Editor. Ohne Verbindung bleibt der ZIP-Export im Schritt „Code“.'}
            </p>
            <div className="step-actions">
              {status === 'offline' && <button className="primary" onClick={() => setDialog(true)}>Mit dem Editor verbinden</button>}
              <span className="spacer" />
              <button className="ghost" onClick={() => dispatch({ type: 'step', step: 'code' })}>Zurück</button>
            </div>
          </>
        ) : (
          <>
            <p className="muted">
              Zuerst zeigt die App, was passieren würde. Geschrieben wird erst nach deiner Bestätigung. Deine eigenen Klassen überschreibt das Tool nie.
            </p>
            {errors.length > 0 && <div className="issue error">Der Arbeitsstand hat noch {errors.length} Fehler, zum Beispiel: {errors[0]!.message} Bitte erst beheben.</div>}
            {failure && <div className="issue error">{failure}</div>}
            {!plan && (
              <div className="step-actions">
                <button className="primary" disabled={busy !== null || errors.length > 0 || !!target.error || !!moduleUnknown} onClick={() => void makePlan(overwriteEdited)}>
                  {busy === 'plan' ? 'Prüfe …' : done ? 'Erneut prüfen' : 'Plan anzeigen'}
                </button>
                <span className="spacer" />
                <button className="ghost" onClick={() => dispatch({ type: 'step', step: 'code' })}>Zurück</button>
              </div>
            )}
            {plan && groups && (
              <div className="plan" aria-live="polite">
                <div className="plan-summary">
                  <span className="plan-count create">{groups.create.length} neu</span>
                  <span className="plan-count overwrite">{groups.overwrite.length} überschreiben</span>
                  <span className="plan-count skip">{groups.skip.length} bleiben</span>
                </div>
                <ul className="plan-list">
                  {[...groups.create, ...groups.overwrite, ...groups.skip].map((a) => {
                    const d = describe(a);
                    return (
                      <li key={a.path} className={`plan-item ${d.cls}`}>
                        <span className="plan-verb">{d.verb}</span>
                        <code>{a.path.slice(plan.targetDir.length + 1)}</code>
                        {d.note && <span className="plan-note">{d.note}</span>}
                      </li>
                    );
                  })}
                </ul>
                {(keptEdited > 0 || overwriteEdited) && (
                  <label className="field field-check plan-option">
                    <input type="checkbox" checked={overwriteEdited} disabled={busy !== null} onChange={(e) => { setOverwriteEdited(e.target.checked); void makePlan(e.target.checked); }} />
                    Von Hand geänderte erzeugte Dateien überschreiben
                  </label>
                )}
                {willWrite > 0 && (
                  <div className={`issue ${plan.needsFullBuild ? 'warning' : 'info'}`}>
                    {plan.needsFullBuild
                      ? 'Danach ist ein voller Build nötig, weil Header neu sind oder sich geändert haben. Dafür muss der Editor geschlossen sein.'
                      : 'Es ändern sich nur .cpp-Dateien. Dafür reicht Live Coding im Editor (Strg+Alt+F11).'}
                  </div>
                )}
                <div className="step-actions">
                  <button className="primary" disabled={busy !== null || willWrite === 0} onClick={() => void apply()}>
                    {busy === 'apply' ? 'Schreibe …' : willWrite === 0 ? 'Nichts zu schreiben' : `${willWrite} Dateien schreiben`}
                  </button>
                  <button className="ghost" disabled={busy !== null} onClick={() => setPlan(null)}>Verwerfen</button>
                </div>
              </div>
            )}
            {done && !plan && (
              <div className="plan" aria-live="polite">
                <div className="issue info">
                  {done.written.length > 0 ? `${done.written.length} Dateien geschrieben, ${done.skipped.length} unberührt.` : 'Alles war schon aktuell, es wurde nichts geschrieben.'}
                </div>
                {done.written.length > 0 && done.needsFullBuild && (
                  <>
                    <p className="muted">
                      Nächster Schritt: Editor schließen, Projekt bauen, Editor wieder öffnen. Beim Öffnen fragt Unreal von selbst, ob es die Module neu bauen soll. Die App verbindet sich danach wieder.
                    </p>
                    {hello?.capabilities.includes('restart') && (
                      <div className="step-actions">
                        <button disabled={busy !== null} onClick={() => void restart()}>{busy === 'restart' ? 'Starte neu …' : 'Editor jetzt neu starten'}</button>
                      </div>
                    )}
                  </>
                )}
              </div>
            )}
          </>
        )}
      </section>
      {dialog && <ConnectDialog onClose={() => setDialog(false)} />}
    </div>
  );
}
