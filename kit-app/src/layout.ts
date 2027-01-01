/**
 * Wo jedes Teil eines Hauses hinkommt. Dieselben Regeln wie im Spiel (HouseLayout.h) und in Blender (layout.py),
 * scripts/test/building-kit.test.mjs vergleicht alle drei. Längen in cm, Achsen wie in Unreal.
 */
import { RULES, SLOT, slotOf, type KitType } from './rules.js';

const MASK = (1n << 64n) - 1n;
function bits(v: bigint): bigint {
  v ^= v >> 30n;
  v = (v * 0xbf58476d1ce4e5b9n) & MASK;
  v ^= v >> 27n;
  v = (v * 0x94d049bb133111ebn) & MASK;
  return v ^ (v >> 31n);
}

/** Zufallszahl von 0 bis 1, die zu einer Zelle gehört (BcsLiving::Hash01). */
export function hash01(x: number, y: number, seed: number): number {
  const inner = bits(((BigInt(y) & MASK) + BigInt(seed) * 0x632be59bd9b4e019n) & MASK);
  return Number(bits(((BigInt(x) & MASK) * 0x9e3779b97f4a7c15n + inner) & MASK) >> 11n) / 9007199254740992;
}

export type Range = [number, number];
/** Was layout.py `Kit` nennt: Einstellungen und Namen der Module. */
export interface KitRules {
  type: KitType;
  width: number;
  height: number;
  flat: boolean;
  share: number;
  wide: Range;
  deep: Range;
  floors: Range;
  regions: string[];
  kinds: string[];
  modules: string[];
  /** Dachüberstand an freien Seiten, 1: wie gebaut. */
  verge: number;
  /** Versatz in der geschlossenen Reihe: So viele cm steht jedes Haus weiter vorn als das links daneben. */
  step: number;
  /** Danach fängt der Versatz von vorn an. */
  step_houses: number;
}
export interface House {
  width: number;
  height: number;
  flat: boolean;
  wide: number;
  deep: number;
  floors: number;
  shop: boolean;
  seed: number;
  /** Kein Nachbar bei +Y und bei −Y: Dort darf das Dach über die Wand ragen. Fehlt: frei. */
  freeRight?: boolean;
  freeLeft?: boolean;
  /** Der Nachbar dort hat ein niedrigeres Dach: Der Überstand passt darüber. */
  lowRight?: boolean;
  lowLeft?: boolean;
}
export interface Piece {
  slot: string;
  x: number;
  y: number;
  z: number;
  /** Vierteldrehungen. */
  turn: number;
  pick: number;
  /** Giebel am Nachbarhaus: Das Dach endet vor dem nächsten. */
  tight?: boolean;
}
export interface Part {
  module: string;
  x: number;
  y: number;
  z: number;
  /** Grad um die Hochachse. */
  yaw: number;
  /** Gestreckt an der Wand entlang und in die Tiefe, bei Kaimauern und beim Dachüberstand. */
  along?: number;
  depth?: number;
}

const of = (kit: KitRules, slot: string) => kit.modules.filter((module) => slotOf(module) === slot).sort((a, b) => (a < b ? -1 : a > b ? 1 : 0));
export const has = (kit: KitRules, slot: string) => kit.modules.some((module) => slotOf(module) === slot);

export function canBuild(kit: KitRules, deep: number): boolean {
  if (!has(kit, 'Wall') || !has(kit, 'Window') || !has(kit, 'Door')) return false;
  return kit.flat ? has(kit, 'Flat') : deep >= 2 && deep <= 4 && has(kit, `Roof${deep}`) && has(kit, `RoofEnd${deep}`);
}

export function depths(kit: KitRules): number[] {
  const found: number[] = [];
  for (let deep = kit.deep[0]; deep <= Math.max(kit.deep[0], kit.deep[1]); deep++) if (canBuild(kit, deep)) found.push(deep);
  return found;
}

const between = (low: number, high: number, random: number) => low + Math.min(Math.trunc(random * (high - low + 1)), Math.max(high - low, 0));
const clamp = (value: number, low: number, high: number) => Math.min(Math.max(value, low), high);

