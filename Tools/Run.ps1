param([string]$EngineRoot = "$env:ProgramFiles\Epic Games\UE_5.6", [switch]$BuildOnly)
$ErrorActionPreference = 'Stop'
$build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
$project = (Resolve-Path "$PSScriptRoot\..\FractureUkraine.uproject").Path
if (!(Test-Path -LiteralPath $build) -or !(Test-Path -LiteralPath $editor)) {
    throw "UE 5.6 not found at $EngineRoot. Pass -EngineRoot with the UE install folder."
}
& $build FractureUkraineEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }
if (!$BuildOnly) { & $editor $project -game -windowed -ResX=1440 -ResY=900 -log }
