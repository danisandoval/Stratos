# D0007 check 6 as an ensemble: the automatic driver's Practice races (Desert, Forest, Mountain; one CPU car, 3 laps,
# time held) under 12 driver tunings, at one rate. One run is chaotic (a wall touch moves every lap after it); the
# mean over the tunings shows a rate's bias. Usage, at 30 and at 60 into two folders, then the compare:
#   tools\port\rate_ensemble.ps1 -Exe local\build\msvc-release\src\app\stratos.exe -Tick 30 -Out local\run\ens30
#   tools\port\rate_ensemble.ps1 -Exe local\build\msvc-release\src\app\stratos.exe -Tick 60 -Out local\run\ens60
#   py -I tools\port\rate_ensemble.py local\run\ens30 local\run\ens60
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [ValidateSet(30, 60)][int]$Tick = 30,
    [Parameter(Mandatory = $true)][string]$Out
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$watch = (& py -I "$root\tools\port\rate_laps.py" --watch).Trim()
$hold = '060AA006:2=3,060B0534:4=0x3C1D'
$tunings = @('hairpin=1', 'hairpin=1,vmax=1.1', 'hairpin=1,vmax=1.0,turn=0.4', 'hairpin=1,brake=1.3',
    'hairpin=1,brake=1.1,turn=0.4', 'hairpin=1.5,vmax=1.0,turn=0.3,lift=0.6', 'hairpin=1,offset=3',
    'hairpin=1,offset=-3', 'hairpin=1,offset=6', 'hairpin=1,offset=-6', 'hairpin=1,ahead=60',
    'hairpin=1,ahead=110,kp=1.0')
$races = @(
    @{ Name = 'pr_desert'; Input = 'rate_pr_desert.inp'; Fields = 22000 },
    @{ Name = 'pr_forest'; Input = 'rate_pr_forest.inp'; Fields = 26000 },
    @{ Name = 'pr_mountain'; Input = 'rate_pr_mountain.inp'; Fields = 26000 }
)
New-Item -ItemType Directory -Force $Out | Out-Null
# Six tunings at a time (18 processes).
for ($first = 0; $first -lt $tunings.Count; $first += 6) {
    $procs = @()
    for ($i = $first; $i -lt [Math]::Min($first + 6, $tunings.Count); $i++) {
        foreach ($r in $races) {
            $dir = Join-Path $Out "t$i`_$($r.Name)"
            $a = @('run', '--fields', $r.Fields, '--input', "$root\tools\oracle\inputs\$($r.Input)", '--autodrive',
                "$dir.inp", '--watch', $watch, '--hold', $hold, '--out', $dir, '--autodrive-tuning', $tunings[$i])
            if ($Tick -eq 60) { $a += @('--tick', '60') }
            $procs += Start-Process -FilePath $Exe -ArgumentList $a -WorkingDirectory $root -NoNewWindow -PassThru `
                -RedirectStandardOutput "$dir.txt" -RedirectStandardError "$dir.err"
        }
    }
    $procs | Wait-Process
}
