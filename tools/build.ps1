# Builds Engine Simulator (engine-sim-app + the turbo-check test harness).
#
# Requirements: Windows, Visual Studio (Desktop C++), CMake, and the
# dependencies fetched with tools\setup-dependencies.ps1.
#
# Usage (from the repository root):
#   powershell -ExecutionPolicy Bypass -File tools\build.ps1

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$src = $root
$build = Join-Path $src "build"

cmake -S $src -B $build -DCMAKE_BUILD_TYPE=Release '-DCMAKE_POLICY_VERSION_MINIMUM=3.5'
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

cmake --build $build --config Release --target engine-sim-app turbo-check
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

Write-Host ""
Write-Host "Build finished. Copy the executables into bin\ (see README.md):"
Write-Host "  $build\Release\engine-sim-app.exe -> $src\bin\"
Write-Host "  $build\Release\turbo-check.exe    -> $src\bin\"
