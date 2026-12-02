# FRACTURE - Windows build helper
# Usage:
#   .\scripts\build.ps1                  # Release VST3 + Standalone + smoke test
#   .\scripts\build.ps1 -SkipTests       # plugin binaries only
#   .\scripts\build.ps1 -Clean           # wipe the build directory first
#   .\scripts\build.ps1 -JuceDir C:\SDK\JUCE
#
# The configure step uses a local JUCE checkout when -JuceDir (or the JUCE_DIR
# environment variable) is set; otherwise CMake fetches the pinned JUCE tag.

[CmdletBinding()]
param(
    [ValidateSet("Debug", "Release")]
    [string]$Config = "Release",
    [string]$BuildDir = "build",
    [string]$JuceDir = $env:JUCE_DIR,
    [switch]$Clean,
    [switch]$SkipTests
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$buildPath = Join-Path $root $BuildDir

function Find-CMake {
    $onPath = Get-Command cmake -ErrorAction SilentlyContinue
    if ($onPath) { return $onPath.Source }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (Test-Path $vswhere) {
        $vsPath = & $vswhere -latest -products * -property installationPath
        if ($vsPath) {
            $bundled = Join-Path $vsPath "Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
            if (Test-Path $bundled) { return $bundled }
        }
    }

    throw "cmake.exe not found. Install CMake or the Visual Studio C++ workload."
}

function Find-VisualStudio {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { return $null }

    return (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)
}

$cmake = Find-CMake
$vsPath = Find-VisualStudio

if ($Clean -and (Test-Path $buildPath)) {
    Write-Host "Removing $buildPath"
    Remove-Item $buildPath -Recurse -Force
}

$configure = @("-S", $root, "-B", $buildPath)

if ($vsPath) {
    $configure += @("-G", "Visual Studio 17 2022", "-A", "x64")
} else {
    $configure += @("-G", "Ninja", "-DCMAKE_BUILD_TYPE=$Config")
}

if ($JuceDir -and (Test-Path (Join-Path $JuceDir "CMakeLists.txt"))) {
    Write-Host "Using local JUCE: $JuceDir" -ForegroundColor Cyan
    $configure += "-DJUCE_DIR=$JuceDir"
}

Write-Host "Configuring FRACTURE ($Config)..." -ForegroundColor Cyan
& $cmake @configure
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed with exit code $LASTEXITCODE." }

$targets = @("FRACTURE_VST3", "FRACTURE_Standalone")
if (-not $SkipTests) { $targets += @("FRACTURE_SmokeTest", "FRACTURE_EDITOR_PREVIEW") }

Write-Host "Building: $($targets -join ', ')" -ForegroundColor Cyan
& $cmake --build $buildPath --config $Config --target @targets --parallel
if ($LASTEXITCODE -ne 0) { throw "FRACTURE build failed with exit code $LASTEXITCODE." }

$releaseDir = Join-Path $buildPath "FRACTURE_artefacts\$Config"
$vst3 = Join-Path $releaseDir "VST3\ACNA FRACTURE.vst3"
$standalone = Join-Path $releaseDir "Standalone\ACNA FRACTURE.exe"
$smokeTest = Join-Path $buildPath "FRACTURE_SmokeTest_artefacts\$Config\FRACTURE_SmokeTest.exe"

if (-not (Test-Path $vst3)) { throw "VST3 bundle was not produced at $vst3" }
if (-not (Test-Path $standalone)) { throw "Standalone executable was not produced at $standalone" }

if (-not $SkipTests) {
    if (-not (Test-Path $smokeTest)) { throw "Smoke test was not produced at $smokeTest" }

    Write-Host "Running headless smoke test..." -ForegroundColor Cyan
    & $smokeTest
    if ($LASTEXITCODE -ne 0) { throw "FRACTURE smoke test failed with exit code $LASTEXITCODE." }
}

Write-Host ""
Write-Host "Build complete." -ForegroundColor Green
Write-Host "  VST3       : $vst3"
Write-Host "  Standalone : $standalone"
if (-not $SkipTests) { Write-Host "  Smoke test : $smokeTest" }
