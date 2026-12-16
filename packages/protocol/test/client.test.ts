import { describe, expect, it } from 'vitest';
import { BridgeClient, type SocketLike } from '../src/index.js';

/** Socket, der sofort mit einem Grund scheitert, wie der Socket der Desktop-App aus Rust. */
function failingSocket(message: string): SocketLike {
  const socket: SocketLike = { readyState: 0, send() {}, close() {}, onopen: null, onclose: null, onerror: null, onmessage: null };
  setTimeout(() => {
    socket.readyState = 3;
    socket.onerror?.({ message });
    socket.onclose?.({ reason: message });
  }, 0);
  return socket;
}

describe('BridgeClient', () => {
  it('nennt den Grund, den der Socket mitgibt', async () => {
    const statuses: string[] = [];
    const client = new BridgeClient({
      appVersion: 'test',
      credentials: () => ({ port: 38510, token: 't' }),
      createSocket: () => failingSocket('127.0.0.1:38510 lehnt ab.'),
      onStatus: (status, detail) => statuses.push(`${status}${detail.error ? `: ${detail.error}` : ''}`),
    });
    await expect(client.connect()).rejects.toThrow('Unter Port 38510 antwortet kein Editor. 127.0.0.1:38510 lehnt ab.');
    expect(statuses.at(-1)).toContain('lehnt ab');
  });

  it('bleibt ohne Grund bei der bisherigen Meldung', async () => {
    const client = new BridgeClient({
      appVersion: 'test',
      credentials: () => ({ port: 38511, token: 't' }),
      createSocket: () => failingSocket(''),
    });
    await expect(client.connect()).rejects.toThrow(/^Unter Port 38511 antwortet kein Editor\.$/);
  });
});
