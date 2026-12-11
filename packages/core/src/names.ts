import type { BaseType } from './types.js';

export interface BaseInfo {
  label: string;
  cppClass: string;
  include: string;
  prefix: 'A' | 'U';
  hasTransform: boolean;
}

export const BASE_INFO: Record<BaseType, BaseInfo> = {
  Actor: { label: 'Actor', cppClass: 'AActor', include: 'GameFramework/Actor.h', prefix: 'A', hasTransform: true },
  ActorComponent: { label: 'Actor Component', cppClass: 'UActorComponent', include: 'Components/ActorComponent.h', prefix: 'U', hasTransform: false },
  SceneComponent: { label: 'Scene Component', cppClass: 'USceneComponent', include: 'Components/SceneComponent.h', prefix: 'U', hasTransform: true },
  UserWidget: { label: 'User Widget', cppClass: 'UUserWidget', include: 'Blueprint/UserWidget.h', prefix: 'U', hasTransform: false },
  Pawn: { label: 'Pawn', cppClass: 'APawn', include: 'GameFramework/Pawn.h', prefix: 'A', hasTransform: true },
  Character: { label: 'Character', cppClass: 'ACharacter', include: 'GameFramework/Character.h', prefix: 'A', hasTransform: true },
};

export interface ClassNames {
  /** Name ohne Präfix, wie eingegeben: ShipDetectionComponent */
  name: string;
  /** Eigene Klasse des Nutzers: UShipDetectionComponent */
  user: string;
  /** Generierte Base: UShipDetectionComponentBase */
  base: string;
  /** Dateiname der Base ohne Endung: ShipDetectionComponentBase */
  baseFile: string;
  /** Kurzname ohne typische Endung, für Struct, Event und Enum: ShipDetection */
  short: string;
}

export function shortName(name: string): string {
  return name.replace(/(Component|Widget|Actor|Content|Character|Pawn)$/, '') || name;
}

export function classNames(name: string, baseType: BaseType): ClassNames {
  const p = BASE_INFO[baseType].prefix;
  return { name, user: p + name, base: `${p}${name}Base`, baseFile: `${name}Base`, short: shortName(name) };
}

export function apiMacro(moduleName: string): string {
  return `${moduleName.toUpperCase()}_API`;
}

/** Reservierte Wörter, die als Klassenname zu Problemen führen. */
const RESERVED = new Set(['class', 'struct', 'enum', 'union', 'namespace', 'template', 'typename', 'public', 'private', 'protected', 'virtual', 'Object', 'Actor', 'Component', 'Widget']);

export type NameProblem = { severity: 'error' | 'warning'; message: string };

/** Prüft einen Klassennamen (ohne Präfix) nach FR-P01. */
export function checkClassName(name: string): NameProblem[] {
  const problems: NameProblem[] = [];
  if (!name) return [{ severity: 'error', message: 'Der Klassenname fehlt.' }];
  if (!/^[A-Za-z][A-Za-z0-9_]*$/.test(name)) {
    problems.push({ severity: 'error', message: 'Nur Buchstaben, Ziffern und Unterstrich, beginnend mit einem Buchstaben.' });
  }
  if (RESERVED.has(name)) problems.push({ severity: 'error', message: `„${name}“ ist als Klassenname reserviert.` });
  if (name.length > 64) problems.push({ severity: 'error', message: 'Der Name ist zu lang (höchstens 64 Zeichen).' });
  if (/^[AUFE][A-Z]/.test(name)) {
    problems.push({ severity: 'warning', message: `Das Präfix ergänzt das Tool selbst. Gemeint ist vermutlich „${name.slice(1)}“.` });
  }
  if (/Base$/.test(name)) problems.push({ severity: 'warning', message: 'Endet auf „Base“. Das Tool hängt für die generierte Klasse selbst „Base“ an.' });
  if (/^[a-z]/.test(name)) problems.push({ severity: 'warning', message: 'Unreal-Klassennamen beginnen üblicherweise mit einem Großbuchstaben.' });
  return problems;
}

/** Macht aus beliebigem Text einen ASCII-Text ohne Anführungszeichen, für Strings im erzeugten Code. */
export function asciiText(text: string): string {
  const map: Record<string, string> = { ä: 'ae', ö: 'oe', ü: 'ue', Ä: 'Ae', Ö: 'Oe', Ü: 'Ue', ß: 'ss' };
  return text
    .replace(/[äöüÄÖÜß]/g, (c) => map[c] ?? c)
    .normalize('NFKD')
    .replace(/[^\x20-\x7e]/g, '')
    .replace(/["\\]/g, '')
    .trim();
}

/** Für FName-Literale: wie asciiText, zusätzlich ohne Leerzeichen am Rand. */
export function tagText(text: string): string {
  return asciiText(text).replace(/\s+/g, '');
}
