import { ErrorCode, PROTOCOL_VERSION, type EventName, type Events, type HelloResult, type MethodName, type Methods, type RpcMessage } from './types.js';

export type BridgeStatus =
  /** Keine Verbindung, es wird auch keine versucht. */
  | 'offline'
  | 'connecting'
  | 'connected'
  /** Verbindung verloren, z. B. weil der Editor neu startet. Der Client versucht es weiter. */
  | 'reconnecting';

export interface Credentials {
  port: number;
  token: string;
}

export class BridgeError extends Error {
  constructor(message: string, readonly code: number, readonly data?: unknown) {
    super(message);
    this.name = 'BridgeError';
  }
}

/** Die Teile von WebSocket, die der Client braucht. Browser und Node 22 bringen sie mit. */
export interface SocketLike {
  readyState: number;
  binaryType?: string;
  send(data: string): void;
  close(code?: number, reason?: string): void;
  onopen: ((ev: unknown) => void) | null;
  onclose: ((ev: unknown) => void) | null;
  onerror: ((ev: unknown) => void) | null;
  onmessage: ((ev: { data: unknown }) => void) | null;
}
export type SocketFactory = (url: string) => SocketLike;

export interface BridgeOptions {
  /**
   * Liefert Port und Token. Wird vor jedem Verbindungsversuch gefragt, weil das Token bei jedem
   * Start des Editors wechselt. Die Desktop-App liest dafür die session.json neu.
   */
  credentials: () => Credentials | Promise<Credentials>;
  appVersion: string;
  onStatus?: (status: BridgeStatus, detail: { hello?: HelloResult; error?: string }) => void;
  onEvent?: <E extends EventName>(method: E, params: Events[E]) => void;
  /** Nach einem Abbruch neu verbinden. Standard: ja. */
  reconnect?: boolean;
  reconnectDelayMs?: number;
  pingIntervalMs?: number;
  requestTimeoutMs?: number;
  createSocket?: SocketFactory;
}

interface Pending {
  resolve: (value: unknown) => void;
  reject: (error: Error) => void;
  timer: ReturnType<typeof setTimeout>;
}

/** Grund aus einem Fehler- oder Close-Ereignis, falls der Socket einen mitgibt. */
function reasonOf(ev: unknown): string {
  const e = ev as { message?: unknown; reason?: unknown } | null;
  const text = typeof e?.message === 'string' && e.message ? e.message : typeof e?.reason === 'string' && e.reason ? e.reason : '';
  return text ? ` ${text}` : '';
}

const CLOSED_BY_USER = 'Verbindung getrennt.';

/**
 * Verbindung der App zum Plugin (FR-A01, FR-A03): meldet sich an, hält die Verbindung mit Pings
 * am Leben und verbindet sich nach einem Neustart des Editors von selbst wieder.
 */
export class BridgeClient {
  status: BridgeStatus = 'offline';
  hello: HelloResult | undefined;

  private socket: SocketLike | undefined;
  private nextId = 1;
  private readonly pending = new Map<number, Pending>();
  private pingTimer: ReturnType<typeof setInterval> | undefined;
  private retryTimer: ReturnType<typeof setTimeout> | undefined;
  private wanted = false;
  private readonly opts: Required<Pick<BridgeOptions, 'reconnect' | 'reconnectDelayMs' | 'pingIntervalMs' | 'requestTimeoutMs'>> & BridgeOptions;

  constructor(options: BridgeOptions) {
    this.opts = { reconnect: true, reconnectDelayMs: 1000, pingIntervalMs: 5000, requestTimeoutMs: 15000, ...options };
  }

  /** Verbindet und meldet sich an. Schlägt fehl, wenn Token oder Protokollversion nicht passen. */
  async connect(): Promise<HelloResult> {
    this.wanted = true;
    this.setStatus('connecting');
    try {
      return await this.open();
    } catch (e) {
      this.wanted = false;
      this.teardown();
      this.setStatus('offline', { error: (e as Error).message });
      throw e;
    }
  }

  /** Trennt die Verbindung und versucht es nicht erneut. */
  close(): void {
    this.wanted = false;
    this.teardown();
    this.setStatus('offline');
  }

  request<M extends MethodName>(method: M, params: Methods[M]['params']): Promise<Methods[M]['result']> {
    if (this.status !== 'connected' && method !== 'session.hello') {
      return Promise.reject(new BridgeError('Keine Verbindung zum Editor.', ErrorCode.NotAuthenticated));
    }
    return this.send(method, params);
  }

