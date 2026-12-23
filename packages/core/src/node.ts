/** Node-spezifische Helfer: Katalog und Dateien von der Platte. Nicht im Browser verwenden. */
import { readFileSync, readdirSync, statSync, existsSync, mkdirSync, writeFileSync } from 'node:fs';
import { join, relative, dirname, sep } from 'node:path';
import { loadCatalog, type CatalogFile, type CatalogSchemas, type LoadedCatalog } from './catalog.js';
import { planAt, type SkipReason } from './plan.js';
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
  /** Eigene Klassen des Nutzers, die schon existieren. */
  skipped: string[];
  /** Erzeugte Dateien, die von Hand geändert wurden, und fremde Dateien am Zielort. Bleiben, wie sie sind. */
  kept: { path: string; reason: SkipReason }[];
  unchanged: string[];
}

export interface WriteOptions {
  /** Von Hand geänderte Dateien des Tools überschreiben. Standard: behalten (FR-G06). */
  handEdited?: 'keep' | 'overwrite';
  /** Alles schreiben, ohne zu prüfen. Nur für Testdaten wie die Build-Matrix. */
  force?: boolean;
}

/** Schreibt erzeugte Dateien. Dateien des Nutzers werden nie überschrieben (FR-G02). */
export function writeFiles(outDir: string, files: GeneratedFile[], options: WriteOptions = {}): WriteReport {
  const report: WriteReport = { written: [], skipped: [], kept: [], unchanged: [] };
  const abs = (path: string) => join(outDir, ...path.split('/'));
  const write = (file: GeneratedFile) => {
    const target = abs(file.path);
    mkdirSync(dirname(target), { recursive: true });
    writeFileSync(target, file.content);
    report.written.push(file.path);
  };
  if (options.force) {
    files.forEach(write);
    return report;
  }
  const plan = planAt(files, (path) => (existsSync(abs(path)) ? readFileSync(abs(path), 'utf8') : undefined), { handEdited: options.handEdited ?? 'keep' });
  for (const action of plan.actions) {
    if (action.kind !== 'skipFile') write(files.find((f) => f.path === action.path)!);
    else if (action.reason === 'userOwned') report.skipped.push(action.path);
    else if (action.reason === 'unchanged') report.unchanged.push(action.path);
    else report.kept.push({ path: action.path, reason: action.reason });
  }
  return report;
}

/** Pipeline der Seekarte, siehe scripts/world-map.mjs. */
export { buildParts, buildPyramid, joinParts, LAND_VERSION, listParts, splitStage, clipPolygons, prepareRing, type BuildOptions, type BuiltPart, type DetailArea, type MapPart, type Polygon } from './world/tiler.js';
export { prepareWaterways, subtractWater, WATER_VERSION, type WaterwayFile, type Waterways } from './world/waterways.js';
export { indexShapefile, readIndexed, readLand, readGeoJsonLand, readShapefile, weighTiles, type GeoBounds } from './world/sources.js';
export {
  COARSE_HEIGHTS, FINE_HEIGHTS, HEIGHTS_VERSION, decodeHeightTile, decodeRgbPng, SOURCE_SIZE, decodeTerrarium, encodeHeightTile, heightSourceTiles, heightSourceZoom, heightTilesFor, makeHeightTile, unpackHeightTile,
  type HeightPrecision, type HeightSource, type HeightTile,
} from './world/heights.js';
