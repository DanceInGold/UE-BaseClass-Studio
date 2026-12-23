/** Ein Thread der Kartenpipeline, gestartet von map-parts.mjs. Bekommt Aufträge, schickt fertige Kacheln zurück. */
import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { parentPort, workerData } from 'node:worker_threads';
import * as core from '../../packages/core/dist/world/index.js';
import * as tiler from '../../packages/core/dist/world/tiler.js';
import * as sources from '../../packages/core/dist/world/sources.js';
import * as heights from '../../packages/core/dist/world/heights.js';

/** Sammelt Kacheln am Stück. Plätze in den Einträgen zählen ab dem Anfang des Stücks. */
function collector() {
  let blobs = [];
  let size = 0;
  return {
    write(blob) {
      blobs.push(blob);
      size += blob.length;
      return size - blob.length;
    },
    take() {
      const data = new Uint8Array(size);
      let at = 0;
      for (const b of blobs) {
        data.set(b, at);
        at += b.length;
      }
      blobs = [];
      size = 0;
      return data;
    },
  };
}
const send = (result, data) => parentPort.postMessage({ result, data }, [data.buffer]);

/** Zweige der Küstenpyramide. */
function land({ coarseFiles, osm, index, options }) {
  let coarse;
  return (parts) => {
    coarse ??= coarseFiles.flatMap((f) => sources.readLand(f));
    let fine = [];
    if (index) {
      const stage = tiler.splitStage(options);
      const areas = parts.map((p) => {
        const box = tiler.tileBox(stage, p.column, p.row);
        const nw = core.unitToGeo(box.west, box.north);
        const se = core.unitToGeo(box.east, box.south);
        // Etwas Luft gegen Rundung. Am Rand der Karte liegt noch Land jenseits von 85 Grad, das sie abschneidet
        return [nw.longitude - 1e-6, se.latitude - 1e-6, se.longitude + 1e-6, nw.latitude + 1e-6];
      });
      fine = sources.readIndexed(osm, index, areas);
    }
    const out = collector();
    tiler.buildParts({ ...options, coarse, fine, write: out.write }, parts, (part) => send(part, out.take()));
  };
}

/** Höhenkacheln aus den geladenen Kacheln der Quelle. */
function terrain({ dir, precision }) {
  const cache = new Map();
  const source = (zoom, column, row) => {
    const key = core.tileKey(zoom, column, row);
    if (cache.has(key)) return cache.get(key);
    const file = join(dir, String(zoom), String(column), `${row}.png`);
    const data = existsSync(file) ? readFileSync(file) : null;
    const tile = data?.length ? heights.decodeTerrarium(data) : null;
    if (cache.size >= 200) cache.delete(cache.keys().next().value);
    cache.set(key, tile);
    return tile;
  };
  return (jobs) => {
    const out = collector();
    const entries = jobs.map((j) => {
      const tile = heights.makeHeightTile(source, j.stage, j.column, j.row, j.extra, j.smoothInland);
      const blob = tile ? heights.encodeHeightTile(tile, precision) : null;
      return { stage: j.stage, column: j.column, row: j.row, own: core.TileState.Water, children: [3, 3, 3, 3], offset: blob ? out.write(blob) : 0, size: blob?.length ?? 0 };
    });
    send({ entries }, out.take());
  };
}

const work = { land, terrain }[workerData.kind](workerData);
parentPort.on('message', (job) => {
  work(job);
  parentPort.postMessage({ ready: true });
});
