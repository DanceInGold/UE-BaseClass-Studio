import { describe, expect, it } from 'vitest';
import { execFileSync } from 'node:child_process';
import { mkdtempSync, writeFileSync, readFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { createZip, crc32 } from '../src/zip.js';

describe('ZIP-Export (FR-G08)', () => {
  it('berechnet CRC32 korrekt', () => {
    expect(crc32(new TextEncoder().encode('123456789'))).toBe(0xcbf43926);
  });

  it('ist deterministisch', () => {
    const entries = [{ path: 'a/b.h', content: 'x' }];
    expect(createZip(entries)).toEqual(createZip(entries));
  });

  it('lässt sich mit Python entpacken', () => {
    const dir = mkdtempSync(join(tmpdir(), 'bcs-zip-'));
    const zip = join(dir, 'out.zip');
    writeFileSync(zip, createZip([{ path: 'Generated/A.h', content: '#pragma once\n' }, { path: 'A.cpp', content: 'äöü' }]));
    let python = 'python3';
    try {
      execFileSync(python, ['--version']);
    } catch {
      python = 'python';
    }
    execFileSync(python, ['-c', `import zipfile,sys; z=zipfile.ZipFile(sys.argv[1]); assert z.testzip() is None; z.extractall(sys.argv[2])`, zip, dir]);
    expect(readFileSync(join(dir, 'Generated', 'A.h'), 'utf8')).toBe('#pragma once\n');
    expect(readFileSync(join(dir, 'A.cpp'), 'utf8')).toBe('äöü');
  });
});
