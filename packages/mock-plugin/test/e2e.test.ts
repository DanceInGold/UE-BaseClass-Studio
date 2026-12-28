import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync, existsSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Ajv2020 } from 'ajv/dist/2020.js';
import { afterEach, beforeEach, describe, expect, it } from 'vitest';
import { emptyZones, generateProject, inspectContent, MapPack, MAX_MAP_READ, serializeZones, StreamedMap, type Project, type Workspace } from '@bcs/core';
import { loadCatalogFromDirs } from '@bcs/core/node';
import { BridgeClient, BridgeError, ErrorCode, EVENTS, METHODS, PROTOCOL_VERSION, type BridgeStatus, type SessionFile } from '@bcs/protocol';
import { startMockPlugin, type MockPlugin } from '../src/server.js';

const ROOT = join(dirname(fileURLToPath(import.meta.url)), '..', '..', '..');
const json = <T>(...parts: string[]) => JSON.parse(readFileSync(join(ROOT, ...parts), 'utf8')) as T;
const workspace = json<Workspace>('examples', 'spacegame', 'workspace.json');
const project = json<Project>('examples', 'spacegame', 'spacegame.bcsproj');
const schema = json<{ methods: Record<string, { params: object; result: object }>; events: Record<string, { params: object }>; $defs: Record<string, object>; protocolVersion: number }>('packages', 'protocol', 'schema', 'protocol.schema.json');
const { catalog } = loadCatalogFromDirs([join(ROOT, 'presets')]);
const files = generateProject(catalog, project, workspace).files.map(({ path, content, owner }) => ({ path, content, owner }));
const target = { module: 'SpaceGame', folder: 'Systems' };

const ajv = new Ajv2020({ strict: false, allErrors: true });
ajv.addSchema(schema, 'protocol');
const valid = (ref: string, data: unknown) => {
  const ok = ajv.validate({ $ref: `protocol#/$defs/${ref}` }, data);
  return ok ? [] : (ajv.errors ?? []).map((e) => `${e.instancePath} ${e.message}`);
};
const defOf = (ref: object) => (ref as { $ref: string }).$ref.replace('#/$defs/', '');

let dir: string;
let mock: MockPlugin;
let clients: BridgeClient[];

function client(extra: Partial<ConstructorParameters<typeof BridgeClient>[0]> = {}) {
  const c = new BridgeClient({
    appVersion: 'test',
    credentials: () => {
      const s = JSON.parse(readFileSync(mock.sessionFile, 'utf8')) as SessionFile;
      return { port: s.port, token: s.token };
    },
    reconnectDelayMs: 30,
    ...extra,
  });
  clients.push(c);
  return c;
}

const until = async (cond: () => boolean, ms = 4000) => {
  const start = Date.now();
  while (!cond()) {
    if (Date.now() - start > ms) throw new Error('Zeit abgelaufen');
    await new Promise((r) => setTimeout(r, 10));
  }
};

beforeEach(async () => {
  dir = mkdtempSync(join(tmpdir(), 'bcs-mock-test-'));
  clients = [];
  mock = await startMockPlugin({ projectDir: dir, workspace, port: 0, restartDelayMs: 60 });
});
afterEach(async () => {
  for (const c of clients) c.close();
  await mock.close();
  rmSync(dir, { recursive: true, force: true });
});

describe('Schema und Typen', () => {
  it('beschreiben dieselben Methoden und Events', () => {
    expect(Object.keys(schema.methods).sort()).toEqual([...METHODS].sort());
    expect(Object.keys(schema.events).sort()).toEqual([...EVENTS].sort());
    expect(schema.protocolVersion).toBe(PROTOCOL_VERSION);
    for (const m of Object.values(schema.methods)) {
      expect(schema.$defs[defOf(m.params)]).toBeDefined();
      expect(schema.$defs[defOf(m.result)]).toBeDefined();
    }
  });
});

