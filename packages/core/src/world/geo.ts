/**
 * Koordinaten der Spielwelt (Anforderungen K-1 bis K-7): Die Position in der Weltebene ist die einzige Wahrheit.
 * Die Ebene ist die Erde in Mercator-Projektion, Norden = +X, Osten = +Y, damit ein Kompasskurs gleich dem Yaw ist.
 * Das Gegenstück im erzeugten C++ ist `BcsWorldMath` im Baustein `ws_core`. Beide rechnen gleich,
 * `scripts/test/world-cpp.test.mjs` vergleicht sie.
 *
 * Neben Zentimetern gibt es Weltanteile u und v von 0 bis 1: u nach Osten ab 180° West, v nach Süden ab der
 * Nordkante. Kacheln (Stufe, Spalte, Zeile) zählen genauso, wie bei Webkarten.
 */

/** Höchste Kachelstufe und zugleich das Raster von World Partition (U-4). */
export const GRID_STAGE = 16;
/** Kante einer Kachel der Stufe 16 in cm. Eine ganze Zahl, damit World Partition dasselbe Raster nutzen kann (U-4). */
export const DEFAULT_CELL_SIZE = 61150;
/** Weltbreite in cm: 65.536 Zellen, bei 1:1 sind das 40.075,264 km. */
export const DEFAULT_WORLD_WIDTH = DEFAULT_CELL_SIZE * 2 ** GRID_STAGE;
export const CM_PER_NAUTICAL_MILE = 185200;
/** Breite, bei der die quadratische Mercator-Karte endet. */
export const MAX_LATITUDE = 85.0511287798066;

/** Messbereiche in Seemeilen (R-2) mit ihrer festen Kachelstufe (R-3). */
export const CHART_RANGES_NM = [0.75, 1.5, 3, 6, 12, 24, 48] as const;

export interface GeoPosition {
  latitude: number;
  longitude: number;
}
export interface WorldPosition {
  /** Norden in cm ab dem Äquator, in Unreal X. */
  north: number;
  /** Osten in cm ab dem Nullmeridian, in Unreal Y. */
  east: number;
}
export interface TileAddress {
  stage: number;
  /** Spalte nach Osten ab 180° West. */
  column: number;
  /** Zeile nach Süden ab der Nordkante. */
  row: number;
}

const DEG = Math.PI / 180;

export function worldToGeo(p: WorldPosition, width = DEFAULT_WORLD_WIDTH): GeoPosition {
  return {
    longitude: (wrapEast(p.east, width) / width) * 360,
    latitude: (2 * Math.atan(Math.exp((2 * Math.PI * p.north) / width)) - Math.PI / 2) / DEG,
  };
}

export function geoToWorld(g: GeoPosition, width = DEFAULT_WORLD_WIDTH): WorldPosition {
  return {
    east: (g.longitude / 360) * width,
    north: (Math.log(Math.tan(Math.PI / 4 + (g.latitude * DEG) / 2)) * width) / (2 * Math.PI),
  };
}

/** Ost-Koordinate in [-W/2, W/2). */
export function wrapEast(east: number, width = DEFAULT_WORLD_WIDTH): number {
  return east - width * Math.floor(east / width + 0.5);
}

/** Kürzester Weg von einem Punkt zum anderen, in Ost-West-Richtung auch über die Naht (K-4). */
export function shortestOffset(from: WorldPosition, to: WorldPosition, width = DEFAULT_WORLD_WIDTH): WorldPosition {
  return { north: to.north - from.north, east: wrapEast(to.east - from.east, width) };
}

export function distance(from: WorldPosition, to: WorldPosition, width = DEFAULT_WORLD_WIDTH): number {
  const d = shortestOffset(from, to, width);
  return Math.hypot(d.north, d.east);
}

/** Peilung 0 bis 360, im Uhrzeigersinn ab Norden. */
export function bearing(from: WorldPosition, to: WorldPosition, width = DEFAULT_WORLD_WIDTH): number {
  const d = shortestOffset(from, to, width);
  const deg = Math.atan2(d.east, d.north) / DEG;
  return deg < 0 ? deg + 360 : deg;
}

