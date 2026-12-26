/**
 * Gemeinsames für alle Skripte, die Unreal Engine aufrufen (Build-Matrix, Plugin-Build, pnpm unreal).
 * Läuft unter Windows, macOS und Linux (docs/adr/0006).
 *
 * Die Desktop-App macht dasselbe in Rust (app/src-tauri/src/unreal.rs). Wer hier etwas an Pfaden oder
 * Argumenten ändert, zieht es dort nach.
 */
import { spawn, spawnSync } from 'node:child_process';
import { createWriteStream, existsSync, mkdirSync, readdirSync, readFileSync, statSync } from 'node:fs';
import { homedir } from 'node:os';
import { basename, dirname, join, resolve } from 'node:path';

export const ENGINE_VERSION = '5.8';

/** Was je Betriebssystem anders ist: Standardort der Engine, Skripte, Programme und Zielplattform. */
const PLATFORMS = {
  win32: {
    name: 'Windows',
    target: 'Win64',
    build: ['Engine', 'Build', 'BatchFiles', 'Build.bat'],
    uat: ['Engine', 'Build', 'BatchFiles', 'RunUAT.bat'],
    editor: ['Engine', 'Binaries', 'Win64', 'UnrealEditor.exe'],
    editorCmd: ['Engine', 'Binaries', 'Win64', 'UnrealEditor-Cmd.exe'],
    defaultDir: (version) => `C:\\Program Files\\Epic Games\\UE_${version}`,
    launcherList: () => join(process.env.PROGRAMDATA || 'C:\\ProgramData', 'Epic', 'UnrealEngineLauncher', 'LauncherInstalled.dat'),
    installIni: () => undefined,
  },
  darwin: {
    name: 'macOS',
    target: 'Mac',
    build: ['Engine', 'Build', 'BatchFiles', 'Mac', 'Build.sh'],
    uat: ['Engine', 'Build', 'BatchFiles', 'RunUAT.sh'],
    editor: ['Engine', 'Binaries', 'Mac', 'UnrealEditor.app', 'Contents', 'MacOS', 'UnrealEditor'],
    editorCmd: ['Engine', 'Binaries', 'Mac', 'UnrealEditor-Cmd'],
    defaultDir: (version) => `/Users/Shared/Epic Games/UE_${version}`,
    launcherList: () => join(homedir(), 'Library', 'Application Support', 'Epic', 'UnrealEngineLauncher', 'LauncherInstalled.dat'),
    installIni: () => join(homedir(), 'Library', 'Application Support', 'Epic', 'UnrealEngine', 'Install.ini'),
  },
  linux: {
    name: 'Linux',
    target: 'Linux',
    build: ['Engine', 'Build', 'BatchFiles', 'Linux', 'Build.sh'],
    uat: ['Engine', 'Build', 'BatchFiles', 'RunUAT.sh'],
    editor: ['Engine', 'Binaries', 'Linux', 'UnrealEditor'],
    editorCmd: ['Engine', 'Binaries', 'Linux', 'UnrealEditor-Cmd'],
    defaultDir: () => undefined,
    launcherList: () => undefined,
    installIni: () => join(homedir(), '.config', 'Epic', 'UnrealEngine', 'Install.ini'),
  },
};

/** Fehler, den die Skripte als verständliche Meldung ausgeben, ohne Stacktrace. */
export class UnrealSetupError extends Error {}

const readText = (file) => readFileSync(file, 'utf8').replace(/^\uFEFF/, '');

// ---- Projekt --------------------------------------------------------------------------------------

/** Findet die .uproject-Datei zu einem Projektordner oder prüft die angegebene Datei. */
export function findProjectFile(input) {
  const path = resolve(input);
  if (!existsSync(path)) throw new UnrealSetupError(`Projekt nicht gefunden: ${path}`);
  if (statSync(path).isFile()) {
    if (!path.toLowerCase().endsWith('.uproject')) throw new UnrealSetupError(`Keine .uproject-Datei: ${path}`);
    return path;
  }
  const projects = readdirSync(path).filter((name) => name.toLowerCase().endsWith('.uproject'));
  if (projects.length !== 1) {
    throw new UnrealSetupError(projects.length ? `Mehrere .uproject-Dateien in ${path}. Bitte die Datei selbst angeben.` : `Keine .uproject-Datei in ${path}.`);
  }
  return join(path, projects[0]);
}

/**
 * Liest, was die Skripte aus der .uproject brauchen: Name, Engine-Version und das Editor-Target.
 * `editorTarget` fehlt bei reinen Blueprint-Projekten, die haben nichts zu bauen.
 */
export function readProject(projectFile) {
  let json;
  try {
    json = JSON.parse(readText(projectFile));
  } catch (error) {
    throw new UnrealSetupError(`${projectFile} ist nicht lesbar: ${error.message}`);
  }
  const dir = dirname(projectFile);
  const name = basename(projectFile).replace(/\.uproject$/i, '');
  return { file: projectFile, dir, name, engineAssociation: typeof json.EngineAssociation === 'string' ? json.EngineAssociation : '', editorTarget: editorTarget(dir, name) };
}

/** Name des Editor-Targets aus `Source/*Editor.Target.cs`, sonst `<Projekt>Editor`, ohne Source-Ordner keiner. */
export function editorTarget(projectDir, projectName) {
  const source = join(projectDir, 'Source');
  if (!existsSync(source)) return undefined;
  const targets = readdirSync(source).filter((f) => /Editor\.Target\.cs$/i.test(f));
  const own = targets.find((f) => f.toLowerCase() === `${projectName.toLowerCase()}editor.target.cs`) ?? targets[0];
  return own ? own.replace(/\.Target\.cs$/i, '') : `${projectName}Editor`;
}

