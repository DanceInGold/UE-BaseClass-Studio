import { useEffect, useMemo, useRef, useState } from 'react';
import { assignBuildMessages, parseBuildOutput } from '@bcs/core';
import { useStudio } from '../context';
import { buildAndStart, type Phase } from '../buildFlow';
import { engineDirSetting, isDesktop, setEngineDirSetting, unrealCancel, unrealInfo, unrealRun, unrealStartEditor, type UnrealInfo } from '../platform';
import { resolveTarget } from './TargetFolder';

const PHASES: { id: Phase; label: string }[] = [
  { id: 'closing', label: 'Editor schließen' },
  { id: 'projectfiles', label: 'Projektdateien' },
  { id: 'build', label: 'Build' },
  { id: 'starting', label: 'Editor starten' },
];
const MAX_LINES = 2000;

/** Projektordner für den Build: vom verbundenen Editor, sonst von der letzten Verbindung. */
export function useProjectDir(): string | null {
  const { bridge } = useStudio();
  const fromEditor = bridge.connection.status === 'connected' ? bridge.connection.hello?.projectDir : undefined;
  const last = bridge.last?.kind === 'project' ? bridge.last.projectDir : undefined;
  // Während des Builds ist der Editor zu. Dann zählt der Ordner, mit dem zuletzt verbunden war.
  const [remembered, setRemembered] = useState<string | null>(fromEditor ?? last ?? null);
  useEffect(() => {
    if (fromEditor) setRemembered(fromEditor);
    else if (last && !remembered) setRemembered(last);
  }, [fromEditor, last, remembered]);
  return remembered;
}

/**
 * Projekt bauen und Editor starten (M2b). Nur in der Desktop-App, im Browser stehen hier die Befehle zum Kopieren.
 * `newFiles`: Es gibt neue oder entfernte Dateien, dann braucht die IDE neue Projektdateien.
 */
