#!/usr/bin/env node
import { existsSync, readdirSync, writeFileSync, mkdirSync } from 'node:fs';
import { dirname, join, relative, resolve, sep } from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { loadCatalogFromDirs, readJson, writeFiles } from './node.js';
import { generateProject } from './generator.js';
import { buildMatrixProject } from './matrix.js';
import { createClass, classMultiplayer } from './rules.js';
import { createZip } from './zip.js';
import { needsRedirect, redirectLine, REDIRECT_INI, scriptPath, sourceCandidates } from './replace.js';
import { BASE_INFO } from './names.js';
import { markWritten, mergeProjects } from './status.js';
import { BASE_TYPES, type BaseType, type Catalog, type Issue, type Project, type Workspace } from './types.js';
import { TOOL_NAME, TOOL_VERSION } from './version.js';

const HELP = `${TOOL_NAME} ${TOOL_VERSION} - Kommandozeile

Aufruf: bcs <befehl> [optionen]

Befehle:
  validate                         Presets und Bausteine gegen Schema und Regeln prüfen
  list                             Presets und Bausteine auflisten
  new <preset> <Name> [--base T]   Projektdatei mit einer Klasse aus einem Preset ausgeben
      --out <datei>                In eine Datei schreiben statt auf die Konsole
  generate <projekt.bcsproj>       Code erzeugen
      --workspace <datei>          Workspace-Schnappschuss (für Quellen aus vorhandenem C++)
      --out <ordner>               Dateien schreiben (eigene Klassen werden nie überschrieben)
      --overwrite-edited           Auch erzeugte Dateien überschreiben, die von Hand geändert wurden
      --zip <datei>                Alles als ZIP speichern
      --no-project-file            Liegt --out in einem Unreal-Projekt, wird dort sonst die
                                   <Projekt>.bcsproj angelegt oder ergänzt (für die Projektübersicht der App)
  matrix --out <ordner>            Klassen für die Build-Testmatrix erzeugen
      --module <Name>              Modulname (Standard: BcsMatrix)

Allgemein:
  --presets <ordner>               Preset-Ordner, mehrfach möglich (Standard: presets/ im Repo)
  --json                           Ausgabe als JSON
  -h, --help                       Hilfe
`;

function findPresetsDir(): string {
  for (let dir = process.cwd(); ; dir = dirname(dir)) {
    const candidate = join(dir, 'presets', 'schema');
    if (existsSync(candidate)) return join(dir, 'presets');
    if (dirname(dir) === dir) break;
  }
  const here = dirname(fileURLToPath(import.meta.url));
  return resolve(here, '..', '..', '..', 'presets');
}

function printIssues(issues: Issue[]): void {
  for (const i of issues) {
    const where = [i.className, i.featureId].filter(Boolean).join(' / ');
    const tag = i.severity === 'error' ? 'FEHLER ' : i.severity === 'warning' ? 'WARNUNG' : 'INFO   ';
    console.error(`${tag} ${where ? `[${where}] ` : ''}${i.message}`);
  }
}

/** Sucht vom Ordner aufwärts die .uproject-Datei. */
function findUproject(start: string): string | null {
  for (let dir = resolve(start); ; dir = dirname(dir)) {
    if (existsSync(dir)) {
      const found = readdirSync(dir).filter((n) => n.toLowerCase().endsWith('.uproject'));
      if (found.length === 1) return join(dir, found[0]!);
    }
    if (dirname(dir) === dir) return null;
  }
}

/**
 * Legt die <Projekt>.bcsproj neben der .uproject an oder ergänzt sie um die eben erzeugten Klassen.
 * Andere Klassen in der Datei bleiben stehen. So findet die App später alles, was im Projekt liegt.
 */
