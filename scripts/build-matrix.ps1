<#
.SYNOPSIS
  Build-Testmatrix (NFR-01): erzeugt alle Kombinationen und baut sie mit Unreal Engine.

.DESCRIPTION
  1. Baut @bcs/core und erzeugt mit "bcs matrix" alle Klassen der Testmatrix nach
     tests/matrix/Source/BcsMatrix/Matrix.
  2. Baut das Editor-Target von tests/matrix/BcsMatrix.uproject mit UnrealBuildTool.
  3. Schlägt fehl bei Compiler-Fehlern und bei Warnungen aus den erzeugten Dateien.

.PARAMETER EngineDir
  Ordner der Unreal-Installation, z. B. "C:\Program Files\Epic Games\UE_5.8".
  Standard: Umgebungsvariable UE_ROOT.

.EXAMPLE
  ./scripts/build-matrix.ps1 -EngineDir "C:\Program Files\Epic Games\UE_5.8"
#>
param(
  [string]$EngineDir = $env:UE_ROOT,
  [string]$Configuration = "Development"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root "tests/matrix/BcsMatrix.uproject"
$OutDir = Join-Path $Root "tests/matrix/Source/BcsMatrix/Matrix"

if (-not $EngineDir) { throw "EngineDir fehlt. -EngineDir angeben oder UE_ROOT setzen." }
$BuildBat = Join-Path $EngineDir "Engine/Build/BatchFiles/Build.bat"
if (-not (Test-Path $BuildBat)) { throw "Build.bat nicht gefunden: $BuildBat" }

Write-Host "== Generator bauen"
Push-Location $Root
pnpm --filter @bcs/core build
if ($LASTEXITCODE -ne 0) { throw "Build von @bcs/core fehlgeschlagen." }

Write-Host "== Matrix erzeugen"
if (Test-Path $OutDir) { Remove-Item -Recurse -Force $OutDir }
node packages/core/dist/cli.js matrix --out $OutDir --module BcsMatrix
if ($LASTEXITCODE -ne 0) { throw "Generator meldet Fehler." }
Pop-Location

Write-Host "== Unreal-Build ($Configuration)"
$Log = Join-Path $Root "tests/matrix/build.log"
& $BuildBat BcsMatrixEditor Win64 $Configuration "-Project=$Project" -WaitMutex -NoHotReload 2>&1 | Tee-Object -FilePath $Log
$BuildExit = $LASTEXITCODE

$Warnings = Select-String -Path $Log -Pattern "Matrix[\\/].*: warning" | ForEach-Object { $_.Line }
if ($Warnings) {
  Write-Host "`n== Warnungen in erzeugtem Code:" -ForegroundColor Yellow
  $Warnings | ForEach-Object { Write-Host $_ }
}
if ($BuildExit -ne 0) { throw "Unreal-Build fehlgeschlagen (Exit $BuildExit). Log: $Log" }
if ($Warnings) { throw "Build erfolgreich, aber mit Warnungen im erzeugten Code." }
Write-Host "`nAlle Kombinationen bauen ohne Fehler und Warnungen." -ForegroundColor Green
