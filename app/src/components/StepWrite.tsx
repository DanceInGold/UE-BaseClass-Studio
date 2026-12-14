import { useEffect, useMemo, useState } from 'react';
import { markWritten, type PlanAction, type SkipReason } from '@bcs/core';
import type { ApplyResult, PlanResult } from '@bcs/protocol';
import { useStudio } from '../context';
import { ConnectDialog } from './Connection';
import { ModuleWarning, resolveTarget } from './TargetFolder';
import { useProjectStore } from '../projectFile';
import { BuildPanel } from './BuildPanel';

const SKIP: Record<SkipReason, string> = {
  userOwned: 'gehört dir, bleibt unberührt',
  unchanged: 'ist schon aktuell',
  handEdited: 'wurde von Hand geändert, bleibt',
  foreign: 'stammt nicht vom Tool, bleibt',
};

function describe(a: PlanAction): { cls: string; verb: string; note: string } {
  if (a.kind === 'createFile') return { cls: 'create', verb: 'Neu', note: '' };
  if (a.kind === 'removeFile') return { cls: 'overwrite', verb: 'Ersetzt', note: `alte Klasse, wird gesichert nach ${a.backup}` };
  if (a.kind === 'addRedirect') return { cls: 'overwrite', verb: 'Redirect', note: `${a.from} → ${a.to}` };
  if (a.kind === 'overwriteFile') return { cls: a.handEdited ? 'danger' : 'overwrite', verb: 'Überschreiben', note: a.handEdited ? 'deine Änderungen von Hand gehen verloren' : 'erzeugte Datei, wird aktualisiert' };
  return { cls: 'skip', verb: 'Bleibt', note: SKIP[a.reason] };
}