function recordInProject(out: string, generated: Project): void {
  const uproject = findUproject(out);
  if (!uproject) return;
  const root = dirname(uproject);
  const parts = relative(root, resolve(out)).split(sep).filter(Boolean);
  if (parts[0] !== 'Source' || !parts[1]) {
    console.log(`Hinweis       ${out} liegt nicht unter Source/<Modul>/, die .bcsproj im Projekt bleibt unverändert.`);
    return;
  }
  if (parts[1] !== generated.module) {
    console.log(`Hinweis       Modul ${parts[1]} im Pfad passt nicht zum Modul ${generated.module} der Projektdatei, die .bcsproj im Projekt bleibt unverändert.`);
    return;
  }
  const folder = parts.slice(2).join('/');
  const file = join(root, uproject.slice(root.length + 1).replace(/\.uproject$/i, '.bcsproj'));
  const fromCli: Project = { ...generated, ...(folder ? { folder } : {}) };
  if (!folder) delete fromCli.folder;
  let merged: Project = fromCli;
  if (existsSync(file)) {
    const existing = readJson(file) as Project;
    if (existing.format !== 'bcsproj') {
      console.log(`Hinweis       ${file} ist kein Arbeitsstand und bleibt unverändert.`);
      return;
    }
    if ((existing.folder ?? '') !== folder) {
      console.log(`Hinweis       ${file} nutzt den Ordner "${existing.folder ?? ''}", --out zeigt auf "${folder}". Die .bcsproj bleibt unverändert.`);
      return;
    }
    const r = mergeProjects(existing, fromCli, 'replace');
    merged = r.project;
    const others = existing.classes.length - r.replaced.length;
    if (others > 0) console.log(`Arbeitsstand  ${others} weitere Klassen in der Datei bleiben stehen`);
  }
  writeFileSync(file, JSON.stringify(merged, null, 2) + '\n');
  console.log(`Arbeitsstand  ${file} (${merged.classes.length} Klassen)`);
}

function load(dirs: string[] | undefined): Catalog {
  const { catalog, issues } = loadCatalogFromDirs(dirs?.length ? dirs : [findPresetsDir()]);
  const errors = issues.filter((i) => i.severity === 'error');
  if (errors.length) {
    printIssues(errors);
    throw new ExitError(`Katalog ungültig (${errors.length} Fehler).`, 2);
  }
  return catalog;
}

class ExitError extends Error {
  constructor(message: string, public code: number) {
    super(message);
  }
}

