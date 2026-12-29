# Project-local coordination. No changes to game files or Git index.
[CmdletBinding()]
param(
    [ValidateSet('Status','Start','Note','Review','Return','Accept','Stop')]
    [string]$Action='Status',
    [ValidateSet('Codex','Pi')][string]$By,
    [string]$Id, [string]$Summary, [string]$Scope, [string]$Checks, [string]$Next
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
if (!(Test-Path "$root/FractureUkraine.uproject")) {throw 'Wrong project'}
$path=Join-Path $root '.agent/TEAM.jsonl'
if ($Action -eq 'Status' -and !(Test-Path $path)) {Write-Output 'Idle';return}
$mode=if ($Action -eq 'Status') {'Open'} else {'OpenOrCreate'}
$access=if ($Action -eq 'Status') {'Read'} else {'ReadWrite'}
$stream=[IO.File]::Open($path,$mode,$access,[IO.FileShare]::None)
try {
    $utf=[Text.UTF8Encoding]::new($false,$true)
    $reader=[IO.StreamReader]::new($stream,$utf,$true,4096,$true)
    try {$raw=$reader.ReadToEnd()} finally {$reader.Dispose()}
    $lines=@($raw -split '\r?\n' | Where-Object {$_.Trim()})
    $last=$null
    if ($lines.Count) {$last=$lines[-1] | ConvertFrom-Json}
    if ($Action -eq 'Status') {
        if (!$last) {'Idle';return}
        $lines | Select-Object -Last 3
        return
    }
    if (!$By -or [string]::IsNullOrWhiteSpace($Summary)) {throw 'Provide -By and -Summary'}
    $idle=(!$last -or $last.action -in 'Accept','Stop')
    if ($Action -eq 'Start') {
        if (!$idle) {throw 'Task in progress. Read Status.'}
        if ([string]::IsNullOrWhiteSpace($Scope)) {throw 'Specify -Scope'}
        $Id=[guid]::NewGuid().ToString('N').Substring(0,12)
        $owner=$By
        $state='Active'
    } else {
        if ($idle -or $Id -ne $last.id) {throw 'No matching open task'}
        $Scope=$last.scope
        $owner=$last.owner
        $state=$last.state
        if ($Action -in 'Accept','Return') {
            if ($state -ne 'Review' -or $By -eq $owner) {throw 'Independent reviewer required'}
            if ([string]::IsNullOrWhiteSpace($Checks)) {throw 'Record independent checks'}
            if ($Action -eq 'Accept') {$state='Idle'} else {$state='Active'}
        } elseif ($Action -eq 'Stop') {
            if ($By -ne $owner) {throw 'Only the owner can stop a task'}
            $state='Idle'
        } elseif ($Action -eq 'Review') {
            if ($By -ne $owner -or $state -ne 'Active' -or [string]::IsNullOrWhiteSpace($Checks)) {throw 'Owner and checks required'}
            $state='Review'
        } elseif ($By -ne $owner) {throw 'Only the owner can add a note'}
        if ($Action -in 'Return','Stop','Review','Note' -and [string]::IsNullOrWhiteSpace($Next)) {throw 'Specify -Next'}
    }
    $entry=[ordered]@{utc=[datetime]::UtcNow.ToString('o');id=$Id;action=$Action;state=$state;owner=$owner;by=$By;scope=$Scope;summary=$Summary;checks=$Checks;next=$Next}
    $json=$entry|ConvertTo-Json -Compress
    $stream.Position=$stream.Length
    $prefix=if ($raw -and !$raw.EndsWith([char]10)) {[char]10} else {''}
    $bytes=$utf.GetBytes("$prefix$json"+[char]10)
    $stream.Write($bytes,0,$bytes.Length)
    $stream.Flush($true)
    $json
} finally {$stream.Dispose()}
