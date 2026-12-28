import { geoToUnit, unitToGeo } from './geo.js';
import { zoneContains, zoneId, type LonLat, type WorldZone, type ZoneSide } from './zones.js';

/** `source` einer zufällig verteilten Zone. Ein neuer Lauf darf sie ersetzen. */
export const RANDOM_SOURCE = 'random';
/** `source` einer Zufallszone, die mit den anderen alles Wasser bedeckt. */
export const RANDOM_COVER_SOURCE = 'random:cover';
/** `source` einer solchen Zone, die jemand geändert hat. Ein neuer Lauf lässt sie stehen. */
export const COVER_SOURCE = 'cover';

export const isRandomZone = (zone: WorldZone): boolean => zone.source === RANDOM_SOURCE || zone.source === RANDOM_COVER_SOURCE;
/** Reicht unter das Land, die Küste ist die sichtbare Grenze. */
export const isCoverZone = (zone: WorldZone): boolean => zone.source === RANDOM_COVER_SOURCE || zone.source === COVER_SOURCE;

/** Ausschnitt in Weltanteilen (u nach Osten, v nach Süden). `east` darf über 1 hinausgehen. */
export interface ZoneRegion {
  west: number;
  east: number;
  north: number;
  south: number;
}

export interface RandomZoneOptions {
  /** Wie viele Zonen je Seite. */
  counts: Record<ZoneSide, number>;
  region: ZoneRegion;
  /** Kleinster und größter Radius, als Anteil der kürzeren Seite des Ausschnitts. */
  radius: [number, number];
  /** Gleicher Startwert, gleiche Zonen. */
  seed: number;
  isLand: (u: number, v: number) => boolean;
  /** Namen der neuen Zonen, z. B. „Feindliche Zone 3“. */
  nameOf: (side: ZoneSide, index: number) => string;
}

/** Bis hier liegen Zufallszonen, mit Abstand zum Packeis bei 80°. */
export const RANDOM_MAX_LATITUDE = 75;
/** So viel einer Zone muss auf See liegen. */
const MIN_SEA = 0.6;
const ATTEMPTS = 400;

