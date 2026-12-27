#!/usr/bin/env node
/**
 * Eine Beschreibung je System der lebendigen Welt (plugin/BcsLivingWorld/Resources/settings/*.json) für alle Orte, an denen
 * ein Wert erklärt wird. Die App liest die Datei direkt, alles andere schreibt dieses Skript:
 *
 *   - Name, Hinweis, Grenzen und Standard über jeder Property im Header der Komponente (Details in Unreal)
 *   - Private/LivingSettingTexts.h für F10, Konsole und Log
 *   - die Tabellen in docs/konzepte/lebendige-welt/<Seite>.md
 *
 *   pnpm living-world:settings           schreibt
 *   pnpm living-world:settings --check   meldet nur, was nicht mehr passt
 */
import { readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const source = join(root, 'plugin', 'BcsLivingWorld', 'Source', 'BcsLivingWorld');
const folder = join(root, 'plugin', 'BcsLivingWorld', 'Resources', 'settings');
/** Seite der Anleitung je System. */
const PAGES = { sky: 'himmel.md', weather: 'wetter.md', air: 'wolken-und-luft.md', sea: 'meer.md', shipWater: 'schiff-im-wasser.md', bowWave: 'bugwelle.md', towns: 'orte-und-haefen.md', forests: 'waelder.md', animals: 'tiere.md' };

export const systems = () => readdirSync(folder).filter((f) => f.endsWith('.json')).sort().map((f) => JSON.parse(readFileSync(join(folder, f), 'utf8')));

/** Zeichen außerhalb von ASCII als \u, damit jeder Compiler unter Windows und macOS dasselbe liest. */
const cpp = (text) => `"${text.replace(/[\\"]/g, '\\$&').replace(/[^\x20-\x7e]/g, (c) => `\\u${c.charCodeAt(0).toString(16).toUpperCase().padStart(4, '0')}`)}"`;
const real = (n) => (Number.isInteger(n) ? n.toFixed(1) : String(n));
const german = (n) => String(n).replace('.', ',');
const list = (items) => items.join('; ');

/** Text im Header: UHT liest die Datei als UTF-8, Zeilenumbrüche als \n. */
const tip = (s) => `${s.text}\\n\\nÄndert sich mit: ${list(s.changes)}\\nBleibt gleich: ${list(s.same)}`.replace(/"/g, '\\"');

export function property(s) {
  const meta = [`DisplayName="${s.label}"`, `ToolTip="${tip(s)}"`];
  if (s.type === 'number') meta.push(`ClampMin="${s.min}"`, `ClampMax="${s.max}"`, `UIMin="${s.min}"`, `UIMax="${s.max}"`);
  for (const h of s.hints ?? []) if (/^b[A-Z]/.test(h.on)) meta.push(`EditCondition="${h.above === undefined ? '' : '!'}${h.on}"`);
  return meta.join(', ');
}

export function header(text, system) {
  for (const s of system.settings) {
    const found = new RegExp(`(UPROPERTY\\([^\\n]*?Category="${system.component.replace('BcsLiving', '')}(?:\\|Details)?"), meta=\\(.*\\)\\)\\n(\\t)(?:double|bool) ${s.id} = [^;]+;`);
    if (!found.test(text)) throw new Error(`${system.component}.h: ${s.id} fehlt`);
    text = text.replace(found, (_all, start, tab) => `${start}, meta=(${property(s)}))\n${tab}${s.type === 'bool' ? 'bool' : 'double'} ${s.id} = ${s.type === 'bool' ? s.default : real(s.default)};`);
  }
  return text;
}

export function texts(all) {
  const out = [];
  for (const system of all) {
    const name = system.component.replace('BcsLiving', '');
    out.push(`\tinline constexpr FSetting ${name}[] = {`);
    for (const s of system.settings) {
      const hint = s.hints?.[0];
      const bound = hint ? `TEXT(${cpp(hint.on)}), ${hint.below === undefined ? `${real(hint.above)}, true` : `${real(hint.below)}, false`}, TEXT(${cpp(hint.text)})` : 'nullptr, 0.0, false, nullptr';
      out.push(`\t\t{ TEXT("${s.id}"), TEXT(${cpp(s.label)}), TEXT(${cpp(s.unit ?? '')}), ${s.type === 'bool'}, ${real(s.min ?? 0)}, ${real(s.max ?? 1)}, ${s.group === 'important'},`);
      out.push(`\t\t\tTEXT(${cpp(s.text)}),`, `\t\t\tTEXT(${cpp(list(s.changes))}),`, `\t\t\tTEXT(${cpp(list(s.same))}),`, `\t\t\t${bound} },`);
    }
    out.push('\t};');
  }
  return `// Written by scripts/living-world/settings.mjs from Resources/settings. Do not edit
#pragma once

#include "BcsLivingSystem.h"

namespace BcsLivingSettings
{
${out.join('\n')}
}
`;
}

export function table(system) {
  const rows = (group) => system.settings.filter((s) => s.group === group).map((s) => {
    const range = s.type === 'bool' ? (s.default ? 'an' : 'aus') : `${german(s.default)}${s.unit ? ` ${s.unit}` : ''} (${german(s.min)} bis ${german(s.max)})`;
    return `| **${s.label}**<br/>\`${s.id}\` | ${range} | ${s.text} | ${s.changes.join('<br/>')} | ${s.same.join('<br/>')} |`;
  });
  const top = '| Wert | Standard | Wirkung | Ändert sich mit | Bleibt gleich |\n|---|---|---|---|---|';
  const hints = system.settings.flatMap((s) => (s.hints ?? []).map((h) => `| ${s.label} | ${h.text} |`));
  return [top, ...rows('important'), '', '**Feinheiten**', '', top, ...rows('details'), '', '**Wann ein Wert nichts oder weniger bewirkt**', '', '| Wert | Grund |', '|---|---|', ...hints].join('\n');
}

const between = (text, id, inner) => {
  const mark = new RegExp(`(<!-- Werte ${id}: geschrieben von pnpm living-world:settings -->\\n)[\\s\\S]*?(<!-- Ende Werte ${id} -->)`);
  if (!mark.test(text)) throw new Error(`Marken für die Werte von ${id} fehlen`);
  return text.replace(mark, (_all, a, b) => `${a}\n${inner}\n\n${b}`);
};

/** Alle Dateien, wie sie sein sollen: Pfad und Inhalt. */
export function wanted() {
  const all = systems();
  const files = [[join(source, 'Private', 'LivingSettingTexts.h'), texts(all)]];
  for (const system of all) {
    const file = join(source, 'Public', `${system.component}.h`);
    files.push([file, header(readFileSync(file, 'utf8').replace(/\r\n/g, '\n'), system)]);
    const page = join(root, 'docs', 'konzepte', 'lebendige-welt', PAGES[system.id]);
    files.push([page, between(readFileSync(page, 'utf8').replace(/\r\n/g, '\n'), system.id, table(system))]);
  }
  return files;
}

export const outdated = () => wanted().filter(([file, text]) => {
  try { return readFileSync(file, 'utf8').replace(/\r\n/g, '\n') !== text; } catch { return true; }
});

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const old = outdated();
  const check = process.argv.includes('--check');
  for (const [file, text] of old) {
    if (!check) writeFileSync(file, text);
    console.log(`${check ? 'Passt nicht mehr' : 'Geschrieben'}: ${file}`);
  }
  if (!old.length) console.log('Alle Beschreibungen sind aktuell.');
  if (check && old.length) process.exit(1);
}
