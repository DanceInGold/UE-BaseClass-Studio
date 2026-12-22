import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import { TOOL_VERSION } from '@bcs/core';
import { BridgeClient, type BridgeStatus, type Credentials, type HelloResult, type MethodName, type Methods } from '@bcs/protocol';
import type { Action } from './state';
import { desktopSocket, diagLogFile, isDesktop, launchProject, launchView, readSession } from './platform';

/** Wie die App an Port und Token kommt. */
export type ConnectRequest =
  /** Direkt eingegeben oder aus dem Link des Mock-Plugins. */
  | { kind: 'direct'; port: number; token: string }
  /** Desktop-App: Projektordner, daraus die session.json des Plugins. */
  | { kind: 'project'; projectDir: string };

export interface Connection {
  status: BridgeStatus;
  hello?: HelloResult;
  error?: string;
}

export interface Bridge {
  connection: Connection;
  /** Womit zuletzt verbunden wurde, als Vorbelegung für den Dialog. */
  last: ConnectRequest | null;
  connect: (request: ConnectRequest) => Promise<void>;
  disconnect: () => void;
  request: <M extends MethodName>(method: M, params: Methods[M]['params']) => Promise<Methods[M]['result']>;
}

const STORAGE_KEY = 'bcs.connect.v1';

function remembered(): ConnectRequest | null {
  try {
    // Ein Token gilt nur, solange der Editor läuft. Darum im Browser nur für die Sitzung merken.
    const raw = sessionStorage.getItem(STORAGE_KEY) ?? localStorage.getItem(STORAGE_KEY);
    const parsed = raw ? (JSON.parse(raw) as ConnectRequest) : null;
    if (parsed?.kind === 'direct' && Number.isInteger(parsed.port) && typeof parsed.token === 'string') return parsed;
    if (parsed?.kind === 'project' && typeof parsed.projectDir === 'string' && isDesktop) return parsed;
  } catch {
    // unlesbar: ohne Vorbelegung weiter
  }
  return null;
}

function remember(request: ConnectRequest | null): void {
  try {
    sessionStorage.removeItem(STORAGE_KEY);
    localStorage.removeItem(STORAGE_KEY);
    if (request?.kind === 'direct') sessionStorage.setItem(STORAGE_KEY, JSON.stringify(request));
    if (request?.kind === 'project') localStorage.setItem(STORAGE_KEY, JSON.stringify(request));
  } catch {
    // Speicher gesperrt: dann eben nicht merken
  }
}

/**
 * Liest `#connect=<port>:<token>` aus der Adresse und entfernt es, damit das Token nicht im Verlauf bleibt.
 * Mit `&view=world` am Ende öffnet der Link gleich die Weltkarte.
 */
function fromLink(dispatch: (a: Action) => void): ConnectRequest | null {
  const m = /^#connect=(\d{2,5}):([A-Za-z0-9_-]{8,}?)(?:&view=(\w+))?$/.exec(window.location.hash);
  if (!m) return null;
  if (m[3] === 'world') dispatch({ type: 'view', view: 'world' });
  history.replaceState(null, '', window.location.pathname + window.location.search);
  return { kind: 'direct', port: Number(m[1]), token: m[2]! };
}

function credentialsFor(request: ConnectRequest): () => Promise<Credentials> {
  return async () => (request.kind === 'direct' ? { port: request.port, token: request.token } : readSession(request.projectDir));
}

/** Meldet einen Fehlschlag. In der Desktop-App mit dem Pfad zum Verbindungsprotokoll, das jeden Schritt nennt. */
async function reportFailure(dispatch: (a: Action) => void, e: unknown): Promise<void> {
  const log = isDesktop ? await diagLogFile().catch(() => null) : null;
  const hint = log ? ` Protokoll: ${log}` : '';
  dispatch({ type: 'toast', kind: 'error', text: `Verbindung fehlgeschlagen: ${(e as Error).message}${hint}` });
}

