# Native Windows build driver (MSVC ABI, x64, Ninja).
#
# Prerequisites (see docs/en/getting-started/install.md):
#   - Visual Studio 2022 Build Tools with the C++ workload
#   - CMake >= 3.22 and Ninja
#   - vcpkg dependencies built for x64-windows-static-md:
#       icu glfw3 freetype "harfbuzz[freetype]" libwebp tiff
#   - Dawn for Windows extracted under third_party/dawn-win
#
# Examples:
#   .\build-windows.ps1
#   .\build-windows.ps1 -Clean
#   .\build-windows.ps1 -Target bamboo_text_example bamboo_gpu_showcase_example
#   .\build-windows.ps1 -Tests
param(
    [string]$BuildDir = "build-win-msvc",
    [ValidateSet("Release", "Debug", "RelWithDebInfo", "MinSizeRel")]
    [string]$Config = "Release",
    [string[]]$Target = @(),
    [switch]$Clean,
    [switch]$Tests,
    [string]$CTestExclude = ""
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

function Import-MsvcEnvironment {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    $vsPath = ""
    if (Test-Path $vswhere) {
        $vsPath = & $vswhere -latest -products * `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
            -property installationPath
    }
    if (-not $vsPath) {
        $vsPath = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
    }
    $vcvars = Join-Path $vsPath "VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $vcvars)) {
        throw "Visual Studio 2022 C++ Build Tools not found (missing $vcvars)."
    }
    $lines = & cmd.exe /d /s /c "`"$vcvars`" >nul && set"
    if ($LASTEXITCODE -ne 0) { throw "vcvars64.bat failed" }
    foreach ($line in $lines) {
        if ($line -match '^([^=]+)=(.*)$') {
            [Environment]::SetEnvironmentVariable($matches[1], $matches[2], "Process")
        }
    }
}

function Find-Tool([string]$name, [string]$packagePattern, [string[]]$fallback) {
    $cmd = Get-Command $name -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $candidates = @()
    $winget = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages" -Filter $name -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -match $packagePattern } | Select-Object -First 1
    if ($winget) { $candidates += $winget.FullName }
    $candidates += $fallback
    foreach ($path in $candidates) {
        if ($path -and (Test-Path $path)) { return $path }
    }
    throw "$name not found. Install it and reopen the terminal."
}

Import-MsvcEnvironment

$cmake = Find-Tool "cmake.exe" "Kitware\.CMake" @("C:\Program Files\CMake\bin\cmake.exe")
$ninja = Find-Tool "ninja.exe" "Ninja-build\.Ninja" @("C:\Program Files\Ninja\ninja.exe")

$vcpkgRoot = if ($env:BAMBOO_VCPKG_ROOT) { $env:BAMBOO_VCPKG_ROOT } else { Join-Path $root ".win-deps\vcpkg" }
$toolchain = Join-Path $vcpkgRoot "scripts\buildsystems\vcpkg.cmake"
if (-not (Test-Path $toolchain)) {
    throw "vcpkg not found at $vcpkgRoot. Clone vcpkg into .win-deps/vcpkg and run bootstrap-vcpkg.bat (or set BAMBOO_VCPKG_ROOT)."
}

$dawnRoot = if ($env:BAMBOO_DAWN_ROOT) { $env:BAMBOO_DAWN_ROOT } else { Join-Path $root "third_party\dawn-win" }
if (-not (Test-Path (Join-Path $dawnRoot "include\dawn\webgpu_cpp.h"))) {
    Write-Host "Windows Dawn not found at $dawnRoot; CMake will download/extract the pinned prebuilt archive there."
}

$buildPath = Join-Path $root $BuildDir
if ($Clean -and (Test-Path $buildPath)) {
    Remove-Item -Recurse -Force $buildPath
}

Write-Host "== BamboUI / Windows native (MSVC x64, Ninja) -> $buildPath"
& $cmake -S $root -B $buildPath -G Ninja `
    "-DCMAKE_BUILD_TYPE=$Config" `
    "-DCMAKE_MAKE_PROGRAM=$ninja" `
    "-DCMAKE_TOOLCHAIN_FILE=$toolchain" `
    "-DVCPKG_TARGET_TRIPLET=x64-windows-static-md" `
    "-DBAMBOO_DAWN_ROOT=$dawnRoot" `
    "-DBAMBOO_DAWN_MODE=local"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$buildArgs = @("--build", $buildPath, "--parallel")
if ($Target.Count -gt 0) {
    $buildArgs += @("--target")
    $buildArgs += $Target
}
& $cmake @buildArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "== artifacts: $buildPath"

if ($Tests) {
    $ctest = Join-Path (Split-Path $cmake -Parent) "ctest.exe"
    if (-not (Test-Path $ctest)) { $ctest = "ctest" }
    $ctestArgs = @("--test-dir", $buildPath, "--output-on-failure")
    if ($CTestExclude) { $ctestArgs += @("-E", $CTestExclude) }
    # Run ctest in this same process so the imported MSVC environment is
    # available to tests that invoke the compiler/build tool (hot reload).
    & $ctest @ctestArgs
    exit $LASTEXITCODE
}
