# D0007 (worker BD): the braking runs at 8 input phases, at one rate. One brake run's distance depends on which field
# (and so which sub-step at 60) the brake press lands on, by up to 2.7% at either rate; the mean over 8 phases does not.
# Phase k moves the brake press k fields earlier: 1P from rate_brake.inp (brake at field 6031), 2P from
# rate_battle_brake.inp (both brakes at 6230). The inputs are written to OUT\in*.inp. Usage, then the compare:
#   tools\port\rate_brake_sweep.ps1 -Exe local\build\msvc-release\src\app\stratos.exe -Tick 30 -Out local\run\sw30
#   tools\port\rate_brake_sweep.ps1 -Exe local\build\msvc-release\src\app\stratos.exe -Tick 60 -Out local\run\sw60
#   py -I tools\port\rate_brake_sweep.py local\run\sw30 local\run\sw60
param(
    [Parameter(Mandatory = $true)][string]$Exe,
    [ValidateSet(30, 60)][int]$Tick = 30,
    [Parameter(Mandatory = $true)][string]$Out,
    [int[]]$Shifts = @(0, 1, 2, 3, 4, 5, 6, 7)
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$jobs = @()
foreach ($k in $Shifts) {
    $a = 6031 - $k
    $f = "$Out\in1p_$k.inp"
    [IO.File]::WriteAllText($f, "4500-4980/60x4 P1_Start`n5032-5035 P1_Right`n5060-5150/60x4 P1_Start`n5753-$($a - 1) P1_B`n$a-6400 P1_A`n")
    $jobs += , @("p1_$k", '6400', $f)
    $a = 6230 - $k
    $f = "$Out\in2p_$k.inp"
    [IO.File]::WriteAllText($f, ("4500-4680/60x4 P1_Start`n4760-4780/20x4 P1_Down`n4820-4823 P1_A`n5000-5300/60x4 P1_A`n" +
        "5030-5150/60x4 P2_A`n6000-$($a - 1) P1_B`n6000-$($a - 1) P2_B`n$a-6449 P1_A`n$a-6449 P2_A`n"))
    $jobs += , @("p2_$k", '6600', $f)
}
for ($i = 0; $i -lt $jobs.Count; $i += 8) {
    $procs = @()
    foreach ($j in $jobs[$i..([Math]::Min($i + 7, $jobs.Count - 1))]) {
        $a = @('run', '--fields', $j[1], '--input', $j[2], '--cars-log', '--out', "$Out\$($j[0])")
        if ($Tick -eq 60) { $a += @('--tick', '60') }
        $procs += Start-Process -FilePath $Exe -ArgumentList $a -WorkingDirectory $root -NoNewWindow -PassThru `
            -RedirectStandardOutput "$Out\$($j[0]).txt" -RedirectStandardError "$Out\$($j[0]).err"
    }
    $procs | Wait-Process
}