/** Verbindung zum Plugin: Status für die Oberfläche, Workspace vom Editor, Reaktion auf Events. */
export function useBridge(dispatch: (a: Action) => void): Bridge {
  const [connection, setConnection] = useState<Connection>({ status: 'offline' });
  const [last, setLast] = useState<ConnectRequest | null>(() => remembered());
  const client = useRef<BridgeClient | null>(null);
  const started = useRef(false);

  const loadWorkspace = useCallback(
    async (c: BridgeClient) => {
      try {
        const snap = await c.request('workspace.getSnapshot', {});
        if (client.current === c) dispatch({ type: 'loadWorkspace', workspace: snap.workspace, name: `${snap.workspace.project} (Editor)` });
      } catch (e) {
        if (client.current === c && c.status === 'connected') dispatch({ type: 'toast', kind: 'error', text: `Workspace nicht lesbar: ${(e as Error).message}` });
      }
    },
    [dispatch],
  );

  const disconnect = useCallback(() => {
    client.current?.close();
    client.current = null;
    remember(null);
    setConnection({ status: 'offline' });
  }, []);

  const connect = useCallback(
    async (request: ConnectRequest, quiet = false) => {
      client.current?.close();
      let wasConnected = false;
      const c = new BridgeClient({
        appVersion: TOOL_VERSION,
        credentials: credentialsFor(request),
        // In der Desktop-App öffnet Rust den Socket, nicht die WebView (WebView2 sperrt sonst 127.0.0.1).
        ...(isDesktop ? { createSocket: desktopSocket } : {}),
        onStatus: (status, detail) => {
          if (client.current !== c) return;
          setConnection({ status, ...(detail.hello ? { hello: detail.hello } : c.hello ? { hello: c.hello } : {}), ...(detail.error ? { error: detail.error } : {}) });
          if (status === 'connected') {
            if (wasConnected) dispatch({ type: 'toast', kind: 'info', text: 'Der Editor ist wieder da.' });
            wasConnected = true;
            void loadWorkspace(c);
          }
          if (status === 'offline' && wasConnected && detail.error) dispatch({ type: 'toast', kind: 'warn', text: detail.error });
        },
        onEvent: (method, params) => {
          if (client.current !== c) return;
          if (method === 'workspace.changed') void loadWorkspace(c);
          if (method === 'editor.closing') {
            const restart = (params as { restart: boolean }).restart;
            dispatch({ type: 'toast', kind: 'info', text: restart ? 'Der Editor startet neu. Die App verbindet sich danach von selbst wieder.' : 'Der Editor wurde beendet.' });
            if (!restart) disconnect();
          }
        },
      });
      client.current = c;
      setLast(request);
      try {
        await c.connect();
        remember(request);
      } catch (e) {
        if (client.current === c) client.current = null;
        if (quiet) setConnection({ status: 'offline' });
        else throw e;
      }
    },
    [dispatch, loadWorkspace, disconnect],
  );

  // Beim Start: Link vom Mock-Plugin, sonst die letzte Verbindung still versuchen.
  useEffect(() => {
    if (started.current) return;
    started.current = true;
    const link = fromLink(dispatch);
    if (isDesktop) void launchView().then((view) => view === 'world' && dispatch({ type: 'view', view: 'world' })).catch(() => undefined);
    const fallback = () => {
      const request = link ?? remembered();
      if (request) {
        void connect(request, !link).catch((e: unknown) => void reportFailure(dispatch, e));
      }
    };
    if (!isDesktop || link) return fallback();
    // Vom Plugin geöffnet (--project): mit diesem Projekt verbinden, nicht mit dem letzten (FR-E07).
    void launchProject()
      .then((projectDir) => {
        if (!projectDir) return fallback();
        void connect({ kind: 'project', projectDir }).catch((e: unknown) => void reportFailure(dispatch, e));
      })
      .catch(fallback);
  }, [connect, dispatch]);

  // Der Link kann auch in ein schon offenes Fenster eingefügt werden. Dann lädt die Seite nicht neu.
  useEffect(() => {
    const onHash = () => {
      const link = fromLink(dispatch);
      if (link) void connect(link).catch((e: unknown) => void reportFailure(dispatch, e));
    };
    window.addEventListener('hashchange', onHash);
    return () => window.removeEventListener('hashchange', onHash);
  }, [connect, dispatch]);

  const request = useCallback<Bridge['request']>((method, params) => {
    const c = client.current;
    if (!c) return Promise.reject(new Error('Keine Verbindung zum Editor.'));
    return c.request(method, params);
  }, []);

  return useMemo(() => ({ connection, last, connect: (r: ConnectRequest) => connect(r), disconnect, request }), [connection, last, connect, disconnect, request]);
}
