# Compila um mod do Gauntlet Legends: Recompiled e gera o arquivo .nrm.
# Uso: powershell -ExecutionPolicy Bypass -File .\build_mod.ps1 -Mod .\examples\swap-ab
# Precisa do LLVM (clang e ld.lld): https://github.com/llvm/llvm-project/releases
param([Parameter(Mandatory = $true)][string]$Mod)
$ErrorActionPreference = "Stop"
$sdk = $PSScriptRoot
$mod = Resolve-Path $Mod

function Find-Tool([string]$name) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $llvm = Join-Path $env:ProgramFiles "LLVM\bin\$name"
    if (Test-Path $llvm) { return $llvm }
    throw "$name nao encontrado. Instale o LLVM (clang e ld.lld)."
}
$clang = Find-Tool "clang.exe"
$lld = Find-Tool "ld.lld.exe"

# The symbol file comes from the recompiler output (recomp/gauntlet.syms.toml); copy it when it is missing.
$syms = Join-Path $sdk "syms\gauntlet.syms.toml"
if (-not (Test-Path $syms)) {
    $from = Join-Path $sdk "..\recomp\gauntlet.syms.toml"
    if (-not (Test-Path $from)) { throw "syms\gauntlet.syms.toml nao encontrado (gere o recomp ou copie o arquivo para mod-sdk\syms)." }
    New-Item -ItemType Directory -Force (Split-Path $syms) | Out-Null
    Copy-Item $from $syms
}
$tool = Join-Path $sdk "tools\RecompModTool.exe"
if (-not (Test-Path $tool)) { throw "tools\RecompModTool.exe nao encontrado. Rode GauntletRecompiled\tools\build_modtool.ps1." }

$build = Join-Path $mod "build"
New-Item -ItemType Directory -Force $build | Out-Null

$cflags = @("-target", "mips", "-mips2", "-mabi=32", "-O2", "-G0", "-mno-abicalls", "-mno-odd-spreg", "-mno-check-zero-division",
            "-fomit-frame-pointer", "-ffast-math", "-fno-unsafe-math-optimizations", "-fno-builtin", "-nostdinc",
            "-Wall", "-Wno-unsupported-floating-point-opt", "-Wno-unused-parameter", "-Wno-unknown-pragmas", "-Werror=section",
            "-I", (Join-Path $sdk "include"), "-I", (Join-Path $mod "include"))
$objects = @()
foreach ($c in Get-ChildItem (Join-Path $mod "src") -Filter *.c -Recurse) {
    $o = Join-Path $build ($c.BaseName + ".o")
    & $clang @cflags -c $c.FullName -o $o
    if ($LASTEXITCODE -ne 0) { throw "falha ao compilar $($c.Name)" }
    $objects += $o
}
$elf = Join-Path $build "mod.elf"
& $lld -nostdlib -T (Join-Path $sdk "mod.ld") -Map (Join-Path $build "mod.map") --unresolved-symbols=ignore-all --emit-relocs -e 0 --no-nmagic @objects -o $elf
if ($LASTEXITCODE -ne 0) { throw "falha ao ligar o mod" }

Push-Location $mod
try {
    & $tool (Join-Path $mod "mod.toml") $build
    if ($LASTEXITCODE -ne 0) { throw "RecompModTool falhou" }
} finally { Pop-Location }
Get-ChildItem $build -Filter *.nrm | ForEach-Object { Write-Host "OK: $($_.FullName)" }