  private send<M extends MethodName>(method: M, params: Methods[M]['params']): Promise<Methods[M]['result']> {
    const socket = this.socket;
    if (!socket || socket.readyState !== 1) return Promise.reject(new BridgeError('Keine Verbindung zum Editor.', ErrorCode.NotAuthenticated));
    const id = this.nextId++;
    return new Promise((resolve, reject) => {
      const timer = setTimeout(() => {
        this.pending.delete(id);
        reject(new BridgeError(`Der Editor antwortet nicht auf ${method}.`, ErrorCode.InternalError));
      }, this.opts.requestTimeoutMs);
      this.pending.set(id, { resolve: resolve as (v: unknown) => void, reject, timer });
      socket.send(JSON.stringify({ jsonrpc: '2.0', id, method, params }));
    });
  }

  private async open(): Promise<HelloResult> {
    const { port, token } = await this.opts.credentials();
    const create = this.opts.createSocket ?? ((url: string) => new WebSocket(url) as unknown as SocketLike);
    const socket = create(`ws://127.0.0.1:${port}`);
    // Der Server von Unreal schickt Binär-Frames mit UTF-8 darin, der Mock schickt Text. Beides muss gehen.
    socket.binaryType = 'arraybuffer';
    this.socket = socket;

    await new Promise<void>((resolve, reject) => {
      socket.onopen = () => resolve();
      // Der Socket der Desktop-App nennt den Grund (abgelehnt, Zeitüberschreitung, Handshake), der Browser nicht.
      const failed = (ev: unknown) => reject(new BridgeError(`Unter Port ${port} antwortet kein Editor.${reasonOf(ev)}`, ErrorCode.InternalError));
      socket.onerror = failed;
      socket.onclose = failed;
    });
    socket.onerror = null;
    socket.onmessage = (ev) => this.receive(typeof ev.data === 'string' ? ev.data : new TextDecoder().decode(ev.data as ArrayBuffer));
    socket.onclose = () => this.lost(socket);

    const hello = await this.send('session.hello', { token, appVersion: this.opts.appVersion, protocolVersion: PROTOCOL_VERSION });
    this.hello = hello;
    this.pingTimer = setInterval(() => {
      this.send('session.ping', {}).catch(() => socket.close());
    }, this.opts.pingIntervalMs);
    this.setStatus('connected', { hello });
    return hello;
  }

  private receive(text: string): void {
    let msg: RpcMessage;
    try {
      msg = JSON.parse(text) as RpcMessage;
    } catch {
      return;
    }
    if ('method' in msg && !('id' in msg)) {
      this.opts.onEvent?.(msg.method, msg.params);
      return;
    }
    if (!('id' in msg) || msg.id === null) return;
    const waiting = this.pending.get(msg.id);
    if (!waiting) return;
    this.pending.delete(msg.id);
    clearTimeout(waiting.timer);
    if ('error' in msg) waiting.reject(new BridgeError(msg.error.message, msg.error.code, msg.error.data));
    else if ('result' in msg) waiting.resolve(msg.result);
  }

  private lost(socket: SocketLike): void {
    if (socket !== this.socket) return;
    this.teardown();
    if (!this.wanted) return;
    if (!this.opts.reconnect) {
      this.wanted = false;
      this.setStatus('offline', { error: 'Verbindung zum Editor verloren.' });
      return;
    }
    this.setStatus('reconnecting');
    this.retry();
  }

  private retry(): void {
    this.retryTimer = setTimeout(() => {
      if (!this.wanted) return;
      this.open().catch((e: unknown) => {
        if (!this.wanted) return;
        this.teardown();
        // Falsches Token oder falsche Version wird durch Warten nicht besser.
        if (e instanceof BridgeError && (e.code === ErrorCode.NotAuthenticated || e.code === ErrorCode.IncompatibleProtocol)) {
          this.wanted = false;
          this.setStatus('offline', { error: e.message });
          return;
        }
        this.retry();
      });
    }, this.opts.reconnectDelayMs);
  }

  private teardown(): void {
    clearInterval(this.pingTimer);
    clearTimeout(this.retryTimer);
    this.pingTimer = undefined;
    this.retryTimer = undefined;
    const socket = this.socket;
    this.socket = undefined;
    if (socket) {
      socket.onopen = socket.onclose = socket.onerror = socket.onmessage = null;
      try {
        socket.close();
      } catch {
        // schon zu
      }
    }
    for (const [, p] of this.pending) {
      clearTimeout(p.timer);
      p.reject(new BridgeError(CLOSED_BY_USER, ErrorCode.InternalError));
    }
    this.pending.clear();
  }

  private setStatus(status: BridgeStatus, detail: { hello?: HelloResult; error?: string } = {}): void {
    this.status = status;
    if (status === 'offline') this.hello = undefined;
    this.opts.onStatus?.(status, detail);
  }
}