/** Schritt 6: Dateien ins Unreal-Projekt schreiben. Erst der Plan, dann die Bestätigung (FR-E05). */
export function StepWrite() {
  const { project, result, bridge, dispatch } = useStudio();
  const { status, hello } = bridge.connection;
  const connected = status === 'connected';
  const [dialog, setDialog] = useState(false);
  const [plan, setPlan] = useState<PlanResult | null>(null);
  const [done, setDone] = useState<ApplyResult | null>(null);
  /** Hat das letzte Schreiben Dateien angelegt oder entfernt? Dann braucht die IDE neue Projektdateien. */
  const [newFiles, setNewFiles] = useState(false);
  const [overwriteEdited, setOverwriteEdited] = useState(false);
  const [busy, setBusy] = useState<'plan' | 'apply' | null>(null);
  const [failure, setFailure] = useState<string | null>(null);
  const store = useProjectStore();
  const [saveProject, setSaveProject] = useState(true);
  const [savedAs, setSavedAs] = useState<string | null>(null);

  const folder = project.folder ?? '';
  const errors = result.issues.filter((i) => i.severity === 'error');
  const target = useMemo(() => resolveTarget(project), [project]);
  const moduleUnknown = connected && hello && !hello.modules.includes(project.module);
  const replacing = result.replacements.length > 0;
  // Ältere Plugins kennen das Ersetzen nicht und würden die Angabe still ignorieren.
  const replaceUnsupported = connected && replacing && !hello?.capabilities.includes('generate.replace');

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
        ...(replacing ? { replacements: result.replacements } : {}),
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
      setNewFiles(plan.actions.some((a) => a.kind === 'createFile' || a.kind === 'removeFile'));
      setPlan(null);
      setSavedAs(null);
      // Vermerken, mit welchem Stand jede Klasse jetzt im Projekt liegt (für die Projektübersicht).
      // Klassen mit stehen gebliebenen, von Hand geänderten Dateien zählen nicht als geschrieben.
      const kept = new Set(plan.actions.filter((a) => a.kind === 'skipFile' && (a.reason === 'handEdited' || a.reason === 'foreign')).map((a) => a.path));
      const names = project.classes
        .map((c) => c.name)
        .filter((name) => result.files.every((f) => f.className !== name || f.owner !== 'tool' || !kept.has(`${plan.targetDir}/${f.path}`)));
      const written = markWritten(project, result, names);
      dispatch({ type: 'markWritten', written });
      // Der Arbeitsstand gehört zu den erzeugten Dateien: wer später weiterarbeitet, braucht genau diesen Stand (FR-P11).
      if (store.available && saveProject) {
        try {
          setSavedAs((await store.saveAfterWrite({ ...project, written })));
        } catch (e) {
          dispatch({ type: 'toast', kind: 'warn', text: `Die Dateien sind geschrieben, aber der Arbeitsstand ließ sich nicht speichern: ${(e as Error).message}` });
        }
      }
      const replacedNote = r.removed.length ? ` ${r.removed.length} alte Dateien gesichert.` : '';
      dispatch({ type: 'toast', kind: 'info', text: r.written.length || r.removed.length ? `${r.written.length} Dateien geschrieben.${replacedNote}` : 'Nichts zu schreiben, alles war schon aktuell.' });
    } catch (e) {
      setPlan(null);
      setFailure(`${(e as Error).message} Bitte den Plan neu erstellen.`);
    } finally {
      setBusy(null);
    }
  };

  const groups = plan
    ? {
        replace: plan.actions.filter((a) => a.kind === 'removeFile' || a.kind === 'addRedirect'),
        create: plan.actions.filter((a) => a.kind === 'createFile'),
        overwrite: plan.actions.filter((a) => a.kind === 'overwriteFile'),
        skip: plan.actions.filter((a) => a.kind === 'skipFile'),
      }
    : null;
  const keptEdited = plan?.actions.filter((a) => a.kind === 'skipFile' && a.reason === 'handEdited').length ?? 0;
  const willWrite = groups ? groups.create.length + groups.overwrite.length + groups.replace.length : 0;
  const shown = (path: string) => (plan && path.startsWith(`${plan.targetDir}/`) ? path.slice(plan.targetDir.length + 1) : path);

  return (
    <div className="step">
      <section className="card">
        <h2>Ziel im Projekt</h2>
        {target.dir && (
          <p className="target-path">
            Zielordner: <code>{target.dir}/</code>{' '}
            <button className="link" onClick={() => dispatch({ type: 'step', step: 'placement' })}>ändern</button>
          </p>
        )}
        {target.error && (
          <div className="issue error">
            {target.error}{' '}
            <button className="link" onClick={() => dispatch({ type: 'step', step: 'placement' })}>Im Schritt „Platzierung“ korrigieren</button>
          </div>
        )}
        <ModuleWarning />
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
            {replaceUnsupported && <div className="issue error">Das Plugin im Editor kann vorhandene Klassen noch nicht ersetzen. Bitte das Plugin aktualisieren und den Editor neu bauen.</div>}
            {!plan && (
              <div className="step-actions">
                <button className="primary" disabled={busy !== null || errors.length > 0 || !!target.error || !!moduleUnknown || replaceUnsupported} onClick={() => void makePlan(overwriteEdited)}>
                  {busy === 'plan' ? 'Prüfe …' : done ? 'Erneut prüfen' : 'Plan anzeigen'}
                </button>
                <span className="spacer" />
                <button className="ghost" onClick={() => dispatch({ type: 'step', step: 'code' })}>Zurück</button>
              </div>
            )}
            {plan && groups && (
              <div className="plan" aria-live="polite">
                <div className="plan-summary">
                  {groups.replace.length > 0 && <span className="plan-count overwrite">{groups.replace.filter((a) => a.kind === 'removeFile').length} ersetzt</span>}
                  <span className="plan-count create">{groups.create.length} neu</span>
                  <span className="plan-count overwrite">{groups.overwrite.length} überschreiben</span>
                  <span className="plan-count skip">{groups.skip.length} bleiben</span>
                </div>
                <ul className="plan-list">
                  {[...groups.replace, ...groups.create, ...groups.overwrite, ...groups.skip].map((a) => {
                    const d = describe(a);
                    return (
                      <li key={`${a.kind}:${a.path}:${a.kind === 'addRedirect' ? a.from : ''}`} className={`plan-item ${d.cls}`}>
                        <span className="plan-verb">{d.verb}</span>
                        <code>{shown(a.path)}</code>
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
                {store.available && (
                  <label className="field field-check plan-option">
                    <input type="checkbox" checked={saveProject} disabled={busy !== null} onChange={(e) => setSaveProject(e.target.checked)} />
                    <span>Arbeitsstand als <code>{store.fileName}</code> im Projekt mitspeichern</span>
                  </label>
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
                  {done.removed.length > 0 && ` ${done.removed.length} Dateien der ersetzten Klasse liegen jetzt unter Saved/BaseClassStudio/Replaced/.`}
                </div>
                {done.removed.length > 0 && (
                  <p className="muted">
                    Nach dem Build lädt der Editor die Blueprints mit der neuen Klasse. Öffne jeden betroffenen Blueprint einmal, prüfe die Werte und speichere ihn.
                    Der Redirect in <code>Config/DefaultEngine.ini</code> kann danach bleiben, er stört nicht.
                  </p>
                )}
                {savedAs && <p className="muted">Arbeitsstand gespeichert: <code>{savedAs}</code>. Checke die Datei mit ein, dann kann jeder im Team hier weitermachen.</p>}
                {done.written.length > 0 && done.needsFullBuild && (
                  <p className="muted">
                    Nächster Schritt: unten „Bauen und Editor starten“. Ein Neustart allein reicht nicht, weil Unreal geänderte Quelldateien beim Öffnen nicht selbst baut.
                  </p>
                )}
                {done.written.length > 0 && !done.needsFullBuild && (
                  <p className="muted">Es haben sich nur .cpp-Dateien geändert. Im Editor reicht Live Coding (Strg+Alt+F11 oder unten der Knopf).</p>
                )}
              </div>
            )}
          </>
        )}
      </section>

      <BuildPanel newFiles={newFiles} needsFullBuild={done ? done.needsFullBuild : true} />
      {dialog && <ConnectDialog onClose={() => setDialog(false)} />}
    </div>
  );
}
