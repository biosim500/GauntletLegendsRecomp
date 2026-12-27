# Builds the program and packs a portable release: dist\GauntletLegendsRecomp-<version>-windows-x64.zip.
# Usage: powershell -ExecutionPolicy Bypass -File .\package.ps1 [-NoBuild]
# Only the files listed here go in, so nothing from the game (ROM, save, texture pack made from its art) can slip in.
param([switch]$NoBuild)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$repo = Split-Path $root -Parent
$build = Join-Path $root "build"
$ext = Join-Path $repo "ext\Zelda64Recomp\lib"

if (-not $NoBuild) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "build.ps1")
    if ($LASTEXITCODE -ne 0) { throw "build failed" }
}

$version = [regex]::Match((Get-Content (Join-Path $root "src\gauntlet.h") -Raw), 'program_version = "([^"]+)"').Groups[1].Value
if (-not $version) { throw "version not found in gauntlet.h" }
$name = "GauntletLegendsRecomp-$version-windows-x64"
$dist = Join-Path $repo "dist"
$stage = Join-Path $dist $name
# Someone may have played from this folder: their saves are put back once the zip is made.
$saves = @{}
if (Test-Path $stage) {
    Get-ChildItem $stage -Filter *.mpk | ForEach-Object { $saves[$_.Name] = [IO.File]::ReadAllBytes($_.FullName) }
    Remove-Item -Recurse -Force $stage
}
New-Item -ItemType Directory -Force $stage | Out-Null

foreach ($f in "GauntletRecompiled.exe", "SDL2.dll", "dxcompiler.dll", "dxil.dll") { Copy-Item (Join-Path $build $f) $stage }
Copy-Item -Recurse (Join-Path $root "assets") $stage
foreach ($f in "recomplauncher.json", "README.md", "LICENSE") { Copy-Item (Join-Path $repo $f) $stage }

# The Visual C++ runtime goes next to the program, so players don't have to install it.
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath
$crt = Get-ChildItem "$vs\VC\Redist\MSVC\*\x64\Microsoft.VC*.CRT" -Directory | Sort-Object FullName | Select-Object -Last 1
if (-not $crt) { throw "Visual C++ redistributable files not found" }
foreach ($f in "msvcp140.dll", "msvcp140_atomic_wait.dll", "vcruntime140.dll", "vcruntime140_1.dll") { Copy-Item (Join-Path $crt.FullName $f) $stage }

# Licenses of what is linked in.
$licenses = Join-Path $stage "licenses"
New-Item -ItemType Directory $licenses | Out-Null
$third = [ordered]@{
    "N64ModernRuntime" = "N64ModernRuntime\COPYING"
    "N64Recomp" = "N64ModernRuntime\N64Recomp\LICENSE"
    "sljit" = "N64ModernRuntime\N64Recomp\lib\sljit\LICENSE"
    "rabbitizer" = "N64ModernRuntime\N64Recomp\lib\rabbitizer\LICENSE"
    "fmt" = "N64ModernRuntime\N64Recomp\lib\fmt\LICENSE"
    "tomlplusplus" = "N64ModernRuntime\N64Recomp\lib\tomlplusplus\LICENSE"
    "miniz" = "N64ModernRuntime\thirdparty\miniz\LICENSE"
    "o1heap" = "N64ModernRuntime\thirdparty\o1heap\LICENSE"
    "RT64" = "rt64\LICENSE"
    "D3D12MemoryAllocator" = "rt64\src\contrib\D3D12MemoryAllocator\LICENSE.txt"
    "VulkanMemoryAllocator" = "rt64\src\contrib\VulkanMemoryAllocator\LICENSE.txt"
    "volk" = "rt64\src\contrib\volk\LICENSE.md"
    "re-spirv" = "rt64\src\contrib\re-spirv\LICENSE"
    "imgui" = "rt64\src\contrib\imgui\LICENSE.txt"
    "implot" = "rt64\src\contrib\implot\LICENSE"
    "im3d" = "rt64\src\contrib\im3d\LICENSE"
    "hlslpp" = "rt64\src\contrib\hlslpp\LICENSE"
    "ddspp" = "rt64\src\contrib\ddspp\LICENSE"
    "stb" = "rt64\src\contrib\stb\LICENSE"
    "xxHash" = "rt64\src\contrib\xxHash\LICENSE"
    "zstd" = "rt64\src\contrib\zstd\LICENSE"
    "mupen64plus-core" = "rt64\src\contrib\mupen64plus-core\LICENSES"
    "nativefiledialog-extended" = "rt64\src\contrib\nativefiledialog-extended\LICENSE"
    "RmlUi" = "RmlUi\LICENSE.txt"
    "FreeType" = "freetype-windows-binaries\LICENSE.TXT"
}
foreach ($k in $third.Keys) { Copy-Item (Join-Path $ext $third[$k]) (Join-Path $licenses "$k.txt") }
foreach ($p in @("RecompAchievements", "LICENSE"), @("rcheevos", "sdk\third_party\rcheevos\LICENSE"), @("cJSON", "sdk\third_party\cjson\LICENSE")) {
    Copy-Item (Join-Path $root "third_party\RecompAchievements\$($p[1])") (Join-Path $licenses "$($p[0]).txt")
}
Copy-Item (Join-Path $build "_deps\sdl2-src\COPYING.txt") (Join-Path $licenses "SDL2.txt")

# Last check: nothing that comes from the game.
$bad = Get-ChildItem -Recurse -File $stage | Where-Object { $_.Extension -in ".z64", ".n64", ".v64", ".mpk", ".bin", ".pdb", ".tmem", ".rdram" -or $_.FullName -match "\\textures\\" }
if ($bad) { throw "files that must not be released: $($bad.FullName -join ', ')" }

$zip = "$stage.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Compress-Archive -Path (Join-Path $stage "*") -DestinationPath $zip
"{0}  {1:N1} MB  SHA-256 {2}" -f $zip, ((Get-Item $zip).Length / 1MB), (Get-FileHash $zip).Hash
foreach ($n in $saves.Keys) { [IO.File]::WriteAllBytes((Join-Path $stage $n), $saves[$n]) }
