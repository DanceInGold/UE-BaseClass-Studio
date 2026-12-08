/**
 * Gemeinsames für alle Skripte, die Unreal Engine aufrufen (Build-Matrix, Plugin-Build).
 * Läuft unter Windows, macOS und Linux (docs/adr/0006).
 */
import { spawn } from 'node:child_process';
import { createWriteStream, existsSync, mkdirSync } from 'node:fs';
import { dirname, join } from 'node:path';

export const ENGINE_VERSION = '5.8';

/** Was je Betriebssystem anders ist: Standardort der Engine, Skripte, Programme und Zielplattform. */
const PLATFORMS = {
  win32: {
    name: 'Windows',
    target: 'Win64',
    build: ['Engine', 'Build', 'BatchFiles', 'Build.bat'],
    uat: ['Engine', 'Build', 'BatchFiles', 'RunUAT.bat'],
    editorCmd: ['Engine', 'Binaries', 'Win64', 'UnrealEditor-Cmd.exe'],
    defaults: [`C:\\Program Files\\Epic Games\\UE_${ENGINE_VERSION}`],
  },
  darwin: {
    name: 'macOS',
    target: 'Mac',
    build: ['Engine', 'Build', 'BatchFiles', 'Mac', 'Build.sh'],
    uat: ['Engine', 'Build', 'BatchFiles', 'RunUAT.sh'],
    editorCmd: ['Engine', 'Binaries', 'Mac', 'UnrealEditor-Cmd'],
    defaults: [`/Users/Shared/Epic Games/UE_${ENGINE_VERSION}`],
  },
  linux: {
    name: 'Linux',
    target: 'Linux',
    build: ['Engine', 'Build', 'BatchFiles', 'Linux', 'Build.sh'],
    uat: ['Engine', 'Build', 'BatchFiles', 'RunUAT.sh'],
    editorCmd: ['Engine', 'Binaries', 'Linux', 'UnrealEditor-Cmd'],
    defaults: [],
  },
};

/** Fehler, den die Skripte als verständliche Meldung ausgeben, ohne Stacktrace. */
export class UnrealSetupError extends Error {}

/**
 * Sucht die Unreal-Installation: erst der ausdrücklich genannte Ordner, dann die Umgebungsvariable
 * UE_ROOT, dann der Standardort des Epic Games Launchers.
 *
 * @param {string | undefined} explicit Ordner von --engine
 * @param {string} hint Befehl, den die Fehlermeldung als Beispiel zeigt, z. B. "pnpm build:matrix"
 */
export function findEngine(explicit, hint) {
  const platform = PLATFORMS[process.platform];
  if (!platform) throw new UnrealSetupError(`Betriebssystem ${process.platform} wird nicht unterstützt.`);

  const candidates = [explicit, process.env.UE_ROOT, ...platform.defaults].filter(Boolean);
  const engineDir = candidates.find((dir) => existsSync(join(dir, ...platform.build)));
  if (!engineDir) {
    throw new UnrealSetupError(
      [
        `Unreal Engine ${ENGINE_VERSION} nicht gefunden (${platform.name}).`,
        candidates.length ? `Gesucht in:\n${candidates.map((c) => `  ${c}`).join('\n')}` : 'Kein Standardort für dieses Betriebssystem bekannt.',
        'Ordner der Installation angeben:',
        `  ${hint} --engine "<Ordner>"`,
        'oder die Umgebungsvariable UE_ROOT setzen.',
      ].join('\n'),
    );
  }
  return {
    engineDir,
    platformName: platform.name,
    /** Zielplattform für UnrealBuildTool und UAT: Win64, Mac oder Linux. */
    target: platform.target,
    buildScript: join(engineDir, ...platform.build),
    uatScript: join(engineDir, ...platform.uat),
    editorCmd: join(engineDir, ...platform.editorCmd),
  };
}

/**
 * Startet ein Skript oder Programm von Unreal, zeigt die Ausgabe und schreibt sie zusätzlich ins Log.
 *
 * @param {string} program Pfad zu .bat, .sh oder einem Programm
 * @param {string[]} args
 * @param {string} logFile
 * @returns {Promise<{ code: number, output: string }>}
 */
export function runLogged(program, args, logFile) {
  return new Promise((resolve, reject) => {
    const quote = (s) => `"${s}"`;
    let child;
    if (process.platform === 'win32' && /\.(bat|cmd)$/i.test(program)) {
      // .bat-Dateien startet Node unter Windows nur über cmd.exe.
      child = spawn('cmd.exe', ['/d', '/s', '/c', `"${[program, ...args].map(quote).join(' ')}"`], { windowsVerbatimArguments: true });
    } else if (/\.sh$/i.test(program)) {
      // Über bash, damit es auch klappt, wenn dem Skript das Ausführungsrecht fehlt.
      child = spawn('bash', [program, ...args]);
    } else {
      child = spawn(program, args);
    }
    mkdirSync(dirname(logFile), { recursive: true });
    const log = createWriteStream(logFile);
    let output = '';
    for (const stream of [child.stdout, child.stderr]) {
      stream.on('data', (chunk) => {
        process.stdout.write(chunk);
        log.write(chunk);
        output += chunk.toString();
      });
    }
    child.on('error', reject);
    child.on('close', (code) => log.end(() => resolve({ code: code ?? 1, output })));
  });
}
