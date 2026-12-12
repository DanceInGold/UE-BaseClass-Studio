import { describe, expect, it } from 'vitest';
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { ROOT } from './helpers.js';

const CLI = join(ROOT, 'packages', 'core', 'dist', 'cli.js');
const SOURCE = join(ROOT, 'examples', 'shiptest', 'shiptest.bcsproj');

function run(...args: string[]) {
  return spawnSync(process.execPath, [CLI, ...args], { cwd: ROOT, encoding: 'utf8' });
}

describe.skipIf(!existsSync(CLI))('bcs generate legt die .bcsproj im Unreal-Projekt ab', () => {
  it('legt sie an und ergänzt sie später, ohne andere Klassen zu verlieren', () => {
    const dir = mkdtempSync(join(tmpdir(), 'bcs-cli-'));
    try {
      writeFileSync(join(dir, 'ShipTest.uproject'), '{}');
      const out = join(dir, 'Source', 'ShipTest', 'BaseClassStudio');
      mkdirSync(out, { recursive: true });
      expect(run('generate', SOURCE, '--out', out).status).toBe(0);
      const file = join(dir, 'ShipTest.bcsproj');
      const first = JSON.parse(readFileSync(file, 'utf8'));
      const all = JSON.parse(readFileSync(SOURCE, 'utf8')).classes.map((c: { name: string }) => c.name);
      expect(first.folder).toBe('BaseClassStudio');
      expect(first.classes.map((c: { name: string }) => c.name)).toEqual(all);
      expect(Object.keys(first.written.classes)).toEqual(all);

      // Eine Klasse nur in der Datei im Projekt, eine zweite Datei mit nur einer Klasse erzeugen
      const extra = { ...first.classes[1], name: 'ExtraComponent' };
      writeFileSync(file, JSON.stringify({ ...first, classes: [...first.classes, extra] }));
      const one = join(dir, 'one.bcsproj');
      writeFileSync(one, JSON.stringify({ ...first, written: undefined, folder: undefined, classes: [first.classes[0]] }));
      expect(run('generate', one, '--out', out).status).toBe(0);
      const merged = JSON.parse(readFileSync(file, 'utf8'));
      expect(merged.classes.map((c: { name: string }) => c.name)).toEqual([...all, 'ExtraComponent']);
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  });

  it('lässt sie mit --no-project-file weg', () => {
    const dir = mkdtempSync(join(tmpdir(), 'bcs-cli-'));
    try {
      writeFileSync(join(dir, 'ShipTest.uproject'), '{}');
      const out = join(dir, 'Source', 'ShipTest');
      expect(run('generate', SOURCE, '--out', out, '--no-project-file').status).toBe(0);
      expect(existsSync(join(dir, 'ShipTest.bcsproj'))).toBe(false);
    } finally {
      rmSync(dir, { recursive: true, force: true });
    }
  });
});
