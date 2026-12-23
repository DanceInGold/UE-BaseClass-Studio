/**
 * Namen, die Unreals Basisklassen schon als Member haben (tests/cpp-stubs/EngineNames.h).
 *
 * Lokale Variablen und Parameter prüft der Compiler selbst: Die Stub-Klassen erben die Namen, -Wshadow meldet sie.
 * Eine Property gleichen Namens in der erzeugten Klasse meldet dort niemand, Unreals Header Tool bricht aber ab
 * ("Member variable declaration cannot be defined in ... as it is already defined in scope"). Das prüft findTakenNames.
 */
import { readFileSync } from 'node:fs';

const PARENTS = {
  USceneComponent: 'UActorComponent',
  ACharacter: 'APawn',
  APawn: 'AActor',
  UUserWidget: 'UWidget',
};

/** Liest EngineNames.h: Klasse zu Menge ihrer eigenen Member-Namen. */
export function readEngineNames(file) {
  const names = new Map();
  for (const m of readFileSync(file, 'utf8').matchAll(/\/\*\* (\w+) \*\/\r?\nstruct \w+\r?\n\{\s*char ([^;]*);/g)) {
    names.set(m[1], new Set(m[2].split(',').map((n) => n.trim())));
  }
  return names;
}

/** Findet Member erzeugter Klassen, deren Name in einer Unreal-Basisklasse schon vergeben ist. */
export function findTakenNames(files, names) {
  const taken = [];
  for (const file of files) {
    if (!file.path.endsWith('.h')) continue;
    for (const cls of file.content.matchAll(/^class (?:\w+_API )?(\w+) : public (\w+)[^\n]*\n\{\n([\s\S]*?)^\};/gm)) {
      const [, name, base, body] = cls;
      for (const member of body.matchAll(/^\t[A-Za-z][^()=;{}\n]*?[\s*&>](\w+)(?: : \d+)?(?:\[\w+\])?(?: = [^\n]*|\{[^\n]*\})?;/gm)) {
        for (let owner = base; owner; owner = PARENTS[owner]) {
          if (names.get(owner)?.has(member[1])) taken.push({ path: file.path, cls: name, member: member[1], owner });
        }
      }
    }
  }
  return taken;
}
