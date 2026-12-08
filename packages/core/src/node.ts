/** Node-spezifische Helfer: Katalog und Dateien von der Platte. Nicht im Browser verwenden. */
import { readFileSync, readdirSync, statSync, existsSync, mkdirSync, writeFileSync } from 'node:fs';
import { join, relative, dirname, sep } from 'node:path';
import { loadCatalog, type CatalogFile, type CatalogSchemas, type LoadedCatalog } from './catalog.js';
import type { GeneratedFile } from './types.js';

function walk(dir: string, out: string[] = []): string[] {
  for (const name of readdirSync(dir).sort()) {
    const full = join(dir, name);
    if (statSync(full).isDirectory()) {
      if (name !== 'schema') walk(full, out);
    } else if (/\.(preset|baustein)\.json$/.test(name)) {
      out.push(full);
    }
  }
  return out;
}

export function readJson(path: string): unknown {
  try {
    // Windows-Editoren und PowerShell stellen gern eine Byte-Order-Mark voran, JSON.parse mag sie nicht.
    return JSON.parse(readFileSync(path, 'utf8').replace(/^\uFEFF/, ''));
  } catch (e) {
    throw new Error(`${path}: ${(e as Error).message}`);
  }
}

export function loadSchemas(presetsDir: string): CatalogSchemas {
  const dir = join(presetsDir, 'schema');
  return {
    common: readJson(join(dir, 'common.schema.json')) as object,
    preset: readJson(join(dir, 'preset.schema.json')) as object,
    baustein: readJson(join(dir, 'baustein.schema.json')) as object,
  };
}

/**
 * Lädt Presets und Bausteine aus einem oder mehreren Ordnern. Spätere Ordner überschreiben frühere
 * bei gleicher ID (mitgeliefert, dann Nutzer, dann Projekt). Das Schema kommt aus dem ersten Ordner.
 */
export function loadCatalogFromDirs(dirs: string[]): LoadedCatalog {
  const first = dirs[0];
  if (!first) throw new Error('Kein Preset-Ordner angegeben.');
  const files: CatalogFile[] = [];
  for (const dir of dirs) {
    for (const path of walk(dir)) {
      files.push({ name: relative(process.cwd(), path).split(sep).join('/'), data: readJson(path) });
    }
  }
  return loadCatalog(files, loadSchemas(first));
}

export interface WriteReport {
  written: string[];
  skipped: string[];
}

/** Schreibt erzeugte Dateien. Dateien des Nutzers werden nie überschrieben (FR-G02). */
export function writeFiles(outDir: string, files: GeneratedFile[]): WriteReport {
  const report: WriteReport = { written: [], skipped: [] };
  for (const f of files) {
    const target = join(outDir, ...f.path.split('/'));
    if (f.owner === 'user' && existsSync(target)) {
      report.skipped.push(f.path);
      continue;
    }
    mkdirSync(dirname(target), { recursive: true });
    writeFileSync(target, f.content);
    report.written.push(f.path);
  }
  return report;
}
