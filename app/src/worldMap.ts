import {
  COVER_SOURCE,
  distance,
  geoToUnit,
  geoToWorld,
  kindOf,
  type LandMap,
  type LandTile,
  type MapEntry,
  isRandomZone,
  RANDOM_COVER_SOURCE,
  unitToGeo,
  zoneArea,
  zoneContains,
  type LonLat,
  type SeaArea,
  type WorldZone,
  type ZoneKind,
  type ZonePolygon,
  type ZoneSide,
  type ZoneUse,
  type ZoneWeather,
} from '@bcs/core';

/**
 * Rechnung der Weltkarte ohne Oberfläche: Ausschnitt, Treffer, Zonen ändern. Alles in Weltanteilen (u nach Osten,
 * v nach Süden, je 0 bis 1). u darf über 1 hinausgehen, weil sich die Welt nach Osten und Westen wiederholt.
 */
export interface MapView {
  /** Mitte des Ausschnitts. */
  u: number;
  v: number;
  /** Breite der ganzen Welt in Pixeln. */
  world: number;
}

export interface Size {
  width: number;
  height: number;
}

export const MAX_WORLD_PIXELS = 2 ** 25;

export const SIDE_LABEL: Record<ZoneSide, string> = { friendly: 'Freundlich', neutral: 'Neutral', enemy: 'Feindlich' };
export const KIND_LABEL: Record<ZoneKind, string> = { territory: 'Gebiet', weather: 'Wetter', spawn: 'Spawnen', build: 'Bauen' };
export const WEATHER_LABEL: Record<ZoneWeather, string> = {
  Clear: 'Klar', Fair: 'Heiter', Cloudy: 'Wolkig', Overcast: 'Bedeckt', Drizzle: 'Niesel', Rain: 'Regen', Thunder: 'Gewitter', Storm: 'Sturm', Fog: 'Nebel', Snow: 'Schnee', Dust: 'Staub',
};
export const USE_LABEL: Record<ZoneUse, string> = { Town: 'Ort', Harbour: 'Hafenstadt', Dock: 'Dock mit Kran', Pier: 'Mole', Quay: 'Kaimauer', Custom: 'Eigene Gebäude' };
export const CONTENT_LABEL: Record<string, string> = { ships: 'Schiffe', loot: 'Beute', rigs: 'Ölbohrinseln' };

/** Kurz, was die Zone tut, für die Liste. */
export function zoneSummary(zone: WorldZone): string {
  const kind = kindOf(zone);
  if (kind === 'weather') return WEATHER_LABEL[zone.weather!];
  if (kind === 'build') return USE_LABEL[zone.use!];
  if (kind === 'spawn') return `${CONTENT_LABEL[zone.content!] ?? zone.content} · ${zone.level ?? '–'}`;
  return SIDE_LABEL[zone.side];
}

/** Reihenfolge der Knöpfe. */
export const SIDES: ZoneSide[] = ['friendly', 'neutral', 'enemy'];

/** Kleinste Vergrößerung: Die Welt füllt die Fläche, damit nie ein leerer Rand zu sehen ist. */
export const minWorld = (size: Size): number => Math.max(size.width, size.height, 256);

export function clampView(view: MapView, size: Size): MapView {
  const world = Math.max(minWorld(size), Math.min(MAX_WORLD_PIXELS, view.world));
  const half = size.height / 2 / world;
  return { world, u: view.u - Math.floor(view.u), v: Math.max(half, Math.min(1 - half, view.v)) };
}

export const toScreen = (view: MapView, size: Size, u: number, v: number): [number, number] => [(u - view.u) * view.world + size.width / 2, (v - view.v) * view.world + size.height / 2];

export const toUnit = (view: MapView, size: Size, x: number, y: number): [number, number] => [(x - size.width / 2) / view.world + view.u, (y - size.height / 2) / view.world + view.v];

/** Vergrößern um den Punkt unter dem Mauszeiger, der dabei stehen bleibt. */
export function zoomAt(view: MapView, size: Size, x: number, y: number, factor: number): MapView {
  const [u, v] = toUnit(view, size, x, y);
  const world = Math.max(minWorld(size), Math.min(MAX_WORLD_PIXELS, view.world * factor));
  return clampView({ world, u: u - (x - size.width / 2) / world, v: v - (y - size.height / 2) / world }, size);
}