function main(argv: string[]): number {
  const { values, positionals } = parseArgs({
    args: argv,
    allowPositionals: true,
    options: {
      presets: { type: 'string', multiple: true },
      workspace: { type: 'string' },
      out: { type: 'string' },
      zip: { type: 'string' },
      base: { type: 'string' },
      module: { type: 'string' },
      json: { type: 'boolean' },
      'overwrite-edited': { type: 'boolean' },
      'no-project-file': { type: 'boolean' },
      help: { type: 'boolean', short: 'h' },
    },
  });
  const [command, ...rest] = positionals;
  if (values.help || !command) {
    console.log(HELP);
    return command || values.help ? 0 : 1;
  }

  switch (command) {
    case 'validate': {
      const dirs = values.presets?.length ? values.presets : [findPresetsDir()];
      const { catalog, issues } = loadCatalogFromDirs(dirs);
      printIssues(issues);
      const errors = issues.filter((i) => i.severity === 'error').length;
      console.log(`${catalog.presets.length} Presets, ${catalog.features.length} Bausteine, ${errors} Fehler.`);
      return errors ? 1 : 0;
    }
    case 'list': {
      const catalog = load(values.presets);
      if (values.json) {
        console.log(JSON.stringify({ presets: catalog.presets, features: catalog.features.map((f) => ({ id: f.id, label: f.label, gruppe: f.gruppe })) }, null, 2));
        return 0;
      }
      for (const p of catalog.presets) {
        const spec = createClass(catalog, p.id);
        console.log(`${p.id.padEnd(8)} ${p.label.padEnd(12)} ${BASE_INFO[p.standardGrundtyp].label.padEnd(16)} MP: ${classMultiplayer(catalog, spec).status}`);
        console.log(`         Funktionen: ${p.funktionen.join(', ') || '(keine)'}`);
      }
      console.log('');
      for (const f of catalog.features) console.log(`${f.gruppe.padEnd(10)} ${f.id.padEnd(11)} ${f.label}`);
      return 0;
    }
    case 'new': {
      const [presetId, name] = rest;
      if (!presetId || !name) throw new ExitError('Aufruf: bcs new <preset> <Name> [--base Actor|Pawn|Character|ActorComponent|SceneComponent|UserWidget]', 1);
      const base = values.base as BaseType | undefined;
      if (base && !BASE_TYPES.includes(base)) throw new ExitError(`Unbekannter Grundtyp ${base}.`, 1);
      const catalog = load(values.presets);
      if (!catalog.presetById.has(presetId)) throw new ExitError(`Unbekanntes Preset ${presetId}.`, 1);
      const project: Project = { format: 'bcsproj', version: 1, module: values.module ?? 'MyGame', classes: [createClass(catalog, presetId, name, base)] };
      const json = JSON.stringify(project, null, 2) + '\n';
      if (values.out) {
        // Eigene Option statt Umleitung mit ">": Windows PowerShell 5 würde die Datei als UTF-16 schreiben.
        mkdirSync(dirname(resolve(values.out)), { recursive: true });
        writeFileSync(values.out, json);
        console.log(`geschrieben   ${values.out}`);
      } else {
        process.stdout.write(json);
      }
      return 0;
    }
    case 'generate': {
      const [file] = rest;
      if (!file) throw new ExitError('Aufruf: bcs generate <projekt.bcsproj> [--workspace datei] [--out ordner] [--overwrite-edited] [--zip datei]', 1);
      const catalog = load(values.presets);
      const project = readJson(file) as Project;
      const workspace = values.workspace ? (readJson(values.workspace) as Workspace) : undefined;
      const result = generateProject(catalog, project, workspace);
      printIssues(result.issues);
      if (values.out) {
        const report = writeFiles(values.out, result.files, { handEdited: values['overwrite-edited'] ? 'overwrite' : 'keep' });
        for (const p of report.written) console.log(`geschrieben   ${p}`);
        for (const p of report.skipped) console.log(`übersprungen  ${p} (gehört dir)`);
        for (const k of report.kept) {
          console.log(`behalten      ${k.path} (${k.reason === 'handEdited' ? 'von Hand geändert, mit --overwrite-edited überschreiben' : 'stammt nicht vom Tool'})`);
        }
        if (report.unchanged.length) console.log(`unverändert   ${report.unchanged.length} Dateien`);
        if (!values['no-project-file']) {
          const kept = new Set(report.kept.map((k) => k.path));
          const done = project.classes.map((c) => c.name).filter((n) => result.files.every((f) => f.className !== n || f.owner !== 'tool' || !kept.has(f.path)));
          recordInProject(values.out, { ...project, written: markWritten(project, result, done) });
        }
      }
      // Ersetzen verschiebt Dateien außerhalb des Zielordners und ändert die Config. Das macht nur das Plugin.
      for (const r of result.replacements) {
        console.log(`ersetzen      ${r.oldClass} durch ${r.newClass}: geht automatisch nur über App und Editor-Plugin. Von Hand:`);
        if (r.oldHeader) console.log(`              alte Dateien entfernen: ${[r.oldHeader, ...sourceCandidates(r.oldHeader).slice(0, 1)].join(', ')}`);
        if (needsRedirect(r)) console.log(`              in ${REDIRECT_INI} unter [CoreRedirects]: ${redirectLine(scriptPath(r.oldModule, r.oldClass), scriptPath(r.newModule, r.newClass))}`);
      }
      if (values.zip) {
        mkdirSync(dirname(resolve(values.zip)), { recursive: true });
        writeFileSync(values.zip, createZip(result.files.map((f) => ({ path: f.path, content: f.content }))));
        console.log(`ZIP           ${values.zip}`);
      }
      if (!values.out && !values.zip) {
        if (values.json) console.log(JSON.stringify(result, null, 2));
        else for (const f of result.files) console.log(`// ===== ${f.path} (${f.owner === 'tool' ? 'generiert' : 'gehört dir'})\n${f.content}`);
      }
      return result.issues.some((i) => i.severity === 'error') ? 1 : 0;
    }
    case 'matrix': {
      if (!values.out) throw new ExitError('Aufruf: bcs matrix --out <ordner> [--module Name]', 1);
      const catalog = load(values.presets);
      const project = buildMatrixProject(catalog, values.module ?? 'BcsMatrix');
      const result = generateProject(catalog, project);
      printIssues(result.issues.filter((i) => i.severity === 'error'));
      mkdirSync(values.out, { recursive: true });
      writeFileSync(join(values.out, 'matrix.bcsproj'), JSON.stringify(project, null, 2) + '\n');
      const report = writeFiles(values.out, result.files.map((f) => ({ ...f, owner: 'tool' as const })), { force: true });
      console.log(`${project.classes.length} Klassen, ${report.written.length} Dateien in ${values.out}`);
      return result.issues.some((i) => i.severity === 'error') ? 1 : 0;
    }
    default:
      throw new ExitError(`Unbekannter Befehl ${command}. bcs --help zeigt alle Befehle.`, 1);
  }
}

try {
  process.exitCode = main(process.argv.slice(2));
} catch (e) {
  if (e instanceof ExitError) {
    console.error(e.message);
    process.exitCode = e.code;
  } else {
    console.error(e instanceof Error ? e.message : e);
    process.exitCode = 3;
  }
}
