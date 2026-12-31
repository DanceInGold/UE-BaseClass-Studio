/**
 * Bauwerke zeigen: einen Hafen so, wie das Spiel ihn aufstellt (TownPlanner.h), Hochhäuser gestapelt, alles andere daneben. Dieselbe
 * Anordnung wie layout_structures in Blender (layout.py), kit-app/test vergleicht beide.
 */
import { has, hash01, pickModule, type KitRules, type Part, type Piece } from './layout.js';
import { RULES, slotOf } from './rules.js';

const HARBOUR = ['Quay', 'Pier', 'CraneBig', 'CraneSmall', 'Containers', 'Warehouse', 'Tank', 'Silo', 'Lamp', 'HarbourExtra'];
/** Was es im Spiel noch nicht gibt, beliebig viele Module. */
export const EXTRA = 'HarbourExtra';
const TOWERS = ['TowerGlass', 'TowerOffice', 'TowerFlats'];
const BOATS = ['FishingBoat', 'Yacht', 'Junk', 'Buoy'];
const LANDMARKS = RULES.slots.filter((slot) => slot.id.startsWith('Landmark')).map((slot) => slot.id);

export const hasHarbour = (kit: KitRules) => HARBOUR.some((slot) => has(kit, slot));
export const hasTower = (kit: KitRules) => TOWERS.some((slot) => has(kit, slot));
/** Alles, was am Wasser steht oder schwimmt. */
export const isWet = (kit: KitRules) => hasHarbour(kit) || BOATS.some((slot) => has(kit, slot));

/** `wide`: Stücke Kai, `floors`: Abschnitte je Hochhaus. */
export function layoutStructures(kit: KitRules, wide: number, floors: number, seed: number): Piece[] {
  const out: Piece[] = [];
  let side = 0;
  const put = (slot: string, x: number, y: number, z: number, turn = 0, pick = hash01(out.length, seed, 23)) => {
    if (has(kit, slot)) out.push({ slot, x, y, z, turn, pick });
  };
  if (hasHarbour(kit)) {
    // Ohne Kai gibt es nichts, worauf etwas stehen könnte
    const top = has(kit, 'Quay') ? 320 : 0;
    // Neues wechselt sich mit den Hallen ab, damit jedes zu sehen ist. Das Spiel verteilt es selbst
    const extras = kit.modules.filter((module) => slotOf(module) === EXTRA).length;
    const usual = has(kit, 'Warehouse') || has(kit, 'Silo') ? 1 : 0;
    for (let index = 0; index < wide; index++) {
      const y = index * 1200;
      for (let back = 0; back < 4; back++) put('Quay', -2600 * back, y, top);
      if (index % 6 === Math.min(2, wide - 1)) put('CraneBig', 0, y, top);
      else if (index % 6 === 5 || index === 0) put('CraneSmall', -60, y, top);
      if (index % 2 === 0) put('Lamp', -140, y + 560, top, 2);
      if (index % 5 !== 4) put('Containers', -2350, y, top);
      const next = extras ? (Math.floor(index / 4) + seed) % (extras + usual) : 0;
      if ((index % 4 === 1 || wide < 2) && next < extras) put(EXTRA, -4600, y + 300, top, 0, (next + 0.5) / extras);
      else if (index % 4 === 1 || wide < 2) put((index % 8 === 5 && has(kit, 'Silo')) || !has(kit, 'Warehouse') ? 'Silo' : 'Warehouse', -4600, y + 300, top);
      if (index % 4 === Math.min(3, wide - 1)) put('Tank', -7600, y, top);
    }
    for (let index = 0; index < 3; index++) put('Pier', index * 600, (wide - 1) * 1200, top);
    side = wide * 1200 + 2000;
  }
  for (const slot of LANDMARKS) {
    if (!has(kit, slot)) continue;
    put(slot, 900, side, 0);
    side += 3500;
  }
  for (const slot of TOWERS) {
    if (!has(kit, slot) && !has(kit, `${slot}Top`)) continue;
    for (let index = 0; index < (has(kit, slot) ? floors : 0); index++) put(slot, 0, side, index * 1400);
    put(`${slot}Top`, 0, side, has(kit, slot) ? floors * 1400 : 0);
    side += 4000;
  }
  for (const slot of BOATS) {
    if (!has(kit, slot)) continue;
    put(slot, 0, side, 0);
    side += 900;
  }
  return out;
}

export const buildStructures = (kit: KitRules, wide: number, floors: number, seed: number): Part[] =>
  layoutStructures(kit, wide, floors, seed).flatMap(({ slot, x, y, z, turn, pick }) => {
    const module = pickModule(kit, slot, pick);
    return module ? [{ module, x, y, z, yaw: turn * 90 }] : [];
  });
