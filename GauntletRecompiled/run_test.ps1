# Compila (opcional) e roda o jogo por alguns segundos, mostrando o log do boot.
# Uso: powershell -ExecutionPolicy Bypass -File .\run_test.ps1 [-Seconds 25] [-NoBuild]
param([int]$Seconds = 25, [switch]$NoBuild)
$root = $PSScriptRoot
if (-not $NoBuild) {
    powershell -ExecutionPolicy Bypass -File "$root\build.ps1" *> "$root\build.log"
    if ($LASTEXITCODE -ne 0) { Get-Content "$root\build.log" | Select-String " error|undefined symbol" | Select-Object -First 20; exit 1 }
}
$b = Join-Path $root "build"
$p = Start-Process -FilePath "$b\GauntletRecompiled.exe" -ArgumentList '"C:\Users\biosi\Downloads\Gauntlet Legends (USA).z64"' `
    -WorkingDirectory $b -RedirectStandardOutput "$b\run_out.txt" -RedirectStandardError "$b\run_err.txt" -PassThru
$t = 0
while (-not $p.HasExited -and $t -lt $Seconds) { Start-Sleep 1; $t++ }
if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force; "still running after ${Seconds}s" } else { "exited after ${t}s" }
"--- stdout"; Get-Content "$b\run_out.txt" | Select-Object -Skip 3 -First 40
"--- stderr"; Get-Content "$b\run_err.txt" -TotalCount 25