export function BuildPanel({ newFiles = false, needsFullBuild = true }: { newFiles?: boolean; needsFullBuild?: boolean }) {
  const { bridge, project, result, dispatch } = useStudio();
  const projectDir = useProjectDir();
  const { status, hello } = bridge.connection;
  const [info, setInfo] = useState<UnrealInfo | null>(null);
  const [infoError, setInfoError] = useState<string | null>(null);
  const [engineDir, setEngineDir] = useState(engineDirSetting);
  const [projectFiles, setProjectFiles] = useState(newFiles);
  const [phase, setPhase] = useState<Phase | null>(null);
  /** Alle Phasen dieses Laufs in Reihenfolge, für die Schrittanzeige. */
  const [seen, setSeen] = useState<Phase[]>([]);
  const [withStart, setWithStart] = useState(true);
  const [note, setNote] = useState<string | null>(null);
  const [lines, setLines] = useState<string[]>([]);
  const [showLog, setShowLog] = useState(false);
  const cancelled = useRef(false);
  // Der Ablauf dauert Minuten. Er braucht den Verbindungsstand von jetzt, nicht den vom Start.
  const bridgeNow = useRef(bridge);
  bridgeNow.current = bridge;
  const logEnd = useRef<HTMLDivElement>(null);
  const running = phase !== null && !['done', 'failed', 'cancelled'].includes(phase);

  useEffect(() => setProjectFiles(newFiles), [newFiles]);

  const refresh = async () => {
    if (!isDesktop || !projectDir) return;
    try {
      setInfo(await unrealInfo(projectDir));
      setInfoError(null);
    } catch (e) {
      setInfo(null);
      setInfoError((e as Error).message ?? String(e));
    }
  };
  useEffect(() => void refresh(), [projectDir, status]); // eslint-disable-line react-hooks/exhaustive-deps

  useEffect(() => {
    if (showLog) logEnd.current?.scrollIntoView({ block: 'nearest' });
  }, [lines, showLog]);

  const target = useMemo(() => resolveTarget(project), [project]);
  const groups = useMemo(() => {
    if (phase !== 'failed' && phase !== 'done') return [];
    const messages = parseBuildOutput(lines.join('\n'));
    return assignBuildMessages(messages.filter((m) => m.severity === 'error'), result.files, target.dir ?? '');
  }, [phase, lines, result.files, target.dir]);

  /** Nach dem Start: verbinden, sobald das Plugin seine session.json geschrieben hat. Bis zu fünf Minuten. */
  const reconnect = async (dir: string) => {
    for (let i = 0; i < 100; i++) {
      await new Promise((r) => setTimeout(r, 3000));
      const b = bridgeNow.current;
      if (b.connection.status === 'connected' || b.connection.status === 'reconnecting') return;
      try {
        await b.connect({ kind: 'project', projectDir: dir });
        return;
      } catch {
        // Editor lädt noch. Weiter warten.
      }
    }
  };

  const go = async (start: boolean) => {
    if (!projectDir) return;
    cancelled.current = false;
    setLines([]);
    setSeen([]);
    setWithStart(start);
    setNote(null);
    const wasConnected = status === 'connected' || status === 'reconnecting';
    const r = await buildAndStart(
      {
        info: () => unrealInfo(projectDir),
        requestClose: async () => {
          const b = bridgeNow.current;
          if (b.connection.status !== 'connected') return false;
          const { accepted } = await b.request('editor.requestRestart', { reason: 'Build aus der App' });
          return accepted;
        },
        run: (step, onLine) => unrealRun(projectDir, step, onLine),
        start: () => unrealStartEditor(projectDir),
        sleep: (ms) => new Promise((res) => setTimeout(res, ms)),
        cancelled: () => cancelled.current,
        onPhase: (p, n) => {
          setPhase(p);
          setSeen((prev) => [...prev, p]);
          setNote(n ?? null);
        },
        onLine: (line) => setLines((prev) => (prev.length >= MAX_LINES ? [...prev.slice(-MAX_LINES + 1), line] : [...prev, line])),
      },
      { projectFiles, start },
    );
    void refresh();
    if (r.ok) {
      dispatch({ type: 'toast', kind: 'info', text: start ? 'Build fertig, der Editor startet. Die App verbindet sich, sobald er bereit ist.' : 'Build fertig.' });
      if (start && !wasConnected) void reconnect(projectDir);
    } else if (r.phase === 'build' || r.phase === 'projectfiles') {
      setShowLog(true);
    }
  };

  const cancel = () => {
    cancelled.current = true;
    void unrealCancel();
  };

  const liveCoding = async () => {
    try {
      await bridge.request('editor.liveCoding', {});
      dispatch({ type: 'toast', kind: 'info', text: 'Live Coding läuft. Das Ergebnis zeigt der Editor unten rechts.' });
    } catch (e) {
      dispatch({ type: 'toast', kind: 'error', text: (e as Error).message });
    }
  };
  const canLiveCode = status === 'connected' && !!hello?.capabilities.includes('liveCoding');

  if (!isDesktop) {
    const where = projectDir ?? hello?.projectDir ?? '<Projektordner>';
    return (
      <section className="card">
        <h2>Bauen und starten</h2>
        <p className="muted">
          Im Browser darf die App keine Programme starten. Der Knopf dafür ist in der Desktop-App: im Repo-Ordner <code>pnpm desktop</code> starten
          (einmal <code>pnpm desktop:build</code>, dann öffnet sie auch „App öffnen“ im Editor). Oder dasselbe im Terminal:
        </p>
        <pre className="cmd-copy">pnpm unreal all "{where}"</pre>
        <p className="muted">Schließt den Editor, erzeugt Projektdateien, baut und startet den Editor. Einzeln: <code>stop</code>, <code>projectfiles</code>, <code>build</code>, <code>start</code>.</p>
      </section>
    );
  }

  if (!projectDir) {
    return (
      <section className="card">
        <h2>Bauen und starten</h2>
        <p className="muted">Erst mit einem Projekt verbinden, dann kennt die App den Projektordner.</p>
      </section>
    );
  }

  const stepClass = (p: Phase) => {
    const at = seen.lastIndexOf(p);
    if (at < 0) return '';
    if (at === seen.length - 1) return 'active';
    const next = seen[at + 1];
    return next === 'failed' ? 'failed' : next === 'cancelled' ? '' : 'done';
  };
  const shownPhases = PHASES.filter((p) =>
    p.id === 'closing' ? seen.includes('closing')
    : p.id === 'projectfiles' ? projectFiles && !!info?.project.editorTarget
    : p.id === 'build' ? !!info?.project.editorTarget
    : withStart);
  const errorCount = groups.reduce((n, g) => n + g.messages.length, 0);

  return (
    <section className="card build-panel">
      <h2>Bauen und starten</h2>
      {infoError && <div className="issue error">{infoError}</div>}
      {info && (
        <p className="muted build-info">
          <code>{info.project.name}</code>
          {info.project.engineAssociation && <> · UE {info.project.engineAssociation}</>}
          {info.engineDir && <> · Engine <code>{info.engineDir}</code></>}
          {info.editorRunning ? ' · Editor läuft' : ' · Editor ist zu'}
          {!info.project.editorTarget && ' · ohne C++-Code, nichts zu bauen'}
        </p>
      )}
      {info?.engineError && (
        <div className="issue error build-engine">
          <div>{info.engineError}</div>
          <div className="field-row">
            <label className="field field-grow">
              Ordner der Unreal-Installation
              <input value={engineDir} placeholder={info.platform === 'macOS' ? '/Users/Shared/Epic Games/UE_5.8' : 'C:\\Program Files\\Epic Games\\UE_5.8'} onChange={(e) => setEngineDir(e.target.value)} />
            </label>
            <button onClick={() => { setEngineDirSetting(engineDir); void refresh(); }}>Übernehmen</button>
          </div>
        </div>
      )}

      {!needsFullBuild && canLiveCode && (
        <div className="issue info">
          Es haben sich nur .cpp-Dateien geändert. Live Coding reicht, der Editor bleibt offen.{' '}
          <button className="link" disabled={running} onClick={() => void liveCoding()}>Live Coding auslösen</button>
        </div>
      )}

      <label className="field field-check plan-option">
        <input type="checkbox" checked={projectFiles} disabled={running} onChange={(e) => setProjectFiles(e.target.checked)} />
        Projektdateien für die IDE neu erzeugen{newFiles ? ' (empfohlen, es gibt neue Dateien)' : ''}
      </label>

      <div className="step-actions">
        {!running ? (
          <>
            <button className="primary" disabled={!info || !!info.engineError} onClick={() => void go(true)}>Bauen und Editor starten</button>
            <button disabled={!info || !!info.engineError || !info.project.editorTarget} onClick={() => void go(false)}>Nur bauen</button>
          </>
        ) : (
          <button onClick={cancel}>Abbrechen</button>
        )}
        <span className="spacer" />
        {lines.length > 0 && <button className="ghost" onClick={() => setShowLog(!showLog)}>{showLog ? 'Log ausblenden' : `Log (${lines.length} Zeilen)`}</button>}
      </div>

      {phase && (
        <ol className="build-phases" aria-live="polite">
          {shownPhases.map((p) => (
            <li key={p.id} className={stepClass(p.id)}>{p.label}</li>
          ))}
        </ol>
      )}
      {note && <div className={`issue ${phase === 'failed' ? 'error' : 'info'}`}>{note}</div>}
      {phase === 'done' && <div className="issue info">Fertig.{status !== 'connected' ? ' Die App verbindet sich, sobald der Editor bereit ist.' : ''}</div>}

      {errorCount > 0 && (
        <div className="build-errors">
          <h3>{errorCount} Fehler</h3>
          {groups.map((g) => (
            <div key={g.className ?? '_'} className="build-error-group">
              <div className="build-error-class">
                {g.className ? (
                  <button className="link" onClick={() => {
                    const index = project.classes.findIndex((c) => c.name === g.className);
                    if (index >= 0) dispatch({ type: 'select', index });
                  }}>{g.className}</button>
                ) : 'Ohne Klasse (Linker, Engine oder eigene Dateien)'}
              </div>
              <ul>
                {g.messages.slice(0, 8).map((m) => (
                  <li key={m.raw}>
                    {m.file && <code>{m.file.split('/').pop()}{m.line ? `:${m.line}` : ''}</code>} {m.code && <span className="muted">{m.code}</span>} {m.message}
                  </li>
                ))}
                {g.messages.length > 8 && <li className="muted">… und {g.messages.length - 8} weitere</li>}
              </ul>
            </div>
          ))}
        </div>
      )}

      {showLog && (
        <pre className="build-log">
          {lines.join('\n')}
          <div ref={logEnd} />
        </pre>
      )}
    </section>
  );
}
