/**
 * Zonen auf der Weltkarte: Gebiete, die einer Seite gehören, eigenes Wetter haben, etwas spawnen oder bebaut werden. Die App legt sie an, das Spiel liest sie über den
 * Baustein `ws_zones` und meldet, wenn das Schiff eine Zone betritt oder verlässt (für Spawns).
 *
 * Datei `Content/WorldMap/WorldZones.json`, Punkte als Länge und Breite in Grad. Eine Zone über die Naht bei 180°
 * zählt einfach weiter, z. B. von 175 bis 185.
 */
export const ZONES_FILE = 'WorldZones.json';
/** Ordner für Karte und Zonen, relativ zum Projektordner. */
export const WORLD_MAP_DIR = 'Content/WorldMap';

export type ZoneSide = 'enemy' | 'friendly' | 'neutral';
export const ZONE_SIDES: readonly ZoneSide[] = ['enemy', 'friendly', 'neutral'];

/** Wofür eine Zone da ist. Zonen verschiedener Arten stören sich nicht: Eine Wetterzone ändert nichts daran, wem das Gebiet gehört. */
export type ZoneKind = 'territory' | 'weather' | 'spawn' | 'build';
export const ZONE_KINDS: readonly ZoneKind[] = ['territory', 'weather', 'spawn', 'build'];

/** Wetterarten der lebendigen Welt (`EBcsLivingWeather`), ohne *Auto*. */
export const ZONE_WEATHERS = ['Clear', 'Fair', 'Cloudy', 'Overcast', 'Drizzle', 'Rain', 'Thunder', 'Storm', 'Fog', 'Snow', 'Dust'] as const;
export type ZoneWeather = (typeof ZONE_WEATHERS)[number];

/** Was eine Bauzone füllt. `Custom` bleibt leer, für eigene Gebäude über `FindBuildPlace`. */
export const ZONE_USES = ['Town', 'Harbour', 'Dock', 'Pier', 'Quay', 'Custom'] as const;
export type ZoneUse = (typeof ZONE_USES)[number];
/** Diese Bauzonen brauchen Ufer und freies Wasser bis ins offene Meer. */
export const HARBOUR_USES: readonly ZoneUse[] = ['Harbour', 'Dock', 'Pier'];
/** In diesen Bauzonen stehen Kräne, Hallen und Container zufällig. Eine andere Nummer (`arrangement`) ordnet sie neu an. */
export const ARRANGED_USES: readonly ZoneUse[] = ['Harbour', 'Dock'];
export const MAX_ARRANGEMENT = 999999;

/** Diese Bauzonen brauchen Ufer. Eine Kaimauer darf auch an einem Kanal oder See stehen. */
export const SHORE_USES: readonly ZoneUse[] = [...HARBOUR_USES, 'Quay'];

/** Übliche Inhalte einer Spawnzone. Jeder andere Name geht auch, der Spawner fragt mit `ZoneContent` danach. */
export const SPAWN_CONTENTS = ['ships', 'loot', 'rigs'] as const;
export const DEFAULT_BLEND_NM = 5;

export type LonLat = [number, number];
/** Erster Ring außen, weitere sind Löcher. Der letzte Punkt wiederholt den ersten nicht. */
export type ZonePolygon = LonLat[][];

export interface WorldZone {
  /** Eindeutig und fest, damit Blueprints darauf verweisen können. */
  id: string;
  name: string;
  side: ZoneSide;
  /** `sea:<id>` für ein Seegebiet aus der Liste, sonst selbst gezeichnet. */
  source?: string;
  /** Fehlt bei Gebieten einer Seite. */
  kind?: ZoneKind;
  /** Karten im Spiel zeigen die Zone nicht. */
  hidden?: boolean;
  /** Nur Wetterzonen. */
  weather?: ZoneWeather;
  /** Nur Wetterzonen: Breite des Übergangs am Rand in Seemeilen. */
  blend?: number;
  /** Nur Spawnzonen: was erscheint. */
  content?: string;
  /** Nur Spawnzonen: Schwierigkeit 1 bis 5. */
  level?: number;
  /** Nur Bauzonen. */
  use?: ZoneUse;
  /** Nur Hafenstadt und Dock: Nummer der Anordnung, 0 bis `MAX_ARRANGEMENT`. Fehlt sie, gilt 0. */
  arrangement?: number;
  polygons: ZonePolygon[];
}

export interface ZonesFile {
  format: 'bcs-zones';
  version: 1;
  zones: WorldZone[];
}

