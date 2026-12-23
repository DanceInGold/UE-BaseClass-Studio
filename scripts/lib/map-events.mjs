/**
 * Ausgabe von scripts/world-map.mjs als JSON-Zeilen (`--json`), damit das Editor-Plugin mitlesen kann.
 * Gegenstück im Plugin: BcsWorldMapSetup.cpp.
 *
 *   {"type":"log","text"}                    Zeile fürs Output Log
 *   {"type":"step","index","count","text"}   neuer Schritt
 *   {"type":"progress","done","total","unit"} Fortschritt im Schritt, total 0 = unbekannt, unit "bytes" oder ""
 *   {"type":"status",…}                      Auswahl und Zustand, siehe runStatus
 *   {"type":"error","text"}                  gescheitert, danach Ende mit Exit 1
 *   {"type":"done","text"}                   fertig
 */
import { writeSync } from 'node:fs';

let json = false;
let last = 0;

export const jsonMode = () => json;

export const mb = (bytes) => `${(bytes / 1e6).toFixed(1)} MB`;

/** Schreibt sofort und vollständig, auch direkt vor process.exit. Reines ASCII, weil Unreal die Pipe stückweise liest. */
export function emit(event) {
  if (!json) return;
  const line = JSON.stringify(event).replace(/[\u007f-\uffff]/g, (c) => `\\u${c.charCodeAt(0).toString(16).padStart(4, '0')}`);
  const bytes = Buffer.from(`${line}\n`, 'latin1');
  for (let at = 0; at < bytes.length;) {
    try {
      at += writeSync(1, bytes, at);
    } catch (e) {
      if (e.code === 'EAGAIN') Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, 10);
      else process.exit(1); // Der Editor ist weg, niemand liest mehr mit
    }
  }
}

export function startJson() {
  json = true;
  console.log = (...text) => emit({ type: 'log', text: text.join(' ') });
  console.error = (...text) => emit({ type: 'error', text: text.join(' ') });
  const crash = (e) => {
    emit({ type: 'error', text: explain(e) });
    process.exit(1);
  };
  process.on('uncaughtException', crash);
  process.on('unhandledRejection', crash);
}

export function step(index, count, text) {
  last = 0;
  if (json) emit({ type: 'step', index, count, text });
  else console.log(`== ${index}/${count} ${text}`);
}

/** Höchstens fünf Meldungen pro Sekunde, den Rest verschluckt sie. */
export function progress(done, total, unit = '') {
  if (!json) return;
  const now = Date.now();
  if (now - last < 200 && done !== total) return;
  last = now;
  emit({ type: 'progress', done, total, unit });
}

/** Fehler des Systems in einem Satz, den man ohne Node-Kenntnisse versteht. */
export function explain(error) {
  const code = error?.cause?.code ?? error?.code;
  if (code === 'ENOSPC') return 'Die Festplatte ist voll.';
  if (code === 'ERR_FS_FILE_TOO_LARGE' || /heap|allocation failed|invalid array length/i.test(error?.message ?? '')) return `Der Arbeitsspeicher reicht nicht (${error.message}).`;
  if (['ENOTFOUND', 'EAI_AGAIN', 'ECONNREFUSED', 'ECONNRESET', 'ETIMEDOUT', 'UND_ERR_CONNECT_TIMEOUT', 'UND_ERR_SOCKET', 'UND_ERR_BODY_TIMEOUT'].includes(code)) return `keine Verbindung (${code})`;
  return error?.cause?.message ?? error?.message ?? String(error);
}
