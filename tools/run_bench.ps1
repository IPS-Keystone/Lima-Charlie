# Runs the local-only "LC Bench" addon (addons\LC Bench, never published) on OUR OWN headless Diag dedicated
# server: compiles Lima Charlie's scripts, times its per-write costs (occlusion traces, room searches, JSON,
# file write/read) and quits. Never touches other Reforger/Workbench processes. Reads [LCB] lines from the log.
param(
    [string]$World = "worlds/GameMaster/GM_Arland.ent",
    [string]$Profile = "$PSScriptRoot\..\build\bench",
    [int]$TimeoutSec = 420,
    [int]$MinFreeMb = 4000,
    [string]$Flag = "lcBench",
    [string]$Exe = "C:\Program Files (x86)\Steam\steamapps\common\Arma Reforger Server\ArmaReforgerServerDiag.exe"
)
# Too little free RAM: "Out of memory" at terrain load, a 5 minute hang, then a crash (wiki, 2026-11-16)
$freeMb = [int]((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1024)
if ($freeMb -lt $MinFreeMb) {
    Write-Output "NOT STARTED: only $freeMb MB RAM free, need $MinFreeMb"
    exit 2
}
$wbAddons = "$env:USERPROFILE\Documents\My Games\ArmaReforgerWorkbench\addons"
$gproj = "$wbAddons\LC Bench\LC Bench.gproj"
$exeDir = Split-Path $Exe
$args = "-gproj=`"$gproj`" -server `"$World`" -addonsDir `"$wbAddons,$exeDir\addons`" -addons 6B1C0A7E5D3F9A21 -profile `"$Profile`" -maxFPS 30 -nothrow -$Flag"
Write-Output "CMD: $Exe $args"
$p = Start-Process -FilePath $Exe -ArgumentList $args -WorkingDirectory $exeDir -PassThru -WindowStyle Minimized
Write-Output "PID: $($p.Id)"
if (-not $p.WaitForExit($TimeoutSec * 1000)) {
    Write-Output "TIMEOUT after $TimeoutSec s: stopping our own process $($p.Id)"
    Stop-Process -Id $p.Id -Force
} else {
    Write-Output "EXIT: $($p.ExitCode)"
}
$log = Get-ChildItem "$Profile\logs" -Directory -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1
if ($log) {
    Write-Output "LOGDIR: $($log.FullName)"
    Select-String -Path "$($log.FullName)\console.log" -Pattern "\[LCB\]|Module: Game|Can't compile|SCRIPT    \(E\)" | ForEach-Object { $_.Line }
} else { Write-Output "LOGDIR: none" }
