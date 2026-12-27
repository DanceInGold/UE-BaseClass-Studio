import { geoToUnit, unitToGeo } from './geo.js';
import { zoneContains, type WorldZone } from './zones.js';

/** `noShore`: nur Land oder nur Wasser. `enclosed`: Das Wasser hat keine Verbindung ins offene Meer. */
export type HarbourAccess = 'ok' | 'noShore' | 'enclosed';

const CELLS = 128;
/** Mindestens so weit wird um die Zone herum gesucht: etwa 20 Seemeilen am Äquator, in Weltanteilen. */
const REACH = 20 / 21600;

/**
 * Hat die Zone ein Ufer, und kommt ein Schiff von dort ins offene Meer? Offen heißt: bis an den Rand eines Ausschnitts,
 * der viermal so groß wie die Zone ist. Tiefen kennt die Karte nicht, das Spiel vertieft Hafen und Zufahrt selbst.
 */
export function harbourAccess(zone: WorldZone, isLand: (u: number, v: number) => boolean): HarbourAccess {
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
  for (let i = 0; i < CELLS * CELLS; i++) {
    const u = west + (((i % CELLS) + 0.5) / CELLS) * (east - west);
    const v = north + ((Math.floor(i / CELLS) + 0.5) / CELLS) * (south - north);
    const at = unitToGeo(u, v);
    if (!zoneContains(zone.polygons, at.longitude, at.latitude)) continue;
    if (isLand(u, v)) land = true;
    else starts.push([u, v]);
  }
  if (!land || !starts.length) return 'noShore';

  // Dann von Zelle zu Zelle nach draußen
  const half = Math.max((east - west) * 2, (south - north) * 2, REACH);
  const [u0, v0] = [(west + east) / 2 - half, (north + south) / 2 - half];
  const step = (half * 2) / CELLS;
  const seen = new Uint8Array(CELLS * CELLS);
  const queue: number[] = [];
  const visit = (x: number, y: number) => {
    const cell = y * CELLS + x;
    if (seen[cell]) return;
    seen[cell] = 1;
    if (!isLand(u0 + (x + 0.5) * step, v0 + (y + 0.5) * step)) queue.push(cell);
  };
  for (const [u, v] of starts) visit(Math.floor((u - u0) / step), Math.floor((v - v0) / step));
  while (queue.length) {
    const cell = queue.pop()!;
    const [x, y] = [cell % CELLS, Math.floor(cell / CELLS)];
    if (x === 0 || y === 0 || x === CELLS - 1 || y === CELLS - 1) return 'ok';
    visit(x - 1, y);
    visit(x + 1, y);
    visit(x, y - 1);
    visit(x, y + 1);
  }
  return 'enclosed';
}