/** Kacheln im Ausschnitt. `column` läuft über den Rand der Welt hinaus, `wrapped` ist die Spalte im Paket. */
export function tilesInView(view: MapView, size: Size, maxStage: number): { stage: number; column: number; wrapped: number; row: number }[] {
  const stage = Math.max(0, Math.min(maxStage, Math.ceil(Math.log2(view.world / 512))));
  const n = 2 ** stage;
  const [u0, v0] = toUnit(view, size, 0, 0);
  const [u1, v1] = toUnit(view, size, size.width, size.height);
  const out = [];
  for (let row = Math.max(0, Math.floor(v0 * n)); row <= Math.min(n - 1, Math.floor(v1 * n)); row++) {
    for (let column = Math.floor(u0 * n); column <= Math.floor(u1 * n); column++) out.push({ stage, column, wrapped: ((column % n) + n) % n, row });
  }
  return out;
}

/** Was für eine Kachel zu zeichnen ist: ganz Land, ganz Wasser oder der Inhalt von `entry`, der auch gröber sein kann. */
export type TileToDraw = { land: boolean } | { entry: MapEntry; tile: LandTile };

/**
 * Sucht den Inhalt einer Kachel. Lädt die genaue Karte ihn noch, gilt so lange eine gröbere Kachel, die schon da ist,
 * oder die Grundkarte.
 */
export function tileToDraw(map: LandMap & { peek?: (entry: MapEntry) => LandTile | null | undefined }, base: LandMap, stage: number, column: number, row: number): TileToDraw {
  const found = map.lookup(stage, column, row);
  if (!found.entry) return { land: found.land };
  const tile = map.tile(found.entry);
  if (tile) return { entry: found.entry, tile };
  for (let s = found.entry.stage - 1; s >= 0 && map.peek; s--) {
    const coarse = map.lookup(s, column >> (stage - s), row >> (stage - s)).entry;
    const ready = coarse && map.peek(coarse);
    if (ready) return { entry: coarse, tile: ready };
  }
  const rough = base.lookup(stage, column, row);
  const known = rough.entry && base.tile(rough.entry);
  return known ? { entry: rough.entry!, tile: known } : { land: rough.land };
}

/** Um wie viele ganze Welten eine Fläche versetzt im Ausschnitt liegt, z. B. `[0, 1]` an der Naht bei 180°. */
export function copiesInView(view: MapView, size: Size, west: number, east: number): number[] {
  const left = toUnit(view, size, 0, 0)[0];
  const right = toUnit(view, size, size.width, 0)[0];
  const out = [];
  for (let k = Math.ceil(left - east); k <= Math.floor(right - west); k++) out.push(k);
  return out;
}

export interface UnitBounds {
  west: number;
  east: number;
  north: number;
  south: number;
}

export function unitBounds(polygons: ZonePolygon[]): UnitBounds {
  const b = { west: Infinity, east: -Infinity, north: Infinity, south: -Infinity };
  for (const [ring] of polygons) {
    for (const [lon, lat] of ring!) {
      const [u, v] = geoToUnit(lon, lat);
      b.west = Math.min(b.west, u);
      b.east = Math.max(b.east, u);
      b.north = Math.min(b.north, v);
      b.south = Math.max(b.south, v);
    }
  }
  return b;
}

/** Ausschnitt, in dem die Fläche mit etwas Rand ganz zu sehen ist. */
export function fitView(bounds: UnitBounds, size: Size): MapView {
  const w = Math.max(1e-6, bounds.east - bounds.west);
  const h = Math.max(1e-6, bounds.south - bounds.north);
  const world = Math.min((size.width * 0.7) / w, (size.height * 0.7) / h, 2 ** 22);
  return clampView({ u: (bounds.west + bounds.east) / 2, v: (bounds.north + bounds.south) / 2, world }, size);
}

export const zoneSourceOf = (area: SeaArea): string => `sea:${area.id}`;

