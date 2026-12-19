param([string]$EngineRoot = "$env:USERPROFILE\Epic Games\UE_5.9", [switch]$BuildOnly, [switch]$SmokeTest)
$ErrorActionPreference = 'Stop'
$build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe'
$project = (Resolve-Path "$PSScriptRoot\..\FractureUkraine.uproject").Path
if (!(Test-Path -LiteralPath $build) -or !(Test-Path -LiteralPath $editor)) {
    throw "UE 5.9 not found at $EngineRoot. Pass -EngineRoot with the UE install folder."
}
& $build FractureUkraineEditor Win64 Development "-Project=$project" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)" }
if ($SmokeTest) {
    $cmd = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    & $cmd $project -game -nullrhi -nosound -unattended -nop4 -nosplash -NoLiveCoding -RangeSmokeTest
    $log = Join-Path $PSScriptRoot '..\Saved\Logs\FractureUkraine.log'
    if ($LASTEXITCODE -ne 0 -or !(Select-String -LiteralPath $log -SimpleMatch 'RangeSmokeTest PASS' -Quiet)) {
        throw "Range test failed. Check $log"
    }
    Select-String -LiteralPath $log -SimpleMatch 'RangeSmokeTest PASS' | ForEach-Object { $_.Line }
}
elseif (!$BuildOnly) { & $editor $project -game -windowed -ResX=1440 -ResY=900 -log }
