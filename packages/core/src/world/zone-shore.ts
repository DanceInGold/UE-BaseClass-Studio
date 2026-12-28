import { geoToUnit, unitToGeo } from './geo.js';
import { TILE_EXTENT, type LandMap, type LandTile } from './format.js';
import { zoneContains, type WorldZone } from './zones.js';

/** `noShore`: nur Land oder nur Wasser. `enclosed`: Das Wasser hat keine Verbindung ins offene Meer. */
export type HarbourAccess = 'ok' | 'noShore' | 'enclosed';

/** Raster in der Zone. */
const CELLS = 128;
/** Raster für den Weg ins Meer: fein genug für Hafenbecken und Flüsse, etwa 100 m bei kleinen Zonen. */
const WAY_CELLS = 384;
/** Mindestens so weit wird um die Zone herum gesucht: etwa 20 Seemeilen am Äquator, in Weltanteilen. */
const REACH = 20 / 21600;

/**
 * Hat die Zone ein Ufer, und kommt ein Schiff von dort ins offene Meer? Offen heißt: bis an den Rand eines Ausschnitts,
 * der viermal so groß wie die Zone ist. Tiefen kennt die Karte nicht, das Spiel vertieft Hafen und Zufahrt selbst.
 * `step` sagt, wie weit die Fragen auseinander liegen, damit niemand feinere Kacheln lädt als nötig.
 */
export function harbourAccess(zone: WorldZone, isLand: (u: number, v: number, step: number) => boolean): HarbourAccess {
  let [west, east, north, south] = [Infinity, -Infinity, Infinity, -Infinity];
  for (const [outer] of zone.polygons) {
    for (const p of outer!) {
      const [u, v] = geoToUnit(...p);
      west = Math.min(west, u);
      east = Math.max(east, u);
      north = Math.min(north, v);
      south = Math.max(south, v);
    }
  }
  // Erst fein in der Zone selbst: Gibt es Land und Wasser?
  let land = false;
  const starts: [number, number][] = [];
  const fine = Math.max(east - west, south - north) / CELLS;
  for (let i = 0; i < CELLS * CELLS; i++) {
    const u = west + (((i % CELLS) + 0.5) / CELLS) * (east - west);
    const v = north + ((Math.floor(i / CELLS) + 0.5) / CELLS) * (south - north);
    const at = unitToGeo(u, v);
    if (!zoneContains(zone.polygons, at.longitude, at.latitude)) continue;
    if (isLand(u, v, fine)) land = true;
    else starts.push([u, v]);
  }
  if (!land || !starts.length) return 'noShore';

  // Dann von Zelle zu Zelle nach draußen
  const half = Math.max((east - west) * 2, (south - north) * 2, REACH);
  const [u0, v0] = [(west + east) / 2 - half, (north + south) / 2 - half];
  const step = (half * 2) / WAY_CELLS;
  const seen = new Uint8Array(WAY_CELLS * WAY_CELLS);
  const queue: number[] = [];
  const visit = (x: number, y: number) => {
    const cell = y * WAY_CELLS + x;
    if (seen[cell]) return;
    seen[cell] = 1;
    if (!isLand(u0 + (x + 0.5) * step, v0 + (y + 0.5) * step, step)) queue.push(cell);
  };
  for (const [u, v] of starts) visit(Math.floor((u - u0) / step), Math.floor((v - v0) / step));
  while (queue.length) {
    const cell = queue.pop()!;
    const [x, y] = [cell % WAY_CELLS, Math.floor(cell / WAY_CELLS)];
    if (x === 0 || y === 0 || x === WAY_CELLS - 1 || y === WAY_CELLS - 1) return 'ok';
    visit(x - 1, y);
    visit(x + 1, y);
    visit(x, y - 1);
    visit(x, y + 1);
  }
  return 'enclosed';
}

const BITS = 512;
const bitmaps = new WeakMap<LandTile, Uint8Array>();

/** Kachel als Raster aus Land und Wasser. Einmal gerechnet ist jede weitere Frage nur noch ein Nachschlagen. */
function bitmapOf(t: LandTile): Uint8Array {
  let bits = bitmaps.get(t);
  if (bits) return bits;
  bits = new Uint8Array(BITS * BITS);
  const scale = BITS / TILE_EXTENT;
  for (let i = 0; i < t.triangles.length; i += 3) {
    const [a, b, c] = [t.triangles[i]! * 2, t.triangles[i + 1]! * 2, t.triangles[i + 2]! * 2];
    const x = [t.points[a]! * scale - 0.5, t.points[b]! * scale - 0.5, t.points[c]! * scale - 0.5];
    const y = [t.points[a + 1]! * scale - 0.5, t.points[b + 1]! * scale - 0.5, t.points[c + 1]! * scale - 0.5];
    const last = Math.min(BITS - 1, Math.floor(Math.max(...y)));
    for (let row = Math.max(0, Math.ceil(Math.min(...y))); row <= last; row++) {
      let [from, to] = [Infinity, -Infinity];
      for (let k = 0; k < 3; k++) {
        const n = (k + 1) % 3;
        if (Math.min(y[k]!, y[n]!) > row || Math.max(y[k]!, y[n]!) < row) continue;
        const at = y[k] === y[n] ? [x[k]!, x[n]!] : [x[k]! + ((row - y[k]!) / (y[n]! - y[k]!)) * (x[n]! - x[k]!)];
        from = Math.min(from, ...at);
        to = Math.max(to, ...at);
      }
      const end = Math.min(BITS - 1, Math.floor(to));
      if (from <= end) bits.fill(1, row * BITS + Math.max(0, Math.ceil(from)), row * BITS + end + 1);
    }
  }
  bitmaps.set(t, bits);
  return bits;
}

/**
 * Land oder Wasser für `harbourAccess`, aus Kacheln in der passenden Stufe. Fehlt eine Kachel noch, gilt sie als Wasser
 * und wird angefordert: Das Ergebnis stimmt erst, wenn danach nichts mehr geladen wird.
 */
export function landProbe(map: LandMap): (u: number, v: number, step: number) => boolean {
  let last = { stage: -1, column: -1, row: -1, land: false, bits: null as Uint8Array | null, entry: { stage: 0, column: 0, row: 0 } };
  return (u, v, step) => {
    const stage = Math.max(0, Math.min(map.maxStage, Math.ceil(-Math.log2(step * BITS * 2))));
    const n = 2 ** stage;
    const x = (u - Math.floor(u)) * n;
    const y = Math.max(0, Math.min(1 - 1e-12, v)) * n;
    const [column, row] = [Math.floor(x), Math.floor(y)];
    if (last.stage !== stage || last.column !== column || last.row !== row) {
      const { entry, land } = map.lookup(stage, column, row);
      const tile = entry && map.tile(entry);
      last = { stage, column, row, land, bits: tile ? bitmapOf(tile) : null, entry: entry ?? last.entry };
      if (entry) last.land = false;
    }
    if (!last.bits) return last.land;
    const scale = 2 ** (last.entry.stage - stage);
    const at = (p: number, start: number) => Math.min(BITS - 1, Math.floor((p * scale - start) * BITS));
    return last.bits[at(y, last.entry.row) * BITS + at(x, last.entry.column)] === 1;
  };
}