/** Länge und Breite als Weltanteile, u in [0, 1], v auf den Rand begrenzt. */
export function geoToUnit(longitude: number, latitude: number): [number, number] {
  const lat = Math.max(-MAX_LATITUDE, Math.min(MAX_LATITUDE, latitude));
  const v = 0.5 - Math.log(Math.tan(Math.PI / 4 + (lat * DEG) / 2)) / (2 * Math.PI);
  return [longitude / 360 + 0.5, Math.max(0, Math.min(1, v))];
}

export function unitToGeo(u: number, v: number): GeoPosition {
  return { longitude: (u - 0.5) * 360, latitude: (2 * Math.atan(Math.exp(2 * Math.PI * (0.5 - v))) - Math.PI / 2) / DEG };
}

export function tileEdge(stage: number, width = DEFAULT_WORLD_WIDTH): number {
  return width / 2 ** stage;
}

/** Spalte in den gültigen Bereich, damit über die Naht hinweg geladen wird (D-11). */
export function wrapColumn(column: number, stage: number): number {
  const n = 2 ** stage;
  return ((column % n) + n) % n;
}

export function tileAt(p: WorldPosition, stage: number, width = DEFAULT_WORLD_WIDTH): TileAddress {
  const n = 2 ** stage;
  return {
    stage,
    column: wrapColumn(Math.floor((p.east / width + 0.5) * n), stage),
    row: Math.max(0, Math.min(n - 1, Math.floor((0.5 - p.north / width) * n))),
  };
}

/** Nordwest-Ecke einer Kachel. */
export function tileCorner(t: TileAddress, width = DEFAULT_WORLD_WIDTH): WorldPosition {
  const n = 2 ** t.stage;
  return { east: (t.column / n - 0.5) * width, north: (0.5 - t.row / n) * width };
}

/**
 * Stufe für einen Kreis mit diesem Radius: die feinste, deren Kachelkante mindestens zwei Drittel des Radius ist.
 * Der Kreis überdeckt dann höchstens 4 × 4 Kacheln (R-3).
 */
export function stageForRange(radius: number, width = DEFAULT_WORLD_WIDTH): number {
  if (!(radius > 0)) return GRID_STAGE;
  return Math.max(0, Math.min(GRID_STAGE, Math.floor(Math.log2((1.5 * width) / radius) + 1e-9)));
}

/** Kacheln, die ein Kreis schneidet, zeilenweise von Nordwest. Spalten sind umlaufend. */
export function tilesInCircle(center: WorldPosition, radius: number, stage: number, width = DEFAULT_WORLD_WIDTH): TileAddress[] {
  const edge = tileEdge(stage, width);
  const n = 2 ** stage;
  const x = (center.east / width + 0.5) * n;
  const y = (0.5 - center.north / width) * n;
  const r = radius / edge;
  const out: TileAddress[] = [];
  const firstColumn = Math.floor(x - r);
  const lastColumn = Math.min(Math.floor(x + r), firstColumn + n - 1);
  for (let row = Math.max(0, Math.floor(y - r)); row <= Math.min(n - 1, Math.floor(y + r)); row++) {
    for (let column = firstColumn; column <= lastColumn; column++) {
      const dx = Math.max(column - x, 0, x - column - 1);
      const dy = Math.max(row - y, 0, y - row - 1);
      if (dx * dx + dy * dy <= r * r) out.push({ stage, column: wrapColumn(column, stage), row });
    }
  }
  return out;
}

/** Grad und Minuten wie auf der Seekarte, z. B. 54°10.5' N (K-6). */
export function formatLatitude(latitude: number): string {
  return formatAngle(latitude, 2, latitude < 0 ? 'S' : 'N');
}
export function formatLongitude(longitude: number): string {
  return formatAngle(longitude, 3, longitude < 0 ? 'W' : 'E');
}
function formatAngle(value: number, digits: number, side: string): string {
  const tenths = Math.round(Math.abs(value) * 600);
  const minutes = (tenths % 600) / 10;
  return `${String(Math.floor(tenths / 600)).padStart(digits, '0')}°${minutes.toFixed(1).padStart(4, '0')}' ${side}`;
}