export const kindOf = (zone: WorldZone): ZoneKind => zone.kind ?? 'territory';

/**
 * Macht aus der Zone eine andere Art, mit üblichen Werten und ohne die der alten Art. Alles außer Gebieten ist zuerst
 * auf den Karten im Spiel versteckt.
 */
export function withKind(zone: WorldZone, kind: ZoneKind): WorldZone {
  const { id, name, side, source, polygons } = zone;
  const base = { id, name, side: kind === 'weather' || kind === 'build' ? ('neutral' as const) : side, ...(source ? { source } : {}) };
  if (kind === 'weather') return { ...base, kind, hidden: true, weather: 'Storm', blend: DEFAULT_BLEND_NM, polygons };
  if (kind === 'spawn') return { ...base, kind, hidden: true, content: 'ships', level: 2, polygons };
  if (kind === 'build') return { ...base, kind, hidden: true, use: 'Harbour', polygons };
  return { ...base, polygons };
}

/** Ändert, was in einer Bauzone entsteht. Die Nummer der Anordnung bleibt nur, wo es eine gibt. */
export function withUse(zone: WorldZone, use: ZoneUse): WorldZone {
  return withArrangement({ ...zone, use }, zone.arrangement ?? 0);
}

/** Setzt die Nummer der Anordnung. Bei 0 steht sie nicht in der Datei. */
export function withArrangement(zone: WorldZone, arrangement: number): WorldZone {
  const { arrangement: _, polygons, ...rest } = zone;
  const number = Math.min(Math.max(Math.trunc(arrangement) || 0, 0), MAX_ARRANGEMENT);
  return { ...rest, ...(number && ARRANGED_USES.includes(zone.use!) ? { arrangement: number } : {}), polygons };
}

/** Würfelt die Anordnung neu, nie dieselbe Nummer wie vorher. */
export function rollArrangement(zone: WorldZone, random: () => number = Math.random): WorldZone {
  const number = 1 + Math.floor(random() * (MAX_ARRANGEMENT - 1));
  return withArrangement(zone, number >= (zone.arrangement ?? MAX_ARRANGEMENT) ? number + 1 : number);
}

/** Ein Seegebiet aus Natural Earth, z. B. Nordsee. */
export interface SeaArea {
  id: string;
  name: string;
  nameDe: string;
  /** 0 = Ozean, größer = kleiner. */
  rank: number;
  polygons: ZonePolygon[];
}

export function emptyZones(): ZonesFile {
  return { format: 'bcs-zones', version: 1, zones: [] };
}

/** Liest und prüft eine Zonendatei. Wirft mit einem Satz, der sagt, was nicht stimmt. */
export function parseZones(text: string): ZonesFile {
  let data: unknown;
  try {
    data = JSON.parse(text.replace(/^\uFEFF/, ''));
  } catch (e) {
    throw new Error(`Die Zonendatei ist kein gültiges JSON: ${(e as Error).message}`);
  }
  const file = data as Partial<ZonesFile>;
  if (!file || file.format !== 'bcs-zones') throw new Error('Das ist keine Zonendatei (format "bcs-zones" fehlt).');
  if (file.version !== 1) throw new Error(`Die Zonendatei hat Version ${String(file.version)}, erwartet ist 1.`);
  if (!Array.isArray(file.zones)) throw new Error('In der Zonendatei fehlt die Liste "zones".');
  const ids = new Set<string>();
  for (const z of file.zones) {
    if (!z || typeof z.id !== 'string' || !z.id) throw new Error('Eine Zone hat keine id.');
    if (ids.has(z.id)) throw new Error(`Die Zone „${z.id}“ gibt es doppelt.`);
    ids.add(z.id);
    if (typeof z.name !== 'string') throw new Error(`Zone „${z.id}“ hat keinen Namen.`);
    if (!ZONE_SIDES.includes(z.side)) throw new Error(`Zone „${z.name}“: Seite „${String(z.side)}“ gibt es nicht (${ZONE_SIDES.join(', ')}).`);
    const wrong = (what: string, value: unknown, known: readonly string[]) => new Error(`Zone „${z.name}“: ${what} „${String(value)}“ gibt es nicht (${known.join(', ')}).`);
    if (z.kind !== undefined && !ZONE_KINDS.includes(z.kind)) throw wrong('Art', z.kind, ZONE_KINDS);
    if (z.kind === 'weather' && !ZONE_WEATHERS.includes(z.weather!)) throw wrong('Wetter', z.weather, ZONE_WEATHERS);
    if (z.kind === 'build' && !ZONE_USES.includes(z.use!)) throw wrong('Nutzung', z.use, ZONE_USES);
    if (z.kind === 'spawn' && (typeof z.content !== 'string' || !z.content)) throw new Error(`Spawnzone „${z.name}“ hat keinen Inhalt (z. B. ${SPAWN_CONTENTS.join(', ')}).`);
    if (z.level !== undefined && !(Number.isInteger(z.level) && z.level >= 1 && z.level <= 5)) throw new Error(`Zone „${z.name}“: Schwierigkeit geht von 1 bis 5, nicht ${String(z.level)}.`);
    if (z.arrangement !== undefined && !(Number.isInteger(z.arrangement) && z.arrangement >= 0 && z.arrangement <= MAX_ARRANGEMENT)) throw new Error(`Zone „${z.name}“: Die Anordnung geht von 0 bis ${MAX_ARRANGEMENT}, nicht ${String(z.arrangement)}.`);
    if (z.blend !== undefined && !(Number.isFinite(z.blend) && z.blend >= 0)) throw new Error(`Zone „${z.name}“: Der Übergang muss 0 oder mehr Seemeilen breit sein.`);
    const ok = Array.isArray(z.polygons) && z.polygons.length > 0 && z.polygons.every((p) => Array.isArray(p) && p.length > 0
      && p.every((r) => Array.isArray(r) && r.length >= 3 && r.every((c) => Array.isArray(c) && c.length === 2 && c.every(Number.isFinite) && Math.abs(c[1]) <= 90)));
    if (!ok) throw new Error(`Zone „${z.name}“ hat keine gültige Fläche (mindestens drei Punkte je Ring).`);
  }
  return file as ZonesFile;
}