describe('Anmeldung (FR-A01, FR-A03, NFR-07)', () => {
  it('schreibt eine session.json, die zum Schema passt', () => {
    expect(valid('SessionFile', JSON.parse(readFileSync(mock.sessionFile, 'utf8')))).toEqual([]);
  });

  it('meldet Projekt und Engine-Version', async () => {
    const seen: BridgeStatus[] = [];
    const c = client({ onStatus: (s) => seen.push(s) });
    const hello = await c.connect();
    expect(valid('HelloResult', hello)).toEqual([]);
    expect(hello).toMatchObject({ project: 'SpaceGame', engineVersion: '5.8', protocolVersion: PROTOCOL_VERSION });
    expect(seen).toEqual(['connecting', 'connected']);
    expect(valid('PingResult', await c.request('session.ping', {}))).toEqual([]);
  });

  it('lehnt ein falsches Token ab und schließt', async () => {
    const c = client({ credentials: () => ({ port: mock.port, token: 'falsch' }) });
    await expect(c.connect()).rejects.toMatchObject({ code: ErrorCode.NotAuthenticated });
    expect(c.status).toBe('offline');
    expect(mock.clients).toBe(0);
  });

  it('lehnt Anfragen ohne Anmeldung ab', async () => {
    const ws = new WebSocket(`ws://127.0.0.1:${mock.port}`);
    const answer = new Promise<{ error: { code: number } }>((resolve) => {
      ws.onmessage = (ev) => resolve(JSON.parse(String(ev.data)) as { error: { code: number } });
    });
    await new Promise((r) => (ws.onopen = r));
    ws.send(JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'workspace.getSnapshot', params: {} }));
    expect((await answer).error.code).toBe(ErrorCode.NotAuthenticated);
    await new Promise((r) => (ws.onclose = r));
  });

  it('lehnt eine andere Protokollversion ab', async () => {
    const ws = new WebSocket(`ws://127.0.0.1:${mock.port}`);
    const answer = new Promise<{ error: { code: number } }>((resolve) => {
      ws.onmessage = (ev) => resolve(JSON.parse(String(ev.data)) as { error: { code: number } });
    });
    await new Promise((r) => (ws.onopen = r));
    ws.send(JSON.stringify({ jsonrpc: '2.0', id: 1, method: 'session.hello', params: { token: mock.token, appVersion: 'x', protocolVersion: 99 } }));
    expect((await answer).error.code).toBe(ErrorCode.IncompatibleProtocol);
  });

  it('lässt keine fremde Webseite hinein', async () => {
    const { WebSocket: NodeSocket } = await import('ws');
    const attempt = (origin: string) =>
      new Promise<string>((resolve) => {
        const ws = new NodeSocket(`ws://127.0.0.1:${mock.port}`, { origin });
        ws.on('open', () => {
          ws.close();
          resolve('offen');
        });
        ws.on('error', () => resolve('abgelehnt'));
      });
    expect(await attempt('https://boese.example')).toBe('abgelehnt');
    expect(await attempt('http://localhost:1420')).toBe('abgelehnt'); // nur mit extraOrigins erlaubt
    expect(await attempt('tauri://localhost')).toBe('offen');
  });
});

describe('Workspace (FR-W01, FR-W02, FR-W06)', () => {
  it('liefert den Schnappschuss und Events', async () => {
    const events: string[] = [];
    const c = client({ onEvent: (m, p) => events.push(`${m}:${JSON.stringify(p)}`) });
    await c.connect();
    const snap = await c.request('workspace.getSnapshot', {});
    expect(valid('SnapshotResult', snap)).toEqual([]);
    expect(snap.workspace.blueprints.map((b) => b.name)).toContain('BP_PlayerShip');
    mock.emit('workspace.changed', { changed: ['/Game/Ships/BP_PlayerShip'] });
    await until(() => events.length === 1);
    expect(events[0]).toBe('workspace.changed:{"changed":["/Game/Ships/BP_PlayerShip"]}');
  });
});

