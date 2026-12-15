import { describe, expect, it } from 'vitest';
import { assignBuildMessages, parseBuildLine, parseBuildOutput } from '../src/buildlog.js';

describe('Build-Log lesen (FR-E02)', () => {
  it('liest MSVC-Meldungen mit und ohne Spalte', () => {
    expect(parseBuildLine("C:\\Unreal\\ShipTest\\Source\\ShipTest\\Systems\\BcsTurretBase.cpp(42): error C2065: 'Foo': undeclared identifier")).toMatchObject({
      severity: 'error',
      file: 'C:/Unreal/ShipTest/Source/ShipTest/Systems/BcsTurretBase.cpp',
      line: 42,
      code: 'C2065',
      message: "'Foo': undeclared identifier",
    });
    expect(parseBuildLine('  1>C:\\P\\Source\\A.h(7,13): warning C4996: veraltet')).toMatchObject({ severity: 'warning', line: 7, column: 13, code: 'C4996' });
    expect(parseBuildLine('C:\\P\\Source\\A.cpp(1): fatal error C1083: Cannot open include file')).toMatchObject({ severity: 'error', code: 'C1083' });
  });

  it('liest Clang-Meldungen von macOS', () => {
    expect(parseBuildLine("/Users/me/Unreal/ShipTest/Source/ShipTest/Systems/BcsTurretBase.cpp:42:7: error: use of undeclared identifier 'Foo'")).toMatchObject({
      severity: 'error',
      file: '/Users/me/Unreal/ShipTest/Source/ShipTest/Systems/BcsTurretBase.cpp',
      line: 42,
      column: 7,
      message: "use of undeclared identifier 'Foo'",
    });
    expect(parseBuildLine('/P/Source/A.h:3:1: warning: unused variable')?.severity).toBe('warning');
  });

  it('liest UHT-, Linker- und UBT-Meldungen', () => {
    expect(parseBuildLine("C:\\P\\Source\\A.h(20): Error: Unrecognized type 'FFoo'")).toMatchObject({ severity: 'error', file: 'C:/P/Source/A.h', line: 20 });
    expect(parseBuildLine('Module.ShipTest.cpp.obj : error LNK2019: unresolved external symbol')).toMatchObject({ code: 'LNK2019', file: 'Module.ShipTest.cpp.obj' });
    const link = parseBuildLine('LINK : fatal error LNK1104: cannot open file UnrealEditor-ShipTest.dll');
    expect(link).toMatchObject({ severity: 'error', code: 'LNK1104' });
    expect(link?.file).toBeUndefined();
    expect(parseBuildLine('ld: symbol(s) not found for architecture arm64')?.severity).toBe('error');
    expect(parseBuildLine('ERROR: Unable to build while Live Coding is active.')?.message).toContain('Live Coding');
  });

  it('übergeht normale Zeilen und doppelte Meldungen', () => {
    const log = ['Building ShipTestEditor...', '[1/4] Compile BcsTurretBase.cpp', '/P/A.cpp:1:1: error: x', '/P/A.cpp:1:1: error: x', 'Total execution time: 12.3 seconds'].join('\r\n');
    expect(parseBuildOutput(log)).toHaveLength(1);
    expect(parseBuildLine('Total time in Parallel executor: 3.2 seconds')).toBeUndefined();
    expect(parseBuildLine('Result: Succeeded')).toBeUndefined();
  });
});

describe('Meldungen den Klassen zuordnen', () => {
  const files = [
    { path: 'BcsTurretBase.h', className: 'BcsTurretBase' },
    { path: 'BcsTurretBase.cpp', className: 'BcsTurretBase' },
    { path: 'Sub/BcsSensorBase.cpp', className: 'BcsSensorBase' },
  ];

  it('ordnet nach Pfad im Zielordner zu, ohne Groß und klein, unter Windows und macOS', () => {
    const msgs = parseBuildOutput([
      'C:\\Unreal\\Ship\\Source\\Ship\\Systems\\BcsTurretBase.cpp(3): error C2065: a',
      '/Users/me/Ship/Source/Ship/Systems/sub/bcssensorbase.cpp:4:1: warning: b',
      'C:\\Unreal\\Ship\\Source\\Ship\\Other\\BcsTurretBase.cpp(9): error C2065: fremd',
      'LINK : fatal error LNK1104: c',
    ].join('\n'));
    const grouped = assignBuildMessages(msgs, files, 'Source/Ship/Systems');
    expect(grouped.map((g) => [g.className, g.messages.length])).toEqual([
      ['BcsTurretBase', 1],
      ['BcsSensorBase', 1],
      [undefined, 2],
    ]);
  });
});
