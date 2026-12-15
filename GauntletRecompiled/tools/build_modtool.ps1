# Compila o RecompModTool (empacotador de mods do N64Recomp) para o mod-sdk.
# Uso: powershell -ExecutionPolicy Bypass -File .\tools\build_modtool.ps1
$ErrorActionPreference = "Stop"
$repo = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$src = Join-Path $repo "ext\Zelda64Recomp\lib\N64ModernRuntime\N64Recomp"
$build = Join-Path $repo "GauntletRecompiled\build-modtool"

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
if (-not $vs) { throw "Visual Studio 2022 nao encontrado" }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments "-arch=x64 -host_arch=x64" | Out-Null

if (-not (Test-Path (Join-Path $build "build.ninja"))) {
    cmake -S $src -B $build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl
    if ($LASTEXITCODE -ne 0) { throw "cmake configure falhou" }
}
cmake --build $build --target RecompModTool
if ($LASTEXITCODE -ne 0) { throw "build falhou" }
Copy-Item (Join-Path $build "RecompModTool.exe") (Join-Path $repo "mod-sdk\tools\RecompModTool.exe") -Force
Write-Host "OK: mod-sdk\tools\RecompModTool.exe"