export function sizeHouse(kit: KitRules, randomWide: number, randomDeep: number, floors: number, shop: boolean, seed: number): House {
  const known = depths(kit);
  return {
    width: kit.width, height: kit.height, flat: kit.flat,
    wide: between(kit.wide[0], Math.max(...kit.wide), randomWide),
    deep: known.length ? known[between(0, known.length - 1, randomDeep)]! : 0,
    floors: clamp(floors, kit.floors[0], Math.max(...kit.floors)),
    shop, seed,
  };
}

const CHOSEN = new Set(RULES.kinds.filter((kind) => kind.chosen).map((kind) => kind.id));

/** Der Bausatz für ein Haus in dieser Region, -1: die eingebauten Teile. */
export function pickKit(kits: KitRules[], region: string, kind: string, random: number): number {
  const weight = (kit: KitRules) => {
    const fits = (!kit.regions.length || kit.regions.includes(region)) && (kit.kinds.length ? kit.kinds.includes(kind) : !CHOSEN.has(kind)) && depths(kit).length > 0;
    return fits ? clamp(kit.share, 0, 1) : 0;
  };
  let left = random * Math.max(kits.reduce((sum, kit) => sum + weight(kit), 0), 1);
  for (const [index, kit] of kits.entries()) {
    const here = weight(kit);
    if (here > 0 && left < here) return index;
    left -= here;
  }
  return -1;
}

const COS = [1, 0, -1, 0];
const SIN = [0, 1, 0, -1];

/** Der Platz in diesem Geschoss. Ein Haus mit nur einem Stockwerk hat ein Erdgeschoss und kein oberstes. */
function floorSlot(slot: string, floor: number, floors: number): string {
  if (!['Wall', 'Window', 'WindowB', 'Corner'].includes(slot) || (floor > 0 && floor < floors - 1)) return slot;
  return (floor === 0 ? 'Ground' : 'Top') + slot;
}

export function layoutHouse(house: House): Piece[] {
  const out: Piece[] = [];
  const [w, d] = [house.wide * house.width, house.deep * house.width];
  const put = (slot: string, x: number, y: number, z: number, turn: number) => out.push({ slot, x, y, z, turn, pick: hash01(out.length, house.seed, 23) });
  for (let floor = 0; floor < house.floors; floor++) {
    const z = floor * house.height;
    for (let side = 0; side < 4; side++) {
      const across = side % 2 === 1;
      const count = across ? house.deep : house.wide;
      const away = (across ? w : d) * 0.5;
      for (let index = 0; index < count; index++) {
        const along = (index - (count - 1) * 0.5) * house.width;
        const x = COS[side]! * away - SIN[side]! * along;
        const y = SIN[side]! * away + COS[side]! * along;
        let slot: string;
        if (floor === 0 && side === 0) slot = index === Math.floor(house.wide / 2) ? 'Door' : house.shop ? 'Shop' : 'GroundWindow';
        else {
          const r = hash01(index * 5 + side, floor + house.seed, 5);
          slot = across ? (r < 0.45 ? 'Wall' : 'Window') : r < 0.28 ? 'WindowB' : 'Window';
          slot = floorSlot(slot, floor, house.floors);
        }
        put(slot, x, y, z, side);
        if (floor === 0) put('Foot', x, y, 0, side);
        if (house.flat && floor === house.floors - 1) put('Edge', x, y, z + house.height, side);
      }
      put(floorSlot('Corner', floor, house.floors), (side === 0 || side === 3 ? 0.5 : -0.5) * d, (side < 2 ? 0.5 : -0.5) * w, z, side);
    }
  }
  const top = house.floors * house.height;
  if (house.flat) {
    for (let i = 0; i < house.wide; i++) for (let j = 0; j < house.deep; j++) put('Flat', (j - (house.deep - 1) * 0.5) * house.width, (i - (house.wide - 1) * 0.5) * house.width, top, 0);
    return out;
  }
  const size = clamp(house.deep, 2, 4);
  for (let i = 0; i < house.wide; i++) put(`Roof${size}`, 0, (i - (house.wide - 1) * 0.5) * house.width, top, 0);
  // Beide Giebel eines Hauses sind gleich: Eine freie Seite genügt, damit das Dach über beide Wände ragt
  const [right, left] = [house.freeRight !== false, house.freeLeft !== false];
  const end = `${right || left ? 'RoofEndOpen' : 'RoofEnd'}${size}`;
  put(end, 0, w * 0.5, top, 0);
  out.at(-1)!.tight = (right || left) && !right && !house.lowRight;
  put(end, 0, -w * 0.5, top, 2);
  out.at(-1)!.tight = (right || left) && !left && !house.lowLeft;
  return out;
}