describe('Arbeitsstand neben der .uproject (FR-P11)', () => {
  const text = JSON.stringify(project, null, 2) + '\n';

  it('meldet, dass es noch keinen gibt', async () => {
    const c = client();
    await c.connect();
    expect(c.hello?.capabilities).toContain('project.store');
    const file = await c.request('project.load', {});
    expect(valid('ProjectFile', file)).toEqual([]);
    expect(file).toEqual({ path: 'SpaceGame.bcsproj', content: null });
  });

  it('speichert ihn Byte für Byte und liefert ihn wieder', async () => {
    const c = client();
    await c.connect();
    const saved = await c.request('project.save', { content: text });
    expect(valid('ProjectSaveResult', saved)).toEqual([]);
    expect(readFileSync(join(dir, 'SpaceGame.bcsproj'), 'utf8')).toBe(text);
    expect(await c.request('project.load', {})).toEqual({ path: 'SpaceGame.bcsproj', content: text });
  });

  it('schreibt nichts, was kein Arbeitsstand ist', async () => {
    const c = client();
    await c.connect();
    await expect(c.request('project.save', { content: '{ kaputt' })).rejects.toMatchObject({ code: ErrorCode.InvalidParams });
    await expect(c.request('project.save', { content: '{"format":"etwas anderes"}' })).rejects.toMatchObject({ code: ErrorCode.InvalidParams });
    await expect(c.request('project.save', { content: 'null' })).rejects.toMatchObject({ code: ErrorCode.InvalidParams });
    expect(existsSync(join(dir, 'SpaceGame.bcsproj'))).toBe(false);
  });
});

