import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { describe, expect, it } from 'vitest';
import { BACKUP_ROOT, MAX_MAP_READ, REDIRECT_INI, WORLD_MAP_DIR, ZONES_FILE } from '@bcs/core';
import { DEFAULT_PORT, ErrorCode, EVENTS, METHODS, PROTOCOL_VERSION, SESSION_FILE } from '../src/index.js';

/**
 * Das Unreal-Plugin lässt sich in CI nicht bauen. Diese Tests lesen seine Quelltexte und prüfen, was sich
 * ohne Compiler prüfen lässt: dass Konstanten, Methoden und Feldnamen zum Protokoll passen.
 */
const pluginDir = fileURLToPath(new URL('../../../plugin/BaseClassStudio', import.meta.url));
const schema = JSON.parse(readFileSync(new URL('../schema/protocol.schema.json', import.meta.url), 'utf8')) as {
  $defs: Record<string, { required?: string[] }>;
};

function sources(dir: string): { path: string; text: string }[] {
  return readdirSync(dir, { withFileTypes: true }).flatMap((entry) => {
    const path = join(dir, entry.name);
    if (entry.isDirectory()) return sources(path);
    return /\.(h|cpp|cs)$/.test(entry.name) ? [{ path, text: readFileSync(path, 'utf8') }] : [];
  });
}

const files = sources(pluginDir);
const file = (name: string) => {
  const found = files.find((f) => f.path.endsWith(name));
  if (!found) throw new Error(`${name} fehlt im Plugin`);
  return found.text;
};
const server = file('BcsBridgeServer.cpp');
const scan = file('BcsWorkspaceScan.cpp');
const all = (text: string, pattern: RegExp) => [...text.matchAll(pattern)].map((m) => m[1]!);

describe('Quelltexte des Unreal-Plugins', () => {
  it('sind reines ASCII mit LF als Zeilenende', () => {
    expect(files.length).toBeGreaterThan(8);
    for (const f of files) {
      // Umlaute stehen als \uXXXX: MSVC liest Dateien ohne BOM sonst in der Codepage des Rechners.
      expect(/[^\x00-\x7F]/.test(f.text), `${f.path} enthält Zeichen außerhalb von ASCII`).toBe(false);
      expect(f.text.includes('\r'), `${f.path} enthält CRLF`).toBe(false);
    }
  });

  it('kennen dieselbe Protokollversion, denselben Port und dieselbe Sitzungsdatei', () => {
    expect(server).toContain(`const int32 ProtocolVersion = ${PROTOCOL_VERSION};`);
    expect(server).toContain(`const int32 DefaultPort = ${DEFAULT_PORT};`);
    const [, folder, name] = SESSION_FILE.split('/');
    expect(server).toContain(`TEXT("${folder}"), TEXT("${name}")`);
  });

  it('nutzen die Fehlercodes des Protokolls', () => {
    const codes = Object.fromEntries([...server.matchAll(/const int32 Err(\w+) = (-?\d+);/g)].map((m) => [m[1]!, Number(m[2])]));
    expect(codes).toEqual({
      Parse: ErrorCode.ParseError,
      InvalidRequest: ErrorCode.InvalidRequest,
      MethodNotFound: ErrorCode.MethodNotFound,
      InvalidParams: ErrorCode.InvalidParams,
      Internal: ErrorCode.InternalError,
      NotAuthenticated: ErrorCode.NotAuthenticated,
      IncompatibleProtocol: ErrorCode.IncompatibleProtocol,
      PlanStale: ErrorCode.PlanStale,
      PathOutsideProject: ErrorCode.PathOutsideProject,
      EditorBusy: ErrorCode.EditorBusy,
    });
  });

  it('beantworten jede Methode von Protokollversion 1 und keine unbekannte', () => {
    expect(all(server, /Method == TEXT\("([^"]+)"\)/g).sort()).toEqual([...METHODS].sort());
  });

  it('senden nur Events, die das Protokoll kennt', () => {
    const sent = all(server, /Broadcast\(TEXT\("([^"]+)"\)/g);
    expect(sent.length).toBeGreaterThan(0);
    for (const event of sent) expect(EVENTS).toContain(event);
  });

  it('melden nur Fähigkeiten, die es gibt', () => {
    const line = /TArray<FString> Capabilities = \{([^}]*)\}/.exec(server)?.[1] ?? '';
    expect(all(line, /TEXT\("([^"]+)"\)/g)).toEqual(['workspace.fast', 'generate', 'restart', 'project.store', 'generate.replace', 'world.zones', 'world.map']);
    // Live Coding nur, wo Unreal es mitbaut (Windows).
    expect(server).toMatch(/#if WITH_LIVE_CODING\s+Capabilities\.Add\(TEXT\("liveCoding"\)\);\s+#endif/);
  });

  it('füllen jedes Pflichtfeld der Antworten', () => {
    const expectFields = (text: string, def: string) => {
      for (const field of schema.$defs[def]!.required ?? []) {
        expect(text, `${def}.${field} fehlt`).toMatch(new RegExp(`Set\\w+Field\\(TEXT\\("${field}"\\)`));
      }
    };
    for (const def of ['SessionFile', 'HelloResult', 'PingResult', 'SnapshotResult', 'Progress', 'PlanResult', 'ApplyResult', 'RestartResult', 'LiveCodingResult', 'ProjectFile', 'ProjectSaveResult', 'ZonesResult', 'MapReadResult', 'WorkspaceChanged', 'EditorClosing']) {
      expectFields(server, def);
    }
    for (const def of ['Workspace', 'Blueprint', 'CppClass']) expectFields(scan, def);
  });

  it('legen die Zonen dorthin, wo Generator und Spiel sie suchen', () => {
    expect(server).toContain(`TEXT("${WORLD_MAP_DIR}/${ZONES_FILE}")`);
    expect(server).toContain(`TEXT("${WORLD_MAP_DIR}")`);
    expect(server).toContain(`const int64 MaxMapRead = ${MAX_MAP_READ / 1024 / 1024} * 1024 * 1024;`);
  });

  it('schreiben beim Plan dieselben Arten und Gründe wie der Generator', () => {
    for (const kind of ['createFile', 'overwriteFile', 'skipFile', 'removeFile', 'addRedirect']) expect(server).toContain(`TEXT("${kind}")`);
    for (const field of ['backup', 'from', 'to', 'removed']) expect(server).toContain(`TEXT("${field}")`);
    for (const field of ['newClass', 'newModule', 'oldClass', 'oldModule', 'oldHeader']) expect(server).toContain(`TEXT("${field}")`);
    const plan = file('BcsFilePlan.cpp');
    for (const reason of ['userOwned', 'unchanged', 'handEdited', 'foreign']) expect(plan).toContain(`TEXT("${reason}")`);
    // Ersetzen: derselbe Ordner für die Sicherung und dieselbe Config wie packages/core/src/replace.ts.
    expect(plan).toContain(`TEXT("${BACKUP_ROOT}/%s")`);
    expect(plan).toContain(`TEXT("${REDIRECT_INI}")`);
    expect(scan).toContain('TEXT("bcsOwned")');
    expect(scan).toContain('TEXT("header")');
  });
});
