import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import {
  BASE_INFO,
  buildGraph,
  diskState,
  markWritten,
  mergeProjects,
  missingStandardFeatures,
  untrackedClasses,
  mergeStatus,
  recordedStatus,
  updateGroup,
  type ClassState,
  type ClassStatus,
  type DiskState,
  type GeneratedFile,
  type PlanAction,
  type UpdateGroup,
} from '@bcs/core';
import type { PlanResult } from '@bcs/protocol';
import { useStudio } from '../context';
import { asProject, useProjectStore } from '../projectFile';
import { readJsonFiles } from '../util';
import { ConnectDialog } from './Connection';
import { resolveTarget } from './TargetFolder';

const STATE: Record<ClassState, { label: string; cls: string }> = {
  current: { label: 'Aktuell', cls: 'ok' },
  outdated: { label: 'Veraltet', cls: 'warn' },
  new: { label: 'Nicht im Projekt', cls: 'new' },
  unknown: { label: 'Unbekannt', cls: 'muted' },
  error: { label: 'Fehler', cls: 'err' },
};

interface PendingUpdate {
  group: UpdateGroup;
  plan: PlanResult;
}

/** Ordnet die Aktionen eines Plans den Dateien zu, über den Pfad im Projekt. */
function actionsFor(files: GeneratedFile[], plan: PlanResult): PlanAction[] {
  const byPath = new Map(plan.actions.map((a) => [a.path, a]));
  return files.map((f) => byPath.get(`${plan.targetDir}/${f.path}`) ?? { kind: 'skipFile', path: f.path, reason: 'unchanged' });
}

const needsUpdate = (s: ClassStatus) => s.state === 'outdated' || s.state === 'new';

/**
 * Projektübersicht: alle Klassen aus der .bcsproj mit Preset, Status und Grund. Aktualisiert eine Klasse oder alle,
 * und nimmt abhängige Klassen mit, die sonst nicht mehr zusammenpassen.
 */
