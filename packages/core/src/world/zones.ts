/**
 * Zonen auf der Weltkarte: Gebiete, die einer Seite gehören. Die App legt sie an, das Spiel liest sie über den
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
  polygons: ZonePolygon[];
}

export interface ZonesFile {
  format: 'bcs-zones';
  version: 1;
  zones: WorldZone[];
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
