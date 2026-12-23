/** Kartenbau auf mehreren Kernen und Wiederverwenden fertiger Teile. Gerechnet wird in map-worker.mjs. */
import { createHash } from 'node:crypto';
import { closeSync, existsSync, openSync, readFileSync, readSync, rmSync, statSync, writeFileSync } from 'node:fs';
import { availableParallelism, totalmem } from 'node:os';
import { Worker } from 'node:worker_threads';

/** So viele Threads höchstens. Mehr bringt kaum noch Zeit, jeder hält aber eigene Küsten im Speicher. */
const MOST_THREADS = 8;

/** Ein Thread je 4 GB Arbeitsspeicher, und ein Kern bleibt für den Editor frei. */
export function threadCount({ cores = availableParallelism(), memory = totalmem() } = {}) {
  return Math.max(1, Math.min(cores - 1, MOST_THREADS, Math.floor(memory / 4e9)));
}

/** Verteilt Aufträge an Threads. `onResult(result, data)` läuft im Hauptthread, ein Ergebnis nach dem anderen. */
export async function runThreads(count, workerData, jobs, onResult) {
  let next = 0;
  const workers = Array.from({ length: Math.min(count, jobs.length) }, () => new Worker(new URL('./map-worker.mjs', import.meta.url), { workerData }));
  try {
    await Promise.all(workers.map((worker) => new Promise((resolve, reject) => {
      const more = () => {
        if (next < jobs.length) worker.postMessage(jobs[next++]);
        else resolve();
      };
      worker.on('error', reject);
      worker.on('exit', (code) => reject(new Error(`Ein Thread hat sich beendet (${code}).`)));
      worker.on('message', (m) => {
        try {
          if (m.ready) more();
          else onResult(m.result, m.data);
        } catch (e) {
          reject(e);
        }
      });
      more();
    })));
  } finally {
    await Promise.all(workers.map((w) => w.terminate()));
  }
}

/** Teilt eine Liste in höchstens `count` Stücke mit etwa gleich viel Arbeit. Die Reihenfolge bleibt. */
export function splitEvenly(items, count, weigh) {
  const weights = items.map(weigh);
  let rest = weights.reduce((a, b) => a + b, 0);
  const groups = [];
  let group = [];
  let sum = 0;
  items.forEach((item, i) => {
    const left = count - groups.length;
    // Lieber jetzt trennen, wenn das Stück mit dem nächsten weiter über den Schnitt käme, als es jetzt darunter liegt
    if (group.length && left > 1 && sum + weights[i] / 2 > rest / left) {
      groups.push(group);
      rest -= sum;
      group = [];
      sum = 0;
    }
    group.push(item);
    sum += weights[i];
  });
  if (group.length) groups.push(group);
  return groups;
}

export const partKey = (...values) => createHash('sha256').update(JSON.stringify(values)).digest('hex').slice(0, 16);

/** Größe und Änderungszeit statt des Inhalts, die Rohdaten sind über 1 GB groß. */
export const fileStamp = (file) => {
  const s = statSync(file);
  return `${s.size}:${Math.floor(s.mtimeMs)}`;
};

/** Liste der Teile neben einem mit `setup` gebauten Paket: `{ setupKey, land: { "Spalte/Zeile": [Schlüssel, Zustand] }, heights }`. */
export const partsFile = (map) => `${map}.parts.json`;

export function saveParts(map, parts) {
  writeFileSync(partsFile(map), JSON.stringify(parts));
}

/** Öffnet das zuletzt gebaute Paket, um fertige Teile daraus zu nehmen. `null`, wenn es keins gibt oder es nicht passt. */
export function openParts(map, readIndex) {
  let parts;
  let index;
  try {
    if (!existsSync(map)) return null;
    parts = JSON.parse(readFileSync(partsFile(map), 'utf8'));
    index = readIndex(map);
    // Nach einem Abbruch kann die Liste zu einem anderen Paket gehören
    if (!parts.setupKey || parts.setupKey !== index.info.setupKey) return null;
  } catch {
    rmSync(partsFile(map), { force: true });
    return null;
  }
  const fd = openSync(map, 'r');
  const read = (at, size) => {
    const data = new Uint8Array(size);
    if (readSync(fd, data, 0, size, at) !== size) throw new Error(`${map} ist unvollständig.`);
    return data;
  };
  return {
    parts,
    index,
    read,
    /** Kacheln eines Zweigs mit Plätzen ab dem Anfang von `data`. Sie stehen im Paket am Stück. */
    readPart(entries) {
      const filled = entries.filter((e) => e.size);
      const from = filled.reduce((m, e) => Math.min(m, e.offset), Infinity);
      const size = filled.reduce((m, e) => m + e.size, 0);
      if (!filled.length) return { entries, data: new Uint8Array(0) };
      if (filled.some((e) => e.offset + e.size > from + size)) return null;
      return { entries: entries.map((e) => ({ ...e, offset: e.size ? e.offset - from : 0 })), data: read(from, size) };
    },
    close: () => closeSync(fd),
  };
}