describe('Planen und Schreiben (FR-E01, FR-E05, FR-G06, FR-G09)', () => {
  it('ändert beim Planen nichts und schreibt erst nach der Bestätigung', async () => {
    const c = client();
    await c.connect();
    const plan = await c.request('generate.plan', { target, files });
    expect(valid('PlanResult', plan)).toEqual([]);
    expect(plan.targetDir).toBe('Source/SpaceGame/Systems');
    expect(plan.actions.every((a) => a.kind === 'createFile')).toBe(true);
    expect(plan.needsFullBuild).toBe(true);
    expect(existsSync(join(dir, 'Source'))).toBe(false);

    const done = await c.request('generate.apply', { planId: plan.planId });
    expect(valid('ApplyResult', done)).toEqual([]);
    expect(done.written).toHaveLength(files.length);
    for (const f of files) expect(readFileSync(join(dir, 'Source', 'SpaceGame', 'Systems', ...f.path.split('/')), 'utf8')).toBe(f.content);
  });

  it('führt einen Plan nur einmal aus', async () => {
    const c = client();
    await c.connect();
    const plan = await c.request('generate.plan', { target, files });
    await c.request('generate.apply', { planId: plan.planId });
    await expect(c.request('generate.apply', { planId: plan.planId })).rejects.toMatchObject({ code: ErrorCode.PlanStale });
  });

  it('schreibt beim zweiten Mal nichts mehr', async () => {
    const c = client();
    await c.connect();
    await c.request('generate.apply', { planId: (await c.request('generate.plan', { target, files })).planId });
    const again = await c.request('generate.plan', { target, files });
    expect(again.actions.every((a) => a.kind === 'skipFile')).toBe(true);
    expect(again.needsFullBuild).toBe(false);
    expect((await c.request('generate.apply', { planId: again.planId })).written).toEqual([]);
  });

  it('schützt die Klasse des Nutzers und von Hand geänderte Dateien', async () => {
    const c = client();
    await c.connect();
    await c.request('generate.apply', { planId: (await c.request('generate.plan', { target, files })).planId });
    const userFile = join(dir, 'Source', 'SpaceGame', 'Systems', 'ShipDetectionComponent.cpp');
    const baseFile = join(dir, 'Source', 'SpaceGame', 'Systems', 'Generated', 'ShipDetectionComponentBase.h');
    writeFileSync(userFile, `${readFileSync(userFile, 'utf8')}\n// meine Logik\n`);
    writeFileSync(baseFile, readFileSync(baseFile, 'utf8').replace('UCLASS(Abstract)', 'UCLASS(Abstract, Blueprintable)'));
    expect(inspectContent(readFileSync(baseFile, 'utf8'))).toBe('tool-edited');

    const keep = await c.request('generate.plan', { target, files });
    expect(keep.actions.find((a) => a.path.endsWith('ShipDetectionComponentBase.h'))).toMatchObject({ kind: 'skipFile', reason: 'handEdited' });
    await c.request('generate.apply', { planId: keep.planId });
    expect(readFileSync(baseFile, 'utf8')).toContain('Blueprintable');

    const force = await c.request('generate.plan', { target, files, handEdited: 'overwrite' });
    expect(force.actions.find((a) => a.path.endsWith('ShipDetectionComponentBase.h'))).toMatchObject({ kind: 'overwriteFile', handEdited: true });
    expect(force.actions.find((a) => a.path.endsWith('ShipDetectionComponent.cpp'))).toMatchObject({ kind: 'skipFile', reason: 'userOwned' });
    await c.request('generate.apply', { planId: force.planId });
    expect(inspectContent(readFileSync(baseFile, 'utf8'))).toBe('tool');
    expect(readFileSync(userFile, 'utf8')).toContain('// meine Logik');
  });

  it('verweigert einen veralteten Plan', async () => {
    const c = client();
    await c.connect();
    const plan = await c.request('generate.plan', { target, files });
    const first = files[0]!;
    const abs = join(dir, 'Source', 'SpaceGame', 'Systems', ...first.path.split('/'));
    const { mkdirSync } = await import('node:fs');
    mkdirSync(dirname(abs), { recursive: true });
    writeFileSync(abs, '// inzwischen angelegt\n');
    await expect(c.request('generate.apply', { planId: plan.planId })).rejects.toMatchObject({ code: ErrorCode.PlanStale });
    expect(readFileSync(abs, 'utf8')).toBe('// inzwischen angelegt\n');
  });

  it('ersetzt eine vorhandene Klasse: sichert ihre Dateien und trägt einen Core Redirect ein', async () => {
    const { mkdirSync } = await import('node:fs');
    const c = client();
    await c.connect();
    expect(c.hello?.capabilities).toContain('generate.replace');
    const oldHeader = 'Source/SpaceGame/Public/Ship/OldMover.h';
    const oldSource = 'Source/SpaceGame/Private/Ship/OldMover.cpp';
    const abs = (p: string) => join(dir, ...p.split('/'));
    for (const [p, text] of [
      [oldHeader, '#pragma once\n\nUCLASS()\nclass SPACEGAME_API UOldMover : public UActorComponent\n{\n\tGENERATED_BODY()\n};\n'],
      [oldSource, '#include "Ship/OldMover.h"\n'],
      ['Config/DefaultEngine.ini', '[/Script/EngineSettings.GameMapsSettings]\r\nGameDefaultMap=/Game/Map\r\n'],
    ] as const) {
      mkdirSync(dirname(abs(p)), { recursive: true });
      writeFileSync(abs(p), text);
    }
    const replacements = [{ className: 'ShipDriveComponent', newClass: 'UShipDriveComponent', newModule: 'SpaceGame', oldClass: 'UOldMover', oldModule: 'SpaceGame', oldHeader }];
    const plan = await c.request('generate.plan', { target, files, replacements });
    expect(valid('PlanResult', plan)).toEqual([]);
    const removes = plan.actions.filter((a) => a.kind === 'removeFile');
    expect(removes.map((a) => a.path)).toEqual([oldHeader, oldSource]);
    expect(plan.actions.at(-1)).toEqual({ kind: 'addRedirect', path: 'Config/DefaultEngine.ini', from: '/Script/SpaceGame.OldMover', to: '/Script/SpaceGame.ShipDriveComponent' });

    const done = await c.request('generate.apply', { planId: plan.planId });
    expect(valid('ApplyResult', done)).toEqual([]);
    expect(done.removed).toEqual([oldHeader, oldSource]);
    expect(existsSync(abs(oldHeader))).toBe(false);
    for (const a of removes) expect(existsSync(abs((a as { backup: string }).backup))).toBe(true);
    expect(readFileSync(abs('Config/DefaultEngine.ini'), 'utf8')).toBe(
      '[/Script/EngineSettings.GameMapsSettings]\r\nGameDefaultMap=/Game/Map\r\n\r\n[CoreRedirects]\r\n+ClassRedirects=(OldName="/Script/SpaceGame.OldMover",NewName="/Script/SpaceGame.ShipDriveComponent")\r\n',
    );
    expect(existsSync(abs('Source/SpaceGame/Systems/ShipDriveComponent.h'))).toBe(true);

    // Beim zweiten Mal ist nichts mehr zu ersetzen.
    const again = await c.request('generate.plan', { target, files, replacements });
    expect(again.actions.some((a) => a.kind === 'removeFile' || a.kind === 'addRedirect')).toBe(false);
  });

  it('verweigert das Ersetzen von Dateien außerhalb des Moduls', async () => {
    const c = client();
    await c.connect();
    const replacements = [{ className: 'ShipDriveComponent', newClass: 'UShipDriveComponent', newModule: 'SpaceGame', oldClass: 'UOldMover', oldModule: 'SpaceGame', oldHeader: 'Source/SpaceGame/../../evil.h' }];
    await expect(c.request('generate.plan', { target, files, replacements })).rejects.toMatchObject({ code: ErrorCode.PathOutsideProject });
  });

  it('schreibt nie außerhalb des Projekts', async () => {
    const c = client();
    await c.connect();
    const outside = (params: Parameters<typeof c.request<'generate.plan'>>[1]) => expect(c.request('generate.plan', params)).rejects.toMatchObject({ code: ErrorCode.PathOutsideProject });
    await outside({ target: { module: 'SpaceGame', folder: '../../..' }, files });
    await outside({ target: { module: 'SpaceGame', folder: '/tmp' }, files });
    await outside({ target, files: [{ path: '../../../evil.h', content: 'x', owner: 'tool' }] });
    await outside({ target: { module: 'Fremd', folder: '' }, files });
  });
});