/** Gebiete an einer Stelle, das kleinste zuerst. */
export function areasAt<T extends { polygons: ZonePolygon[] }>(areas: T[], [lon, lat]: LonLat): T[] {
  return areas.filter((a) => zoneContains(a.polygons, lon, lat)).sort((a, b) => zoneArea(a.polygons) - zoneArea(b.polygons));
}

/**
 * Gezeichnete Punkte: Jeder schließt auf dem kürzeren Weg an den vorigen an, damit eine Zone über 180° nicht einmal um
 * die Welt läuft. Der erste liegt zwischen -180 und 180.
 */
export function appendPoint(points: LonLat[], u: number, v: number): LonLat[] {
  const { longitude, latitude } = unitToGeo(u, v);
  const last = points.at(-1)?.[0] ?? 0;
  const lon = longitude - 360 * Math.round((longitude - last) / 360);
  return [...points, [round(lon), round(latitude)]];
}

/** Fünf Stellen sind etwa ein Meter. */
export const round = (x: number): number => Math.round(x * 1e5) / 1e5;

/** Echte Entfernung in Seemeilen, für die Anzeige beim Zeichnen. */
export function nauticalMiles([lonA, latA]: LonLat, [lonB, latB]: LonLat): number {
  // Auf der Mercator-Karte wachsen Strecken mit 1/cos(Breite). Für kurze Seiten reicht die mittlere Breite.
  const map = distance(geoToWorld({ longitude: lonA, latitude: latA }, 360 * 60), geoToWorld({ longitude: lonB, latitude: latB }, 360 * 60), 360 * 60);
  return map * Math.cos((((latA + latB) / 2) * Math.PI) / 180);
}

/** Zwei Seiten einer Zone kreuzen sich: Dann ist nicht klar, was innen liegt. */
export function crossesItself(ring: LonLat[]): boolean {
  const cross = (a: LonLat, b: LonLat, c: LonLat) => (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
  for (let i = 0; i < ring.length; i++) {
    const a = ring[i]!;
    const b = ring[(i + 1) % ring.length]!;
    for (let j = i + 2; j < ring.length; j++) {
      if (i === 0 && j === ring.length - 1) continue;
      const c = ring[j]!;
      const d = ring[(j + 1) % ring.length]!;
      if (cross(a, b, c) * cross(a, b, d) < 0 && cross(c, d, a) * cross(c, d, b) < 0) return true;
    }
  }
  return false;
}

/** Punkte einer eigenen oder zufälligen Zone lassen sich ziehen, die eines Seegebiets nicht. */
export const isEditable = (zone: WorldZone): boolean => !zone.source?.startsWith('sea:') && zone.polygons.length === 1 && zone.polygons[0]!.length === 1;

/** Eine zufällige Zone, die jemand ändert, gehört ab dann ihm: Neues Verteilen ersetzt sie nicht mehr. */
export function keepZone(zone: WorldZone): WorldZone {
  if (!isRandomZone(zone)) return zone;
  if (zone.source === RANDOM_COVER_SOURCE) return { ...zone, source: COVER_SOURCE };
  const { source: _, ...own } = zone;
  return own;
}

export function withRing(zone: WorldZone, ring: LonLat[]): WorldZone {
  return { ...keepZone(zone), polygons: [[ring]] };
}

/** Größe der Zufallszonen: Radius als Anteil der kürzeren Seite des Ausschnitts. */
export const RANDOM_SIZES = {
  small: { label: 'Klein', radius: [0.02, 0.04] },
  medium: { label: 'Mittel', radius: [0.04, 0.08] },
  large: { label: 'Groß', radius: [0.08, 0.14] },
} as const satisfies Record<string, { label: string; radius: readonly [number, number] }>;
export type RandomSize = keyof typeof RANDOM_SIZES;

/** Einzelne Zonen im Ausschnitt oder alles Wasser der Welt lückenlos. */
export const RANDOM_MODES = { free: 'Einzelne Zonen', cover: 'Ganze Karte' } as const;
export type RandomMode = keyof typeof RANDOM_MODES;

/** Der sichtbare Teil der Karte. */
export function regionInView(view: MapView, size: Size): UnitBounds {
  const [west, north] = toUnit(view, size, 0, 0);
  const [east, south] = toUnit(view, size, size.width, size.height);
  return { west, east: Math.min(east, west + 1), north, south };
}
