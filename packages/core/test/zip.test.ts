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

  it('hat gültige Einträge (ohne Fremdwerkzeug gelesen)', () => {
    const zip = createZip([{ path: 'Generated/A.h', content: '#pragma once\n' }, { path: 'A.cpp', content: 'äöü' }]);
    const view = new DataView(zip.buffer, zip.byteOffset, zip.byteLength);
    const dec = new TextDecoder();
    const end = zip.length - 22;
    expect(view.getUint32(end, true)).toBe(0x06054b50);
    expect(view.getUint16(end + 10, true)).toBe(2);
    let pos = view.getUint32(end + 16, true);
    const found: Record<string, string> = {};
    for (let i = 0; i < 2; i++) {
      expect(view.getUint32(pos, true)).toBe(0x02014b50);
      const size = view.getUint32(pos + 24, true);
      const nameLen = view.getUint16(pos + 28, true);
      const local = view.getUint32(pos + 42, true);
      const name = dec.decode(zip.subarray(pos + 46, pos + 46 + nameLen));
      expect(view.getUint32(local, true)).toBe(0x04034b50);
      const dataStart = local + 30 + view.getUint16(local + 26, true) + view.getUint16(local + 28, true);
      const data = zip.subarray(dataStart, dataStart + size);
      expect(crc32(data)).toBe(view.getUint32(pos + 16, true));
      found[name] = dec.decode(data);
      pos += 46 + nameLen;
    }
    expect(found).toEqual({ 'Generated/A.h': '#pragma once\n', 'A.cpp': 'äöü' });
  });

  // Gegenprobe mit einem fremden Entpacker. Python ist nicht auf jedem Rechner installiert, dann entfällt sie.
  const python = ['python3', 'python'].find((cmd) => {
    try {
      execFileSync(cmd, ['-c', 'import zipfile'], { stdio: 'ignore' });
      return true;
    } catch {
      return false;
    }
  });

  it.skipIf(!python)('lässt sich mit Python entpacken', () => {
    const dir = mkdtempSync(join(tmpdir(), 'bcs-zip-'));
    const zip = join(dir, 'out.zip');
    writeFileSync(zip, createZip([{ path: 'Generated/A.h', content: '#pragma once\n' }, { path: 'A.cpp', content: 'äöü' }]));
    execFileSync(python!, ['-c', `import zipfile,sys; z=zipfile.ZipFile(sys.argv[1]); assert z.testzip() is None; z.extractall(sys.argv[2])`, zip, dir]);
    expect(readFileSync(join(dir, 'Generated', 'A.h'), 'utf8')).toBe('#pragma once\n');
    expect(readFileSync(join(dir, 'A.cpp'), 'utf8')).toBe('äöü');
  });
});