export function layoutTop(house: House): Piece | null {
  if (hash01(1, house.seed, 29) >= 0.7) return null;
  const room = Math.max(house.wide * house.width - 260, 0);
  return { slot: 'Top', x: 40, y: (hash01(2, house.seed, 29) - 0.5) * room, z: house.floors * house.height, turn: 0, pick: hash01(3, house.seed, 29) };
}

export function pickModule(kit: KitRules, slot: string, pick: number): string | null {
  let names = of(kit, slot);
  for (const other of SLOT.get(slot)?.stand_in ?? []) {
    if (names.length) break;
    names = of(kit, other);
  }
  return names.length ? names[Math.min(Math.trunc(pick * names.length), names.length - 1)]! : null;
}

/** Geht das Dach über das des Nachbarn hinweg? `ahead`: So viele cm steht dessen Mitte weiter vorn. Wie OpenGables in TownPlanner.h. */
export function isAbove(house: House, other: House, ahead: number): boolean {
  const roof = (one: House, x: number, steep: number) => one.floors * one.height + one.deep * one.width * 0.37 * steep * (1 - Math.abs(x) / (one.deep * one.width * 0.5));
  return [-4, -3, -2, -1, 0, 1, 2, 3, 4].every((look) => {
    const x = look * house.deep * house.width * 0.125;
    if (Math.abs(x - ahead) > other.deep * other.width * 0.5) return true;
    // Manche Dächer sind steiler, und ein Treppengiebel steht 85 cm darüber
    return [1, 1.55].every((steep) => roof(house, x, steep) - roof(other, x - ahead, steep) > 120);
  });
}

/** Was vom Überstand am Nachbarhaus bleibt. In der Reihe sind 30 cm Platz, so treffen sich zwei Dächer gerade eben. */
const TIGHT_VERGE = 0.2;

/** Der Überstand ist einstellbar, die Wand darunter bleibt, wo sie ist. */
export const stretchOf = (kit: KitRules, slot: string, tight = false) => (slot.startsWith('RoofEndOpen') && has(kit, slot) ? (tight ? TIGHT_VERGE : clamp(kit.verge, 0.25, 4)) : 1);

/** Häuser einer geschlossenen Reihe stehen wie Treppenstufen: jedes weiter vorn als das davor, nie vor und zurück. */
export class RowSteps {
  private count = 0;
  private shift = 0;
  /** So viele cm rückt das nächste Haus nach vorn. `joined`: Es steht Wand an Wand mit dem davor. */
  next(step: number, houses: number, joined: boolean): number {
    const stairs = clamp(houses, 2, 40);
    if (!joined || !this.count || this.count >= stairs) {
      this.count = 0;
      this.shift = -step * (stairs - 1) * 0.5;
    } else this.shift += step;
    this.count++;
    return (this.shift = clamp(this.shift, -600, 600));
  }
}

/** Alle Teile eines Hauses mit dem Namen ihres Moduls. */
export function buildHouse(kit: KitRules, house: House): Part[] {
  const pieces = layoutHouse(house);
  const top = layoutTop(house);
  if (top) pieces.push(top);
  return pieces.flatMap(({ slot, x, y, z, turn, pick, tight }) => {
    const module = pickModule(kit, slot, pick);
    const along = stretchOf(kit, slot, tight);
    return module ? [{ module, x, y, z, yaw: turn * 90, ...(along !== 1 && { along }) }] : [];
  });
}

/** Was für ein vollständiges Haus oder eine Kaimauer fehlt, in Worten. */
export function findMissing(kit: KitRules): string[] {
  const missing = RULES.slots.filter((slot) => slot.needed && (slot.type ?? 'house') === kit.type && !has(kit, slot.id)).map((slot) => slot.label);
  if (kit.type === 'structure') return kit.modules.some((module) => SLOT.get(slotOf(module))?.type === 'structure') ? [] : ['ein Bauwerk'];
  if (kit.type === 'quay') return missing;
  if (kit.flat) return has(kit, 'Flat') ? missing : [...missing, SLOT.get('Flat')!.label];
  if (!missing.length && !depths(kit).length) missing.push('Dach und Giebel für dieselbe Tiefe');
  return missing;
}