/** Eine Zeile je Zone, damit Änderungen in Git lesbar bleiben. */
export function serializeZones(file: ZonesFile): string {
  const zones = file.zones.map((z) => `    ${JSON.stringify(z)}`).join(',\n');
  return `{\n  "format": "bcs-zones",\n  "version": 1,\n  "zones": [${zones ? `\n${zones}\n  ` : ''}]\n}\n`;
}

/** Neue id aus dem Namen, ohne Umlaute und Leerzeichen. */
export function zoneId(name: string, taken: Iterable<string>): string {
  const map: Record<string, string> = { ä: 'ae', ö: 'oe', ü: 'ue', ß: 'ss' };
  const base = name.toLowerCase().replace(/[äöüß]/g, (c) => map[c]!).normalize('NFKD').replace(/[^a-z0-9]+/g, '-').replace(/^-|-$/g, '') || 'zone';
  const used = new Set(taken);
  let id = base;
  for (let i = 2; used.has(id); i++) id = `${base}-${i}`;
  return id;
}

/** Liegt der Punkt in der Fläche? Prüft auch die um 360° versetzten Bilder, damit die Naht nicht stört. */
export function zoneContains(polygons: ZonePolygon[], longitude: number, latitude: number): boolean {
  for (const polygon of polygons) {
    for (const lon of [longitude, longitude + 360, longitude - 360]) {
      let inside = false;
      for (const ring of polygon) {
        for (let i = 0, j = ring.length - 1; i < ring.length; j = i++) {
          const [ax, ay] = ring[i]!;
          const [bx, by] = ring[j]!;
          if (ay > latitude !== by > latitude && lon < ((bx - ax) * (latitude - ay)) / (by - ay) + ax) inside = !inside;
        }
      }
      if (inside) return true;
    }
  }
  return false;
}

/** Zonen an einem Punkt, die kleinste zuerst: Eine eigene Zone in der Nordsee schlägt die Nordsee. */
export function zonesAt(zones: WorldZone[], longitude: number, latitude: number): WorldZone[] {
  return zones.filter((z) => zoneContains(z.polygons, longitude, latitude)).sort((a, b) => zoneArea(a.polygons) - zoneArea(b.polygons));
}

/** Fläche in Quadratgrad, nur zum Vergleichen. */
export function zoneArea(polygons: ZonePolygon[]): number {
  let sum = 0;
  for (const polygon of polygons) {
    polygon.forEach((ring, k) => {
      let a = 0;
      for (let i = 0, j = ring.length - 1; i < ring.length; j = i++) a += ring[j]![0] * ring[i]![1] - ring[i]![0] * ring[j]![1];
      sum += (k === 0 ? 1 : -1) * Math.abs(a / 2);
    });
  }
  return sum;
}
