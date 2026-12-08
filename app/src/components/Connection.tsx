import { useEffect, useRef, useState } from 'react';
import { DEFAULT_PORT } from '@bcs/protocol';
import { useStudio } from '../context';
import { isDesktop } from '../platform';

const LABEL = { offline: 'Offline', connecting: 'Verbinde …', connected: 'Verbunden', reconnecting: 'Editor startet neu …' } as const;

/** Verbindungsstatus in der Kopfzeile (FR-A03). Ein Klick öffnet den Dialog. */
export function ConnectionPill() {
  const { bridge } = useStudio();
  const [open, setOpen] = useState(false);
  const { status, hello } = bridge.connection;
  const title =
    status === 'connected' && hello
      ? `Verbunden mit ${hello.project}, Unreal Engine ${hello.engineVersion}, Plugin ${hello.pluginVersion}`
      : status === 'offline'
        ? 'Ohne Verbindung zum Unreal Editor. Workspace-Daten kommen aus einer Datei. Klicken zum Verbinden.'
        : LABEL[status];
  return (
    <>
      <button className={`conn conn-${status}`} title={title} onClick={() => setOpen(true)} aria-haspopup="dialog">
        <span className="conn-dot" aria-hidden />
        <span>{LABEL[status]}</span>
        {status === 'connected' && hello && <span className="conn-detail">{hello.project} · UE {hello.engineVersion}</span>}
      </button>
      {open && <ConnectDialog onClose={() => setOpen(false)} />}
    </>
  );
}

export function ConnectDialog({ onClose }: { onClose: () => void }) {
  const { bridge } = useStudio();
  const { status, hello, error } = bridge.connection;
  const last = bridge.last;
  const [projectDir, setProjectDir] = useState(last?.kind === 'project' ? last.projectDir : '');
  const [port, setPort] = useState(String(last?.kind === 'direct' ? last.port : DEFAULT_PORT));
  const [token, setToken] = useState(last?.kind === 'direct' ? last.token : '');
  const [busy, setBusy] = useState(false);
  const [failure, setFailure] = useState<string | null>(null);
  const dialog = useRef<HTMLDialogElement>(null);

  useEffect(() => {
    const d = dialog.current;
    if (d && !d.open) d.showModal();
  }, []);

  const portNumber = Number(port);
  const ready = isDesktop ? projectDir.trim().length > 0 : Number.isInteger(portNumber) && portNumber >= 1024 && portNumber <= 65535 && token.trim().length >= 8;

  const submit = async () => {
    setBusy(true);
    setFailure(null);
    try {
      await bridge.connect(isDesktop ? { kind: 'project', projectDir: projectDir.trim() } : { kind: 'direct', port: portNumber, token: token.trim() });
      onClose();
    } catch (e) {
      setFailure((e as Error).message || String(e));
    } finally {
      setBusy(false);
    }
  };

  return (
    <dialog ref={dialog} className="dialog" onClose={onClose} onCancel={onClose} aria-labelledby="conn-title">
      <h2 id="conn-title">Verbindung zum Unreal Editor</h2>
      {status === 'connected' && hello ? (
        <>
          <dl className="facts">
            <dt>Projekt</dt><dd>{hello.project}</dd>
            <dt>Ordner</dt><dd><code>{hello.projectDir}</code></dd>
            <dt>Engine</dt><dd>Unreal Engine {hello.engineVersion}</dd>
            <dt>Module</dt><dd>{hello.modules.join(', ') || 'keine'}</dd>
            <dt>Plugin</dt><dd>{hello.pluginVersion}, Protokoll {hello.protocolVersion}</dd>
          </dl>
          <div className="step-actions">
            <button className="ghost danger" onClick={() => { bridge.disconnect(); onClose(); }}>Trennen</button>
            <span className="spacer" />
            <button className="primary" onClick={onClose}>Schließen</button>
          </div>
        </>
      ) : status === 'reconnecting' ? (
        <>
          <p>Der Editor ist gerade nicht erreichbar, zum Beispiel weil er neu startet. Die App versucht es weiter und verbindet sich von selbst wieder.</p>
          <div className="step-actions">
            <button className="ghost danger" onClick={() => { bridge.disconnect(); onClose(); }}>Nicht mehr versuchen</button>
            <span className="spacer" />
            <button className="primary" onClick={onClose}>Schließen</button>
          </div>
        </>
      ) : (
        <form onSubmit={(e) => { e.preventDefault(); if (ready && !busy) void submit(); }}>
          <p className="muted">
            Die App arbeitet auch ohne Verbindung. Mit Verbindung kennt sie Blueprints, Tags und C++-Klassen des Projekts und schreibt die Dateien direkt hinein.
          </p>
          {isDesktop ? (
            <label className="field">
              Projektordner (dort liegt die <code>.uproject</code>)
              <input value={projectDir} onChange={(e) => setProjectDir(e.target.value)} spellCheck={false} autoFocus placeholder="z. B. D:\Unreal\SpaceGame oder /Users/du/Unreal/SpaceGame" />
              <span className="hint">Der Editor muss mit dem Plugin BaseClass Studio laufen. Die App liest Port und Token aus <code>Saved/BaseClassStudio/session.json</code>.</span>
            </label>
          ) : (
            <>
              <div className="field-row">
                <label className="field field-port">
                  Port
                  <input value={port} onChange={(e) => setPort(e.target.value)} inputMode="numeric" spellCheck={false} />
                </label>
                <label className="field field-grow">
                  Token
                  <input value={token} onChange={(e) => setToken(e.target.value)} spellCheck={false} autoFocus autoComplete="off" />
                </label>
              </div>
              <p className="hint">
                Im Browser gibst du Port und Token von Hand ein, sie stehen in <code>Saved/BaseClassStudio/session.json</code> im Projektordner. Zum Ausprobieren ohne Unreal: <code>pnpm mock</code> starten und den ausgegebenen Link öffnen.
              </p>
            </>
          )}
          {(failure ?? error) && <div className="issue error">{failure ?? error}</div>}
          <div className="step-actions">
            <button type="button" className="ghost" onClick={onClose}>Abbrechen</button>
            <span className="spacer" />
            <button type="submit" className="primary" disabled={!ready || busy}>{busy ? 'Verbinde …' : 'Verbinden'}</button>
          </div>
        </form>
      )}
    </dialog>
  );
}
