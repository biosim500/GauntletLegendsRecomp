# Configura e compila o GauntletRecompiled com clang-cl + Ninja (Visual Studio 2022 Build Tools).
# Uso: powershell -ExecutionPolicy Bypass -File .\build.ps1 [-Config Release|Debug|RelWithDebInfo]
param([string]$Config = "RelWithDebInfo")
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
if (-not $vs) { throw "Visual Studio 2022 nao encontrado" }
Import-Module "$vs\Common7\Tools\Microsoft.VisualStudio.DevShell.dll"
Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments "-arch=x64 -host_arch=x64" | Out-Null

$build = Join-Path $root "build"
if (-not (Test-Path (Join-Path $build "build.ninja"))) {
    cmake -S $root -B $build -G Ninja "-DCMAKE_BUILD_TYPE=$Config" `
        -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl
    if ($LASTEXITCODE -ne 0) { throw "cmake configure falhou" }
}
cmake --build $build
if ($LASTEXITCODE -ne 0) { throw "build falhou" }
Write-Host "OK: $build\GauntletRecompiled.exe"