// ---- Engine ---------------------------------------------------------------------------------------

/** `LauncherInstalled.dat` des Epic Games Launchers: Version (z. B. "5.8") → Installationsordner. */
export function parseLauncherInstalled(text) {
  const out = new Map();
  try {
    for (const item of JSON.parse(text.replace(/^\uFEFF/, '')).InstallationList ?? []) {
      const m = /^UE_(\d+\.\d+)$/.exec(item.AppName ?? '');
      if (m && item.InstallLocation) out.set(m[1], item.InstallLocation);
    }
  } catch {
    // Datei kaputt: dann eben die Standardorte.
  }
  return out;
}

/** `Install.ini` (macOS, Linux): Abschnitt [Installations] mit `{GUID}=Ordner` selbst gebauter Engines. */
export function parseInstallIni(text) {
  const out = new Map();
  let inSection = false;
  for (const raw of text.replace(/^\uFEFF/, '').split(/\r?\n/)) {
    const line = raw.trim();
    if (line.startsWith('[')) inSection = line.toLowerCase() === '[installations]';
    else if (inSection && line.includes('=')) {
      const at = line.indexOf('=');
      out.set(line.slice(0, at).trim().toUpperCase(), line.slice(at + 1).trim());
    }
  }
  return out;
}

/** Ausgabe von `reg query "HKCU\Software\Epic Games\Unreal Engine\Builds"` (Windows): `{GUID}` → Ordner. */
export function parseRegQuery(text) {
  const out = new Map();
  for (const line of text.split(/\r?\n/)) {
    const m = /^\s+(\S+)\s+REG_SZ\s+(.+?)\s*$/.exec(line);
    if (m) out.set(m[1].toUpperCase(), m[2]);
  }
  return out;
}

/**
 * Orte, an denen die Engine für eine `EngineAssociation` liegen kann, in dieser Reihenfolge:
 * Launcher-Liste, Standardort. Bei einer GUID (selbst gebaute Engine) die Registry bzw. Install.ini.
 */
export function associationCandidates(association) {
  const platform = PLATFORMS[process.platform];
  if (!platform || !association) return [];
  const found = [];
  if (/^\d+\.\d+$/.test(association)) {
    const list = platform.launcherList();
    if (list && existsSync(list)) found.push(parseLauncherInstalled(readText(list)).get(association));
    found.push(platform.defaultDir(association));
  } else {
    const key = association.toUpperCase();
    if (process.platform === 'win32') {
      const r = spawnSync('reg', ['query', 'HKCU\\Software\\Epic Games\\Unreal Engine\\Builds'], { encoding: 'utf8' });
      if (r.status === 0) found.push(parseRegQuery(r.stdout).get(key));
    } else {
      const ini = platform.installIni();
      if (ini && existsSync(ini)) found.push(parseInstallIni(readText(ini)).get(key));
    }
  }
  return found.filter(Boolean);
}

/**
 * Sucht die Unreal-Installation: erst der ausdrücklich genannte Ordner, dann die Umgebungsvariable
 * UE_ROOT, dann die Engine aus der `EngineAssociation` des Projekts, dann der Standardort des Launchers.
 *
 * @param {string | undefined} explicit Ordner von --engine
 * @param {string} hint Befehl, den die Fehlermeldung als Beispiel zeigt, z. B. "pnpm build:matrix"
 * @param {{ association?: string }} [options]
 */
export function findEngine(explicit, hint, { association } = {}) {
  const platform = PLATFORMS[process.platform];
  if (!platform) throw new UnrealSetupError(`Betriebssystem ${process.platform} wird nicht unterstützt.`);

  const version = association && /^\d+\.\d+$/.test(association) ? association : ENGINE_VERSION;
  const candidates = [...new Set([explicit, process.env.UE_ROOT, ...associationCandidates(association), platform.defaultDir(ENGINE_VERSION)].filter(Boolean))];
  const engineDir = candidates.find((dir) => existsSync(join(dir, ...platform.build)));
  if (!engineDir) {
    throw new UnrealSetupError(
      [
        `Unreal Engine ${association && version !== association ? `(${association})` : version} nicht gefunden (${platform.name}).`,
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
    editor: join(engineDir, ...platform.editor),
    editorCmd: join(engineDir, ...platform.editorCmd),
  };
}

// ---- Aufrufe --------------------------------------------------------------------------------------

/** Argumente für UnrealBuildTool: Projektdateien für die IDE (Visual Studio, Xcode, Rider). */
export const projectFilesArgs = (projectFile) => ['-projectfiles', `-project=${projectFile}`, '-game', '-progress'];

/** Argumente für UnrealBuildTool: Editor-Target des Projekts bauen. */
export const buildArgs = (project, engine, config = 'Development') => [project.editorTarget, engine.target, config, `-Project=${project.file}`, '-WaitMutex', '-NoHotReloadFromIDE'];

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

/** Hat ein offener Editor den Build verhindert? Live Coding sperrt die Engine für alle Projekte, nicht nur für das eigene. */
export const blockedByLiveCoding = (output) => /Unable to build while Live Coding is active/i.test(output);

/** Startet den Editor mit dem Projekt, losgelöst vom Skript: Er läuft weiter, wenn das Skript endet. */
export function startEditor(engine, projectFile) {
  if (!existsSync(engine.editor)) throw new UnrealSetupError(`Editor nicht gefunden: ${engine.editor}`);
  const child = spawn(engine.editor, [projectFile], { detached: true, stdio: 'ignore', windowsHide: false });
  child.unref();
  return child.pid;
}