describe('Binär-Frames wie vom WebSocket-Server in Unreal', () => {
  it('versteht der Client genauso wie Text', async () => {
    const other = mkdtempSync(join(tmpdir(), 'bcs-mock-bin-'));
    const binary = await startMockPlugin({ projectDir: other, workspace, port: 0, binaryFrames: true });
    try {
      const events: string[] = [];
      const c = client({ credentials: () => ({ port: binary.port, token: binary.token }), onEvent: (m) => events.push(m) });
      expect((await c.connect()).project).toBe('SpaceGame');
      expect((await c.request('workspace.getSnapshot', {})).workspace.blueprints.length).toBeGreaterThan(0);
      await expect(c.request('generate.apply', { planId: 'gibt es nicht' })).rejects.toMatchObject({ code: ErrorCode.PlanStale });
      binary.emit('workspace.changed', { changed: [] });
      await until(() => events.includes('workspace.changed'));
      c.close();
    } finally {
      await binary.close();
      rmSync(other, { recursive: true, force: true });
    }
  });
});

describe('Neustart des Editors (FR-E02)', () => {
  it('stößt Live Coding an, wenn das Plugin es kann', async () => {
    const c = client();
    await c.connect();
    expect(c.hello?.capabilities).toContain('liveCoding');
    expect(await c.request('editor.liveCoding', {})).toEqual({ started: true });
  });

  it('verbindet sich danach von selbst wieder, mit neuem Token', async () => {
    const seen: BridgeStatus[] = [];
    const events: string[] = [];
    const c = client({ onStatus: (s) => seen.push(s), onEvent: (m) => events.push(m) });
    await c.connect();
    const before = mock.token;
    expect(await c.request('editor.requestRestart', { reason: 'Test' })).toEqual({ accepted: true });
    await until(() => seen.includes('reconnecting'));
    await until(() => c.status === 'connected');
    expect(seen).toEqual(['connecting', 'connected', 'reconnecting', 'connected']);
    expect(events).toContain('editor.closing');
    expect(mock.token).not.toBe(before);
    expect((await c.request('workspace.getSnapshot', {})).workspace.project).toBe('SpaceGame');
  });

  it('gibt auf, wenn der Nutzer trennt', async () => {
    const c = client();
    await c.connect();
    c.close();
    expect(c.status).toBe('offline');
    await expect(c.request('session.ping', {})).rejects.toBeInstanceOf(BridgeError);
    await until(() => mock.clients === 0);
  });
});

