# D0007 step 6: the automatic driver's 2-player races (player 1 driven; player 2 left on the grid, or driven too with
# -BothPlayers, run --autodrive-p2) under 12 driver tunings, at one rate. Usage, at 30 and at 60, then the compare:
#   tools\port\rate_battle.ps1 -Exe local\build\msvc-release\src\app\stratos.exe -Tick 30 -Out local\run\bat30
#   tools\port\rate_battle.ps1 -Exe local\build\msvc-release\src\app\stratos.exe -Tick 60 -Out local\run\bat60
#   py -I tools\port\rate_battle.py --ensemble local\run\bat30 local\run\bat60
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [ValidateSet(30, 60)][int]$Tick = 30,
    [Parameter(Mandatory = $true)][string]$Out,
    [switch]$BothPlayers
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$tunings = @('hairpin=1', 'hairpin=1,vmax=1.1', 'hairpin=1,vmax=1.0,turn=0.4', 'hairpin=1,brake=1.3',
    'hairpin=1,brake=1.1,turn=0.4', 'hairpin=1.5,vmax=1.0,turn=0.3,lift=0.6', 'hairpin=1,offset=3',
    'hairpin=1,offset=-3', 'hairpin=1,offset=6', 'hairpin=1,offset=-6', 'hairpin=1,ahead=60',
    'hairpin=1,ahead=110,kp=1.0')
New-Item -ItemType Directory -Force $Out | Out-Null
for ($first = 0; $first -lt $tunings.Count; $first += 6) {
    $procs = @()
    for ($i = $first; $i -lt [Math]::Min($first + 6, $tunings.Count); $i++) {
        $dir = Join-Path $Out "t$i"
        $a = @('run', '--fields', 22000, '--input', "$root\tools\oracle\inputs\rate_battle_drive.inp", '--autodrive',
            "$dir.inp", '--cars-log', '--out', $dir, '--autodrive-tuning', $tunings[$i])
        if ($Tick -eq 60) { $a += @('--tick', '60') }
        if ($BothPlayers) { $a += @('--autodrive-p2') }
        $procs += Start-Process -FilePath $Exe -ArgumentList $a -WorkingDirectory $root -NoNewWindow -PassThru `
            -RedirectStandardOutput "$dir.txt" -RedirectStandardError "$dir.err"
    }
    $procs | Wait-Process
}
