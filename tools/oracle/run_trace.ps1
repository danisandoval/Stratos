# Runs tools/oracle/trace.lua in BizHawk once and waits for it to exit.
# Usage: powershell -File tools/oracle/run_trace.ps1 -Name <run name> [-Frames 3600] [-InputFile local/oracle/x.inp] [-Dumps "300,600"] [-ShotEvery 300] [-AlignPort local/run/<port run>] [-Cars]
# Output: local/oracle/<run name>/ (derived from the game; local/ is gitignored).
param(
    [Parameter(Mandatory = $true)][string]$Name,
    [int]$Frames = 3600,
    [string]$InputFile = "",  # not $Input: that name is PowerShell's automatic pipeline variable
    [string]$Dumps = "",
    [int]$ShotEvery = 0,
    [string]$Inject = "",  # "<first>-<last>:<file>[;...]": VDP1 probe files (tools/oracle/vdp1probe.py) written each frame
    [string]$AlignPort = "",  # port run folder: the input file is in port fields (stratos run --autodrive), played by game events
    [switch]$Cars,  # also write cars.bin: the car objects at each race frame counter change (tools/oracle/carcmp.py)
    [string]$Watch = ""  # "060a8c61:1,060aa994:2": watch.tsv logs each change of these work RAM-H values (stratos run --watch)
)
$ErrorActionPreference = "Stop"
$repo = (Resolve-Path "$PSScriptRoot\..\..").Path
$out = "local/oracle/$Name"
New-Item -ItemType Directory -Force (Join-Path $repo $out) | Out-Null
Remove-Item (Join-Path $repo "$out/result.txt") -ErrorAction SilentlyContinue
$env:STRATOS_TRACE_OUT = $out
$env:STRATOS_TRACE_FRAMES = "$Frames"
$env:STRATOS_TRACE_INPUT = $InputFile
$env:STRATOS_TRACE_DUMPS = $Dumps
$env:STRATOS_TRACE_SHOT_EVERY = "$ShotEvery"
$env:STRATOS_TRACE_INJECT = $Inject
$env:STRATOS_TRACE_ALIGN_PORT = $AlignPort
$env:STRATOS_TRACE_CARS = if ($Cars) { "1" } else { "" }
$env:STRATOS_TRACE_WATCH = $Watch
# The game's save RAM is pinned (owner, 2026-12-02): every run starts from local/oracle/saveram/baseline.bin
# (internal backup + cartridge as BizHawk stores them), the same image the port's backup library loads.
$saveDir = Join-Path $repo "local\tools\BizHawk-2.11.1\Saturn\SaveRAM"
$baseline = Join-Path $repo "local\oracle\saveram\baseline.bin"
if (-not (Test-Path $baseline)) { throw "missing $baseline (the pinned save RAM)" }
$exe = Join-Path $repo "local\tools\BizHawk-2.11.1\EmuHawk.exe"
$disc = Join-Path $repo "local\Sega Rally Championship (USA).chd"
$lua = Join-Path $repo "tools\oracle\trace.lua"
# One oracle run at a time on this machine: BizHawk's save RAM file and config are shared, so a second EmuHawk
# could start from the first one's written-back saves. Waits for any other run_trace.ps1 (from any worktree).
$lock = New-Object System.Threading.Mutex($false, "Global\StratosOracleRun")
$t0 = Get-Date
try {
    try { [void]$lock.WaitOne() } catch [System.Threading.AbandonedMutexException] { }
    if (Get-Process EmuHawk -ErrorAction SilentlyContinue) { throw "an EmuHawk is already running outside run_trace.ps1" }
    New-Item -ItemType Directory -Force $saveDir | Out-Null
    Copy-Item $baseline (Join-Path $saveDir "Sega Rally Championship (USA).SaveRAM") -Force
    $p = Start-Process -FilePath $exe -ArgumentList "`"$disc`"", "--lua=`"$lua`"" -PassThru
    $p.WaitForExit()
} finally {
    $lock.ReleaseMutex()
    $lock.Dispose()
}
$result = Get-Content (Join-Path $repo "$out/result.txt") -ErrorAction SilentlyContinue
"{0}: {1} in {2:n0} s" -f $Name, ($result -join " "), ((Get-Date) - $t0).TotalSeconds
