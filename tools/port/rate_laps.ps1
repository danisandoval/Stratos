# D0007 check 6: the automatic driver's races at one rate, 3 laps each with the time left held (`run --hold`: the
# laps 0x060AA006 = 3 and the time left 0x060B0534 = 60 s, written at every race field; a measuring aid, so that the
# driver's slower laps finish): the Championship's Desert, Forest and Mountain (five CPU cars), and Practice on each
# course (one CPU car, no other traffic). Time Attack (modes 4-8) stays at 30 until D0007 step 4. Usage:
#   tools\port\rate_laps.ps1 -Exe local\build\msvc-release\src\app\stratos.exe -Tick 60 -Out local\run\laps60
# then py -I tools\port\rate_laps.py <Out30>\<race> <Out60>\<race> (30 against 60), or one folder.
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [ValidateSet(30, 60)][int]$Tick = 30,
    [Parameter(Mandatory = $true)][string]$Out,
    # (hairpin=1: the default driver stalls at the Mountain's hairpin)
    [string]$Tuning = "hairpin=1"
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$watch = (& py -I "$root\tools\port\rate_laps.py" --watch).Trim()
$hold = '060AA006:2=3,060B0534:4=0x3C1D'
$runs = @(
    @{ Name = 'champ'; Input = 'rate_champ.inp'; Fields = 60000 },
    @{ Name = 'pr_desert'; Input = 'rate_pr_desert.inp'; Fields = 22000 },
    @{ Name = 'pr_forest'; Input = 'rate_pr_forest.inp'; Fields = 26000 },
    @{ Name = 'pr_mountain'; Input = 'rate_pr_mountain.inp'; Fields = 26000 }
)
New-Item -ItemType Directory -Force $Out | Out-Null
$jobs = foreach ($r in $runs) {
    $dir = Join-Path $Out $r.Name
    $args = @('run', '--fields', $r.Fields, '--input', "$root\tools\oracle\inputs\$($r.Input)", '--autodrive',
        "$dir.inp", '--watch', $watch, '--hold', $hold, '--out', $dir)
    if ($Tick -eq 60) { $args += @('--tick', '60') }
    if ($Tuning) { $args += @('--autodrive-tuning', $Tuning) }
    Start-Process -FilePath $Exe -ArgumentList $args -WorkingDirectory $root -NoNewWindow -PassThru `
        -RedirectStandardOutput "$dir.txt" -RedirectStandardError "$dir.err"
}
$jobs | Wait-Process
foreach ($r in $runs) {
    Write-Output "== $($r.Name) (tick $Tick)"
    & py -I "$root\tools\port\rate_laps.py" (Join-Path $Out $r.Name)
}