/** Kleiner Zufallsgenerator mit Startwert (mulberry32), 0 bis 1. */
export function seededRandom(seed: number): () => number {
  let a = seed >>> 0;
  return () => {
    a = (a + 0x6d2b79f5) >>> 0;
    let t = a;
    t = Math.imul(t ^ (t >>> 15), t | 1);
    t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

/**
 * Verteilt Zonen zufällig im Ausschnitt: auf See, ohne Überschneidung untereinander und mit selbst gezeichneten Zonen.
 * Seegebiete (`sea:`) dürfen darunter liegen, im Spiel gilt die kleinere Zone. Ist zu wenig Platz, kommen weniger zurück.
 */
export function randomZones(existing: WorldZone[], options: RandomZoneOptions): WorldZone[] {
  const random = seededRandom(options.seed);
  const limit = geoToUnit(0, RANDOM_MAX_LATITUDE)[1];
  const { west, east } = options.region;
  const north = Math.max(options.region.north, limit);
  const south = Math.min(options.region.south, 1 - limit);
  if (!(south > north) || !(east > west)) return [];
  const width = Math.min(1, east - west);
  const edge = Math.min(width, south - north);
  const own = existing.filter((z) => !z.source?.startsWith('sea:'));

  // Seiten mischen, damit bei wenig Platz nicht immer dieselbe fehlt
  const sides = (Object.entries(options.counts) as [ZoneSide, number][]).flatMap(([side, n]) => Array.from({ length: Math.max(0, Math.floor(n)) }, () => side));
  for (let i = sides.length - 1; i > 0; i--) {
    const j = Math.floor(random() * (i + 1));
    [sides[i], sides[j]] = [sides[j]!, sides[i]!];
  }

  const circles: { u: number; v: number; r: number }[] = [];
  const ids = existing.map((z) => z.id);
  const names = new Set(existing.map((z) => z.name));
  const numbers: Record<ZoneSide, number> = { enemy: 0, friendly: 0, neutral: 0 };
  const out: WorldZone[] = [];
  for (const side of sides) {
    for (let attempt = 0; attempt < ATTEMPTS; attempt++) {
      // Findet sich lange nichts, werden die Zonen kleiner
      const shrink = 1 - (0.6 * attempt) / ATTEMPTS;
      const r = edge * (options.radius[0] + (options.radius[1] - options.radius[0]) * random()) * shrink;
      if (r * 2 >= edge) continue;
      const u = west + r + random() * Math.max(0, width - 2 * r);
      const v = north + r + random() * (south - north - 2 * r);
      if (circles.some((c) => Math.hypot(wrap(c.u - u), c.v - v) < (c.r + r) * 1.05)) continue;
      if (options.isLand(u, v)) continue;
      const points = blob(u, v, r, random);
      if (seaShare(u, v, points, options.isLand) < MIN_SEA) continue;
      const ring = toRing(u, points);
      if (own.some((z) => touches(z, ring, { u, v, r }))) continue;

      let name = '';
      do name = options.nameOf(side, ++numbers[side]);
      while (names.has(name));
      names.add(name);
      const id = zoneId(name, ids);
      ids.push(id);
      circles.push({ u, v, r });
      out.push({ id, name, side, source: RANDOM_SOURCE, polygons: [[ring]] });
      break;
    }
  }
  return out;
}

const wrap = (du: number): number => du - Math.round(du);

/** Unregelmäßiger Umriss innerhalb des Radius. Die Winkel wachsen immer, also kreuzt sich keine Seite. */
function blob(u: number, v: number, r: number, random: () => number): [number, number][] {
  const n = 8 + Math.floor(random() * 5);
  const turn = random() * Math.PI * 2;
  return Array.from({ length: n }, (_, i) => {
    const angle = turn + ((i + (random() - 0.5) * 0.6) / n) * Math.PI * 2;
    const reach = r * (0.65 + 0.35 * random());
    return [u + Math.cos(angle) * reach, v + Math.sin(angle) * reach];
  });
}

/** Anteil auf See, geprüft an der Mitte, den Ecken und auf halbem Weg dorthin. */
function seaShare(u: number, v: number, points: [number, number][], isLand: RandomZoneOptions['isLand']): number {
  const samples: [number, number][] = [[u, v], ...points, ...points.map(([x, y]): [number, number] => [(u + x) / 2, (v + y) / 2])];
  return samples.filter(([x, y]) => !isLand(x, y)).length / samples.length;
}

/** Fünf Stellen sind etwa ein Meter. Über die Naht bei 180° zählt die Länge einfach weiter. */
function toRing(u: number, points: [number, number][]): LonLat[] {
  const shift = Math.floor(u);
  const round = (x: number) => Math.round(x * 1e5) / 1e5;
  return points.map(([x, y]) => [round((x - shift - 0.5) * 360), round(unitToGeo(0.5, y).latitude)]);
}

function touches(zone: WorldZone, ring: LonLat[], circle: { u: number; v: number; r: number }): boolean {
  const [centerLon, centerLat] = [(circle.u - 0.5) * 360, unitToGeo(0.5, circle.v).latitude];
  if (zoneContains(zone.polygons, centerLon - 360 * Math.round(centerLon / 360), centerLat)) return true;
  if (ring.some(([lon, lat]) => zoneContains(zone.polygons, lon, lat))) return true;
  return zone.polygons.some(([outer]) => outer!.some((a, i) => {
    // Auch eine lange Seite, die nur durch den Kreis läuft, zählt
    const [au, av] = geoToUnit(...a);
    const [bu, bv] = geoToUnit(...outer![(i + 1) % outer!.length]!);
    const [ax, ay] = [wrap(au - circle.u), av - circle.v];
    const [dx, dy] = [bu - au, bv - av];
    const t = Math.max(0, Math.min(1, -(ax * dx + ay * dy) / (dx * dx + dy * dy || 1)));
    return Math.hypot(ax + dx * t, ay + dy * t) < circle.r;
  }));
}