describe('Zonen der Weltkarte', () => {
  const text = serializeZones({ ...emptyZones(), zones: [{ id: 'hafen', name: 'Hafen', side: 'enemy', polygons: [[[[8, 53], [9, 53], [9, 54]]]] }] });

  it('meldet, dass es noch keine gibt und ob ein Kartenpaket im Projekt liegt', async () => {
    const c = client();
    await c.connect();
    expect(c.hello?.capabilities).toContain('world.zones');
    const none = await c.request('world.loadZones', {});
    expect(valid('ZonesResult', none)).toEqual([]);
    expect(none).toEqual({ path: 'Content/WorldMap/WorldZones.json', content: null, map: false });
    mkdirSync(join(dir, 'Content', 'WorldMap'), { recursive: true });
    writeFileSync(join(dir, 'Content', 'WorldMap', 'World.bcsmap'), '');
    expect((await c.request('world.loadZones', {})).map).toBe(true);
  });

  it('speichert sie Byte für Byte und nimmt nichts anderes an', async () => {
    const c = client();
    await c.connect();
    const saved = await c.request('world.saveZones', { content: text });
    expect(valid('ProjectSaveResult', saved)).toEqual([]);
    expect(readFileSync(join(dir, 'Content', 'WorldMap', 'WorldZones.json'), 'utf8')).toBe(text);
    expect((await c.request('world.loadZones', {})).content).toBe(text);
    await expect(c.request('world.saveZones', { content: '{"format":"bcsproj"}' })).rejects.toMatchObject({ code: ErrorCode.InvalidParams });
    await expect(c.request('world.saveZones', { content: '{ kaputt' })).rejects.toMatchObject({ code: ErrorCode.InvalidParams });
  });

  it('gibt das Kartenpaket des Projekts stückweise heraus', async () => {
    const c = client();
    await c.connect();
    expect(c.hello?.capabilities).toContain('world.map');
    expect(await c.request('world.readMap', { ranges: [] })).toEqual({ size: 0, modified: 0, data: [] });
    const base = readFileSync(new URL('../../../world/world-base.bcsmap', import.meta.url));
    mkdirSync(join(dir, 'Content', 'WorldMap'), { recursive: true });
    writeFileSync(join(dir, 'Content', 'WorldMap', 'World.bcsmap'), base);
    const part = await c.request('world.readMap', { ranges: [{ at: 0, length: 8 }, { at: 100, length: 5 }] });
    expect(valid('MapReadResult', part)).toEqual([]);
    expect(part.size).toBe(base.length);
    expect(part.data.map((d) => Buffer.from(d, 'base64'))).toEqual([base.subarray(0, 8), base.subarray(100, 105)]);
    for (const range of [{ at: base.length - 1, length: 2 }, { at: 0, length: MAX_MAP_READ + 1 }]) {
      await expect(c.request('world.readMap', { ranges: [range] })).rejects.toMatchObject({ code: ErrorCode.InvalidParams });
    }

    const map = await StreamedMap.open({
      size: part.size,
      read: async (ranges) => (await c.request('world.readMap', { ranges })).data.map((d) => new Uint8Array(Buffer.from(d, 'base64'))),
    });
    const whole = new MapPack(new Uint8Array(base));
    expect(map.maxStage).toBe(whole.maxStage);
    const [found, same] = [map.lookup(6, 33, 20), whole.lookup(6, 33, 20)];
    expect(found.entry).toEqual(same.entry);
    expect(map.tile(found.entry!)).toBeUndefined();
    expect(map.pending).toBe(1);
    await new Promise<void>((done) => { map.onChange = done; });
    expect(map.pending).toBe(0);
    expect(map.tile(found.entry!)).toEqual(whole.tile(same.entry!));
  });
});
