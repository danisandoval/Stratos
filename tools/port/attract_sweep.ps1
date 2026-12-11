# The attract demo's closed loop under several gain sets at once (D0007 decision 5; a development tool).
# Usage: tools\port\attract_sweep.ps1 -Out DIR -Sets "name=key=v,key=v" ["name2=..."] [-Exe PATH] [-Parallel N]
# Each set runs `stratos run --fields 10400 --tick 60` with STRATOS_ATTRACT_GAINS, logs DIR\<name>.tsv, and
# tools\port\attract_track.py summarises every log.
param(
    [Parameter(Mandatory = $true)][string]$Out,
    [Parameter(Mandatory = $true)][string[]]$Sets,
    [string]$Exe = "local\build\msvc-release\src\app\stratos.exe",
    [int]$Parallel = 6
)
$ErrorActionPreference = "Stop"
New-Item -ItemType Directory -Force $Out | Out-Null
$exePath = (Resolve-Path $Exe).Path
$outPath = (Resolve-Path $Out).Path
$running = @()
$logs = @()
foreach ($s in $Sets) {
    $eq = $s.IndexOf("=")
    $name = if ($eq -lt 0) { $s } else { $s.Substring(0, $eq) }
    $gains = if ($eq -lt 0) { "" } else { $s.Substring($eq + 1) }
    while (($running | Where-Object { -not $_.HasExited }).Count -ge $Parallel) { Start-Sleep -Milliseconds 500 }
    $log = Join-Path $outPath "$name.tsv"
    $logs += $log
    $env:STRATOS_ATTRACT_GAINS = $gains
    $env:STRATOS_ATTRACT_LOG = $log
    $running += Start-Process -PassThru -NoNewWindow -FilePath $exePath `
        -ArgumentList @("run", "--fields", "10400", "--tick", "60", "--out", (Join-Path $outPath "run_$name")) `
        -RedirectStandardOutput (Join-Path $outPath "$name.out")
}
Remove-Item Env:STRATOS_ATTRACT_GAINS, Env:STRATOS_ATTRACT_LOG
$running | ForEach-Object { $_.WaitForExit() }
py -I tools\port\attract_track.py --brief @logs
