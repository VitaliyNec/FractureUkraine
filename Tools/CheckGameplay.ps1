param(
    [string[]]$Modes=@('W','S','FixCapture','ModuleCapture'),
    [string]$EngineRoot="$env:USERPROFILE/Epic Games/UE_5.9"
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$editor="$EngineRoot/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
$tests=@{
    WalkCapture='WalkTest'; WheelCapture='WheelTest'; BoardCapture='BoardTest'; W='StartTest'; S='StartTest'; FixCapture='HullFixTest'; ModuleCapture='ModuleTest'
    Drive25Capture='DriveTest'; BTRCapture='BTRTest'; RamCapture='RamTest'; FootCapture='FootTest'
    RangeSmokeTest='RangeSmokeTest'; HuntCapture='HuntTest'; RideCapture='RideTest'
    KerbCapture='KerbTest'; IndustryCapture='IndustryTest'; StreetCapture='StreetTest'
}
foreach ($name in $Modes) {if (!$tests.ContainsKey($name)) {throw "Unknown test $name"}}
& "$PSScriptRoot/Run.ps1" -EngineRoot $EngineRoot -BuildOnly
foreach ($name in $Modes) {
    $flags=switch ($name) {'W' {'-StraightCapture'} 'S' {'-StraightCapture -ReverseProbe'} default {"-$name"}}
    $log="$root/Saved/Logs/Team-$name-$([guid]::NewGuid().ToString('N').Substring(0,8)).log"
    $argsUE="`"$root/FractureUkraine.uproject`" -game $flags -windowed -ResX=1100 -ResY=700 -unattended -RenderOffscreen -nop4 -NoLiveCoding -nosound -benchmark -fps=60 -abslog=`"$log`""
    $proc=Start-Process -FilePath $editor -ArgumentList $argsUE -WindowStyle Hidden -PassThru
    if (!$proc.WaitForExit(180000)) {throw "Timeout. Check PID $($proc.Id) and $log before retrying"}
    $tag=$tests[$name]
    $pass=Select-String -LiteralPath $log -SimpleMatch "$tag PASS"
    if ($proc.ExitCode -ne 0 -or !$pass -or (Select-String -LiteralPath $log -Pattern "$tag FAIL|Fatal error:|Assertion failed:" -Quiet)) {throw "Failed $name. Read $log"}
    if ($name -in 'W','S') {
        $measure=Select-String -LiteralPath $log -SimpleMatch 'StartProbe frame=300 '
        if (!$measure -or $measure.Line -notmatch 'key=1 travel=(-?[0-9.]+) lateral=([0-9.]+) yaw=([0-9.]+)') {throw "Missing measurements $log"}
        $sign=if($name -eq 'W'){1}else{-1}
        if ([double]$Matches[1]*$sign -le 250 -or [double]$Matches[2] -ge 2 -or [double]$Matches[3] -ge 0.1) {throw "Review trajectory and damage in $log"}
        $measure.Line
    }
    $pass.Line
    $log
}
