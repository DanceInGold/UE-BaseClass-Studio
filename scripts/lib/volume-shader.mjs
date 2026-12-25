/**
 * Passt die Shader von Unreal 5.8 so an, dass Volumen (VDB, Heterogeneous Volume) auch weit weg vom
 * Weltursprung sauber aussehen. Läuft unter Windows, macOS und Linux (docs/adr/0006).
 *
 * Unreal rechnet die Strahlen durch ein Volumen mit absoluten Weltpositionen und einfacher Genauigkeit.
 * Hier werden einzelne Zeilen ersetzt, damit sie relativ zur Kamera laufen. Der eigene Teil steht in
 * scripts/shaders/BcsVolumeFarOrigin.ush und wird daneben kopiert.
 *
 * Passt eine Stelle nicht, weil Epic die Shader geändert hat, wird gar nichts geschrieben.
 */
import { copyFileSync, existsSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { UnrealSetupError } from './unreal.mjs';

/** Steht in der ersten Zeile jeder geänderten Datei. Bei jeder Änderung an EDITS oder der .ush hochzählen. */
export const PATCH_VERSION = 1;
export const MARKER = '// BCS-PATCH volume-far-origin';
export const BACKUP_SUFFIX = '.bcs-original';
export const HELPER = 'BcsVolumeFarOrigin.ush';

const helperSource = join(dirname(fileURLToPath(import.meta.url)), '..', 'shaders', HELPER);
const include = `#include "${HELPER}"\n`;
const define = '#define BCS_HV_TRANSLATED_WORLD 1\n';

/** Ganze Zeilen in Dateien, die auch andere Shader einbinden: Für diese bleibt der Weg von Epic erhalten. */
const swapLine = (line, own, count = 1) => ({ line, own, count });

/** Beide Dateien mit Einstiegspunkten haben dieselben Hilfsfunktionen. */
const COMMON = [
  { find: 'float3 LocalBoundsExtent;\nint PrimitiveId;\n', replace: `float3 LocalBoundsExtent;\nint PrimitiveId;\n${include}` },
  {
    find: '\treturn GetPrimitiveData(Parameters, LocalToWorld, WorldToLocal, LocalBoundsOrigin, LocalBoundsExtent);',
    replace: '\treturn BcsWithExactTransforms(GetPrimitiveData(Parameters, LocalToWorld, WorldToLocal, LocalBoundsOrigin, LocalBoundsExtent));',
    count: 2,
  },
  { find: '\treturn LocalToWorld;', replace: '\treturn BcsLocalToTranslatedWorld;' },
  { find: '\treturn WorldToLocal;', replace: '\treturn BcsTranslatedWorldToLocal;' },
  { find: 'AbsoluteWorldPosition = DFPromote(WorldPosition);', replace: 'AbsoluteWorldPosition = BcsToAbsoluteWorld(WorldPosition);' },
  { find: 'AbsoluteWorldPosition = WSPromote(WorldPosition);', replace: 'AbsoluteWorldPosition = DFToWS(BcsToAbsoluteWorld(WorldPosition));' },
  { find: 'WSPromote(GetLocalToWorld())', replace: 'DFToWS(BcsGetLocalToWorld())' },
  {
    find: '\tVolumeSampleContext.MaterialParameters.LWCData.WorldToLocal = WSPromoteInverse(GetWorldToLocal());\n',
    replace: ['WorldToLocal = DFToWS(BcsGetWorldToLocal())', 'InstanceToWorld = DFToWS(BcsGetLocalToWorld())', 'WorldToInstance = DFToWS(BcsGetWorldToLocal())']
      .map((set) => `\tVolumeSampleContext.MaterialParameters.LWCData.${set};\n`)
      .join(''),
  },
];

/** Datei → Ersetzungen. `count` ist die Anzahl der Stellen, die es genau geben muss (Standard 1). */
export const EDITS = {
  'HeterogeneousVolumesLiveShadingPipeline.usf': [
    { find: '#include "HeterogeneousVolumesSparseVoxelUtils.ush"\n', replace: `${define}#include "HeterogeneousVolumesSparseVoxelUtils.ush"\n` },
    ...COMMON,
    { find: '\tfloat3 VoxelIndex = DispatchThreadId + VoxelMin;\n', replace: '\tBcsInitVolumeTransforms();\n\tfloat3 VoxelIndex = DispatchThreadId + VoxelMin;\n' },
    { find: '\tfloat3 WorldRayOrigin = DFHackToFloat(DFFastSubtract(GetTranslatedWorldCameraPosFromView(ViewPixelCoord + ScreenJitter), PrimaryView.PreViewTranslation));', replace: '\tBcsInitVolumeTransforms();\n\tfloat3 WorldRayOrigin = GetTranslatedWorldCameraPosFromView(ViewPixelCoord + ScreenJitter);' },
    ...['', ' + float2(1.0, 0.0)', ' + float2(0.0, 1.0)'].map((offset) => ({
      find: `DFHackToFloat(SvPositionToWorld(float4(ViewPixelCoord + ScreenJitter${offset}, DeviceZ, 1)))`,
      replace: `SvPositionToTranslatedWorld(float4(ViewPixelCoord + ScreenJitter${offset}, DeviceZ, 1))`,
    })),
    { find: ', 1.0), WorldToLocal).xyz', replace: ', 1.0), GetWorldToLocal()).xyz', count: 4 },
    { find: 'float3 TranslatedWorldPosition = DFFastToTranslatedWorld(WorldRayOrigin, PrimaryView.PreViewTranslation);', replace: 'float3 TranslatedWorldPosition = WorldRayOrigin;' },
    { find: 'float3 TranslatedWorldPosition = DFHackToFloat(DFFastAdd(WorldPosition, PrimaryView.PreViewTranslation));', replace: 'float3 TranslatedWorldPosition = WorldPosition;' },
  ],
  'HeterogeneousVolumesLiveShadingShadows.usf': [
    { find: '#include "../Common.ush"\n', replace: `${define}#include "../Common.ush"\n` },
    ...COMMON,
    { find: '\tfloat3 WorldRayOrigin = DFFastSubtractDemote(LightRayStart, PrimaryView.PreViewTranslation);', replace: '\tBcsInitVolumeTransforms();\n\tfloat3 WorldRayOrigin = LightRayStart;' },
    { find: 'float3 WorldRayEnd = DFFastSubtractDemote(LightRayEnd, PrimaryView.PreViewTranslation);', replace: 'float3 WorldRayEnd = LightRayEnd;' },
    { find: ', 1.0), WorldToLocal).xyz', replace: ', 1.0), GetWorldToLocal()).xyz', count: 2 },
  ],
  'HeterogeneousVolumesRayMarchingUtils.ush': [
    swapLine('float3 TranslatedWorldPosition = DFFastAddDemote(WorldRayOrigin, PrimaryView.PreViewTranslation);', 'float3 TranslatedWorldPosition = WorldRayOrigin;', 2),
    swapLine('float3 TranslatedWorldPosition = DFFastToTranslatedWorld(WorldPosition, PrimaryView.PreViewTranslation);', 'float3 TranslatedWorldPosition = WorldPosition;'),
    swapLine(
      'FTwoBandSHVectorRGB TranslucencyGISH = GetTranslucencyGIVolumeLighting(DFPromote(WorldPosition), PrimaryView.WorldToClip, true);',
      'FTwoBandSHVectorRGB TranslucencyGISH = GetTranslucencyGIVolumeLighting(BcsToAbsoluteWorld(WorldPosition), PrimaryView.WorldToClip, true);',
      2,
    ),
    swapLine(
      'float3 VolumeUV = ComputeVolumeUV_DEPRECATED(WorldPosition, DFHackToFloat(PrimaryView.WorldToClip));',
      'float3 VolumeUV = ComputeVolumeUVFromTranslatedPos(WorldPosition, PrimaryView.TranslatedWorldToClip);',
      2,
    ),
  ],
  'HeterogeneousVolumesTracingUtils.ush': [
    swapLine('float3 TranslatedWorldPos = DFHackToFloat(DFFastAdd(WorldPos, PrimaryView.PreViewTranslation));', 'float3 TranslatedWorldPos = WorldPos;'),
  ],
};

export const shaderDir = (engineDir) => join(engineDir, 'Engine', 'Shaders', 'Private', 'HeterogeneousVolumes');

/** Ersetzt die Stellen einer Datei. Zeilenenden bleiben, wie sie sind. Wirft, wenn eine Stelle nicht passt. */
export function patchText(name, original) {
  const crlf = original.includes('\r\n');
  let text = original.replaceAll('\r\n', '\n');
  for (const { find, replace, line, own, count: expected = 1 } of EDITS[name]) {
    const lines = text.split('\n');
    const found = line ? lines.filter((l) => l.trim() === line).length : text.split(find).length - 1;
    if (found !== expected) throw new UnrealSetupError(`${name}: Stelle ${found} statt ${expected} Mal gefunden:\n  ${(line ?? find).trim().split('\n')[0]}`);
    text = line
      ? lines.flatMap((l) => (l.trim() === line ? ['#ifdef BCS_HV_TRANSLATED_WORLD', l.replace(line, () => own), '#else', l, '#endif'] : [l])).join('\n')
      : text.replaceAll(find, () => replace);
  }
  text = `${MARKER} v${PATCH_VERSION}\n${text}`;
  return crlf ? text.replaceAll('\n', '\r\n') : text;
}

/** Version der Anpassung in einer Datei, 0 = Original von Epic. */
const patchedVersion = (text) => (text.startsWith(MARKER) ? Number(/ v(\d+)/.exec(text.slice(MARKER.length))?.[1] ?? 0) : 0);

function readShaders(engineDir) {
  const dir = shaderDir(engineDir);
  return Object.keys(EDITS).map((name) => {
    const file = join(dir, name);
    if (!existsSync(file)) throw new UnrealSetupError(`Shader nicht gefunden: ${file}`);
    const text = readFileSync(file, 'utf8');
    return { name, file, backup: file + BACKUP_SUFFIX, text, version: patchedVersion(text) };
  });
}

/** Originaltext einer Datei: sie selbst, wenn sie nicht angepasst ist, sonst die Sicherung. */
function originalText(shader) {
  if (!shader.version) return shader.text;
  if (!existsSync(shader.backup)) throw new UnrealSetupError(`Sicherung fehlt: ${shader.backup}\nIm Epic Games Launcher die Engine über "Überprüfen" wiederherstellen.`);
  return readFileSync(shader.backup, 'utf8');
}

/** `original`, `applied`, `outdated` (ältere Anpassung) oder `partial` (z. B. nach einem Update der Engine). */
export function volumeShaderStatus(engineDir) {
  const versions = readShaders(engineDir).map((s) => s.version);
  if (versions.every((v) => v === 0)) return 'original';
  const helper = join(shaderDir(engineDir), HELPER);
  if (versions.some((v) => v === 0) || !existsSync(helper)) return 'partial';
  return versions.every((v) => v === PATCH_VERSION) && readFileSync(helper, 'utf8') === readFileSync(helperSource, 'utf8') ? 'applied' : 'outdated';
}

/** Prüft erst alle Dateien und schreibt dann. Gibt die geänderten Dateien zurück. */
export function applyVolumeShader(engineDir) {
  const planned = readShaders(engineDir).map((shader) => {
    const original = originalText(shader);
    return { ...shader, original, patched: patchText(shader.name, original) };
  });
  for (const { backup, original } of planned) writeFileSync(backup, original, 'utf8');
  copyFileSync(helperSource, join(shaderDir(engineDir), HELPER));
  for (const { file, patched } of planned) writeFileSync(file, patched, 'utf8');
  return planned.map((p) => p.file);
}

/** Stellt die Dateien von Epic wieder her und räumt Sicherungen und die eigene Datei weg. */
export function restoreVolumeShader(engineDir) {
  const planned = readShaders(engineDir).map((shader) => ({ ...shader, original: originalText(shader) }));
  const changed = planned.filter((p) => p.version);
  for (const { file, original } of changed) writeFileSync(file, original, 'utf8');
  for (const { backup } of planned) rmSync(backup, { force: true });
  rmSync(join(shaderDir(engineDir), HELPER), { force: true });
  return changed.map((p) => p.file);
}