export function ProjectOverview({ request }: { request: 'check' | 'update' | null }) {
  const { catalog, project, workspace, result, bridge, dispatch } = useStudio();
  const store = useProjectStore();
  const connected = bridge.connection.status === 'connected';
  const [disk, setDisk] = useState<DiskState | null>(null);
  const [busy, setBusy] = useState<'check' | 'plan' | 'apply' | null>(null);
  const [failure, setFailure] = useState<string | null>(null);
  const [pending, setPending] = useState<PendingUpdate | null>(null);
  const [dialog, setDialog] = useState(false);

  const target = useMemo(() => resolveTarget(project), [project]);
  const errors = result.issues.filter((i) => i.severity === 'error');
  const graph = useMemo(() => buildGraph(catalog, project, workspace ?? undefined), [catalog, project, workspace]);
  const recorded = useMemo(() => recordedStatus(catalog, project, result), [catalog, project, result]);
  const status = useMemo(() => mergeStatus(recorded, disk), [recorded, disk]);
  const outdated = status.filter(needsUpdate);
  const untracked = useMemo(() => untrackedClasses(project, workspace), [project, workspace]);
  const importInput = useRef<HTMLInputElement>(null);
  const recheck = useRef(false);

  /** Übernimmt Klassen aus einer .bcsproj-Datei, die im Arbeitsstand fehlen. Vorhandene bleiben, wie sie sind. */
  const importFrom = async (list: FileList | null) => {
    try {
      const [f] = await readJsonFiles(list);
      if (!f) return;
      const r = mergeProjects(project, asProject(f.data), 'keep');
      if (!r.added.length) {
        dispatch({ type: 'toast', kind: 'info', text: `${f.name} enthält keine Klassen, die hier fehlen.` });
        return;
      }
      recheck.current = true;
      dispatch({ type: 'mergeProject', project: r.project });
      let saved = '';
      if (store.available) {
        try {
          saved = ` und in ${await store.save(r.project)} gespeichert`;
        } catch (e) {
          dispatch({ type: 'toast', kind: 'warn', text: `Übernommen, aber nicht im Projekt gespeichert: ${(e as Error).message}` });
        }
      }
      dispatch({ type: 'toast', kind: 'info', text: `${r.added.length} Klassen aus ${f.name} übernommen${saved}: ${r.added.join(', ')}.` });
    } catch (e) {
      dispatch({ type: 'toast', kind: 'error', text: `Datei nicht lesbar: ${(e as Error).message}` });
    }
  };
  const blocked = !connected || errors.length > 0 || !!target.error;

  // Prüfung und Plan gelten nur für genau den Stand, für den sie erstellt wurden.
  useEffect(() => {
    setDisk(null);
    setPending(null);
  }, [result, bridge.connection.status]);

  const plan = useCallback(
    async (files: GeneratedFile[]) => bridge.request('generate.plan', {
      target: { module: project.module, folder: project.folder ?? '' },
      files: files.map(({ path, content, owner }) => ({ path, content, owner })),
      handEdited: 'keep',
    }),
    [bridge, project.module, project.folder],
  );

  /** Fragt das Plugin, wie die Dateien im Projekt stehen. Schreibt nichts. */
  const check = useCallback(async (): Promise<DiskState | null> => {
    setBusy('check');
    setFailure(null);
    try {
      const p = await plan(result.files);
      const d = diskState(result.files, actionsFor(result.files, p));
      setDisk(d);
      return d;
    } catch (e) {
      setFailure(`Prüfung im Projekt fehlgeschlagen: ${(e as Error).message}`);
      return null;
    } finally {
      setBusy(null);
    }
  }, [plan, result.files]);

  /** Plant das Aktualisieren der gewählten Klassen samt abhängiger. Geschrieben wird erst nach Bestätigung. */
  const prepare = useCallback(
    async (selection: string[], d: DiskState | null, st: ClassStatus[]) => {
      if (!selection.length) return;
      const group = updateGroup(project, graph, st, selection, { sharedChanged: d?.shared === 'outdated' || d?.shared === 'missing' });
      const names = new Set(group.names);
      const files = result.files.filter((f) => !f.className || names.has(f.className));
      setBusy('plan');
      setFailure(null);
      try {
        setPending({ group, plan: await plan(files) });
      } catch (e) {
        setFailure(`Plan fehlgeschlagen: ${(e as Error).message}`);
      } finally {
        setBusy(null);
      }
    },
    [project, graph, result.files, plan],
  );

  // Nach dem Übernehmen von Klassen neu prüfen, sobald der neue Stand erzeugt ist.
  useEffect(() => {
    if (!recheck.current || !connected) return;
    recheck.current = false;
    void check();
  }, [check, connected]);

  // Aus der Frage beim Verbinden: gleich prüfen und auf Wunsch das Aktualisieren vorbereiten.
  const handled = useRef<string | null>(null);
  useEffect(() => {
    if (!request || !connected || busy) return;
    const key = `${request}:${project.classes.map((c) => c.name).join(',')}`;
    if (handled.current === key) return;
    handled.current = key;
    dispatch({ type: 'openOverview', request: null });
    void (async () => {
      const d = await check();
      if (request !== 'update' || !d || errors.length || target.error) return;
      const st = mergeStatus(recordedStatus(catalog, project, result), d);
      const todo = st.filter(needsUpdate).map((s) => s.name);
      if (todo.length) await prepare(todo, d, st);
      else dispatch({ type: 'toast', kind: 'info', text: 'Alle Klassen im Projekt sind aktuell.' });
    })();
  }, [request, connected]); // eslint-disable-line react-hooks/exhaustive-deps

  const apply = async () => {
    if (!pending) return;
    setBusy('apply');
    setFailure(null);
    try {
      const r = await bridge.request('generate.apply', { planId: pending.plan.planId });
      // Als geschrieben gilt eine Klasse, wenn keine ihrer erzeugten Dateien stehen geblieben ist.
      const kept = new Set(
        pending.plan.actions.filter((a) => a.kind === 'skipFile' && (a.reason === 'handEdited' || a.reason === 'foreign')).map((a) => a.path),
      );
      const done = pending.group.names.filter((name) =>
        result.files.every((f) => f.className !== name || f.owner !== 'tool' || !kept.has(`${pending.plan.targetDir}/${f.path}`)),
      );
      const written = markWritten(project, result, done);
      dispatch({ type: 'markWritten', written });
      if (store.available) {
        try {
          await store.saveAfterWrite({ ...project, written });
        } catch (e) {
          dispatch({ type: 'toast', kind: 'warn', text: `Die Dateien sind geschrieben, aber ${store.fileName} ließ sich nicht speichern: ${(e as Error).message}` });
        }
      }
      setPending(null);
      void check();
      dispatch({
        type: 'toast',
        kind: 'info',
        text: `${done.length} ${done.length === 1 ? 'Klasse' : 'Klassen'} aktualisiert, ${r.written.length} Dateien geschrieben.${r.needsFullBuild ? ' Danach ist ein voller Build nötig (Editor schließen).' : r.written.length ? ' Live Coding reicht.' : ''}`,
      });
    } catch (e) {
      setPending(null);
      setFailure(`${(e as Error).message} Bitte neu prüfen.`);
    } finally {
      setBusy(null);
    }
  };

  const byName = new Map(project.classes.map((c, i) => [c.name, { spec: c, index: i }]));
  const counts = {
    create: pending?.plan.actions.filter((a) => a.kind === 'createFile').length ?? 0,
    overwrite: pending?.plan.actions.filter((a) => a.kind === 'overwriteFile').length ?? 0,
    kept: pending?.plan.actions.filter((a) => a.kind === 'skipFile' && a.reason === 'handEdited').length ?? 0,
  };
  const willWrite = counts.create + counts.overwrite;

  return (
    <div className="step overview">
      <section className="card">
        <div className="overview-head">
          <h2>Projektübersicht</h2>
          <span className="spacer" />
          <button className="ghost small" onClick={() => importInput.current?.click()} title="Klassen aus einer .bcsproj-Datei übernehmen, die hier fehlen. Vorhandene bleiben unverändert.">Klassen aus Datei übernehmen …</button>
          <input ref={importInput} type="file" accept=".bcsproj,.json" hidden onChange={(e) => { void importFrom(e.target.files); e.target.value = ''; }} />
          {connected && (
            <button className="ghost small" disabled={busy !== null} onClick={() => void check()}>{busy === 'check' ? 'Prüfe …' : disk ? 'Erneut prüfen' : 'Im Projekt prüfen'}</button>
          )}
          <button className="primary small" disabled={blocked || busy !== null || !outdated.length} onClick={() => void prepare(outdated.map((s) => s.name), disk, status)}>
            {outdated.length ? `Alle aktualisieren (${outdated.length})` : 'Alles aktuell'}
          </button>
        </div>
        <p className="muted">
          Alle Klassen des Arbeitsstands{store.fileName ? <> aus <code>{store.fileName}</code></> : null}, mit Preset und ob sie im Projekt dem jetzigen Stand der Presets entsprechen.
          {!connected && ' Ohne Verbindung zum Editor zeigt die Liste nur, was beim letzten Schreiben vermerkt wurde.'}
          {connected && !disk && busy !== 'check' && ' Noch nicht im Projekt geprüft.'}
        </p>
        {!connected && bridge.connection.status === 'offline' && (
          <div className="step-actions"><button className="ghost" onClick={() => setDialog(true)}>Mit dem Editor verbinden</button></div>
        )}
        {untracked.length > 0 && (
          <div className="issue warning">
            Im Projekt {untracked.length === 1 ? 'liegt eine Klasse' : `liegen ${untracked.length} Klassen`} vom Tool, die im Arbeitsstand fehlen: {untracked.map((c) => c.name).join(', ')}.
            Übernimm sie mit „Klassen aus Datei übernehmen“ aus der .bcsproj, mit der du sie erzeugt hast. Vorhandene Klassen bleiben dabei, wie sie sind.
          </div>
        )}
        {errors.length > 0 && <div className="issue error">Der Arbeitsstand hat {errors.length} Fehler, zum Beispiel: {errors[0]!.message} Aktualisieren geht erst danach.</div>}
        {target.error && <div className="issue error">{target.error}</div>}
        {failure && <div className="issue error">{failure}</div>}
        {disk?.shared && disk.shared !== 'unchanged' && (
          <div className="issue info">Die gemeinsame Typen-Datei ist {disk.shared === 'missing' ? 'noch nicht im Projekt' : disk.shared === 'outdated' ? 'veraltet' : 'von Hand geändert'}. Sie wird bei jedem Aktualisieren mitgeschrieben.</div>
        )}

        <table className="overview-table">
          <thead>
            <tr><th>Klasse</th><th>Preset</th><th>Status</th><th>Grund</th><th /></tr>
          </thead>
          <tbody>
            {status.map((s) => {
              const entry = byName.get(s.name);
              const spec = entry?.spec;
              const preset = spec ? catalog.presetById.get(spec.preset) : undefined;
              const st = STATE[s.state];
              const missing = spec && preset ? missingStandardFeatures(catalog, spec) : [];
              return (
                <tr key={s.name}>
                  <td>
                    <button className="link" onClick={() => entry && dispatch({ type: 'select', index: entry.index })} title="Klasse bearbeiten">
                      {spec ? BASE_INFO[spec.baseType].prefix : ''}{s.name}
                    </button>
                  </td>
                  <td>{preset ? `${preset.label} v${preset.version}` : spec?.preset}</td>
                  <td><span className={`state state-${st.cls}`}>{st.label}</span>{s.handEdited && <span className="state state-muted" title="Erzeugte Dateien wurden von Hand geändert und bleiben beim Aktualisieren stehen.">von Hand geändert</span>}</td>
                  <td className="overview-reasons">{s.reasons.length ? <ul>{s.reasons.map((r) => <li key={r}>{r}</li>)}</ul> : <span className="muted">–</span>}
                    {missing.length > 0 && (
                      <div className="muted overview-missing" title="Neue Klassen mit diesem Preset haben diese Bausteine von selbst an. Beim Aktualisieren bleiben sie aus.">
                        Standard-Bausteine aus: {missing.map((f) => f.label).join(', ')}.{' '}
                        <button className="link" onClick={() => { if (entry) { dispatch({ type: 'select', index: entry.index }); dispatch({ type: 'step', step: 'features' }); } }}>Bausteine öffnen</button>
                      </div>
                    )}</td>
                  <td>
                    {needsUpdate(s) && (
                      <button className="ghost small" disabled={blocked || busy !== null} onClick={() => void prepare([s.name], disk, status)}>Aktualisieren</button>
                    )}
                  </td>
                </tr>
              );
            })}
          </tbody>
        </table>
        {!project.classes.length && <p className="muted">Der Arbeitsstand hat noch keine Klassen.</p>}
      </section>

      {pending && (
        <section className="card" aria-live="polite">
          <h2>Aktualisieren bestätigen</h2>
          <p>
            {pending.group.names.length === 1 ? 'Diese Klasse wird' : `Diese ${pending.group.names.length} Klassen werden`} neu geschrieben: <strong>{pending.group.names.join(', ')}</strong>.
          </p>
          {pending.group.added.length > 0 && (
            <div className="issue warning">
              Mit aktualisiert werden müssen, damit das Projekt danach kompiliert:
              <ul>{pending.group.added.map((a) => <li key={a.name}><strong>{a.name}</strong>: {a.because}</li>)}</ul>
            </div>
          )}
          <div className="plan-summary">
            <span className="plan-count create">{counts.create} neu</span>
            <span className="plan-count overwrite">{counts.overwrite} überschreiben</span>
            <span className="plan-count skip">{pending.plan.actions.filter((a) => a.kind === 'skipFile').length} bleiben</span>
          </div>
          {counts.kept > 0 && <div className="issue info">{counts.kept} von Hand geänderte Dateien bleiben stehen. Überschreiben kannst du sie im Schritt „Schreiben“ der Klasse.</div>}
          {willWrite > 0 && pending.plan.needsFullBuild && <div className="issue warning">Danach ist ein voller Build nötig, weil Header neu sind oder sich geändert haben. Dafür muss der Editor geschlossen sein.</div>}
          {store.available && <p className="muted">Danach wird <code>{store.fileName}</code> im Projekt mit dem neuen Stand gespeichert.</p>}
          <div className="step-actions">
            <button className="primary" disabled={busy !== null || willWrite === 0} onClick={() => void apply()}>
              {busy === 'apply' ? 'Schreibe …' : willWrite === 0 ? 'Nichts zu schreiben' : `${willWrite} Dateien schreiben`}
            </button>
            <button className="ghost" disabled={busy !== null} onClick={() => setPending(null)}>Verwerfen</button>
          </div>
        </section>
      )}
      {dialog && <ConnectDialog onClose={() => setDialog(false)} />}
    </div>
  );
}
