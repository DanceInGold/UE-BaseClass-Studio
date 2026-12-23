/** Große Rohdaten laden, mit Fortschritt und Fortsetzen nach einem Abbruch. */
import { createWriteStream, existsSync, mkdirSync, readFileSync, renameSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { dirname } from 'node:path';
import { Readable, Transform } from 'node:stream';
import { pipeline } from 'node:stream/promises';
import { explain, jsonMode, mb, progress } from './map-events.mjs';

/**
 * Lädt eine Datei. Bricht die Verbindung ab oder wird das Skript beendet, macht der nächste Versuch an der
 * Stelle weiter, solange der Server noch dieselbe Datei hat (ETag).
 */
export async function downloadFile(url, target, { wait = 2000 } = {}) {
  if (existsSync(target)) {
    console.log(`Schon da: ${target}`);
    return;
  }
  mkdirSync(dirname(target), { recursive: true });
  console.log(`Lade ${url}`);
  const part = `${target}.part`;
  const note = `${part}.json`;
  for (let attempt = 1; ; attempt++) {
    const before = existsSync(part) ? statSync(part).size : 0;
    try {
      await downloadPart(url, part, note);
      break;
    } catch (e) {
      if (e.final) throw e;
      const got = existsSync(part) ? statSync(part).size : 0;
      // Solange etwas ankommt, lohnt ein neuer Versuch. Ohne Fortschritt höchstens drei
      if (got > before) attempt = 0;
      if (attempt >= 3) throw new Error(`Download fehlgeschlagen: ${explain(e)}\n${url}${existsSync(note) ? `\nBeim nächsten Versuch geht es bei ${mb(got)} weiter.` : ''}`);
      console.log(`  Verbindung unterbrochen (${explain(e)}), neuer Versuch`);
      await new Promise((r) => setTimeout(r, wait));
    }
  }
  const size = statSync(part).size;
  renameSync(part, target);
  rmSync(note, { force: true });
  console.log(`  fertig: ${target} (${mb(size)})`);
}

async function downloadPart(url, part, note) {
  let etag = '';
  let from = 0;
  try {
    const known = JSON.parse(readFileSync(note, 'utf8'));
    if (known.url === url && existsSync(part)) [etag, from] = [known.etag, statSync(part).size];
  } catch {
    // Kein angefangener Download
  }
  const res = await fetch(url, from ? { headers: { Range: `bytes=${from}-`, 'If-Range': etag } } : {});
  if (res.status === 416) {
    rmSync(part, { force: true });
    rmSync(note, { force: true });
    throw new Error('Teilstück passt nicht mehr, Neustart von vorn');
  }
  if (!res.ok || !res.body) throw Object.assign(new Error(`Download fehlgeschlagen (HTTP ${res.status}): ${url}`), { final: res.status < 500 });
  if (res.status !== 206) from = 0;
  const encoded = !!res.headers.get('content-encoding');
  const length = Number(res.headers.get('content-length')) || 0;
  const total = length && !encoded ? from + length : 0;
  if (from) console.log(`  weiter bei ${mb(from)}`);
  else {
    // Nur ein fester ETag (nicht W/…) erlaubt, später an ein Teilstück anzuhängen
    const tag = res.headers.get('etag') ?? '';
    if (tag.startsWith('"') && !encoded && res.headers.get('accept-ranges') === 'bytes') writeFileSync(note, JSON.stringify({ url, etag: tag }));
    else rmSync(note, { force: true });
  }
  let done = from;
  let shown = from;
  const count = new Transform({
    transform(chunk, _enc, cb) {
      done += chunk.length;
      progress(done, total, 'bytes');
      if (!jsonMode() && done - shown > 5e7) {
        shown = done;
        console.log(`  ${mb(done)}${total ? ` von ${mb(total)}` : ''}`);
      }
      cb(null, chunk);
    },
  });
  await pipeline(Readable.fromWeb(res.body), count, createWriteStream(part, { flags: from ? 'a' : 'w' }));
  if (total && done !== total) throw new Error(`unvollständig, ${mb(done)} von ${mb(total)}`);
}
