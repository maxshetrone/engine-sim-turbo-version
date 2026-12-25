# Builds a release zip with everything the game needs at runtime.
#
# The game loads ../assets/main.mr relative to its working directory, so the
# zip keeps the bin/ + assets/ + es/ layout:
#   bin/    engine-sim-app.exe, its runtime DLLs and delta.conf
#   delta/  the delta engine rendering data (shaders + fonts)
#   assets/ main.mr, themes, engines, sound library
#   es/     the scripting library definitions (imports resolve to ../es/)
#
# Left out on purpose: build/, source code, dependencies, the big unused/
# backfire clips (not loaded by the game), logs and test WAVs.
#
# Usage (from the repository root):
#   powershell -ExecutionPolicy Bypass -File tools\make-release.ps1
#   powershell -ExecutionPolicy Bypass -File tools\make-release.ps1 -Version v1.0.0
#
# Without -Version the version is read from src/engine_sim_application.cpp
# (s_buildVersion), so bumping the version in one place is enough.

param(
    [string]$Version = ""
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot

if (-not $Version) {
    # Take the version from the app's build string (s_buildVersion).
    $appSource = Join-Path $root "src\engine_sim_application.cpp"
    $match = Select-String -Path $appSource -Pattern 's_buildVersion\s*=\s*"([^"]+)"' | Select-Object -First 1
    if ($match) { $Version = "v" + $match.Matches[0].Groups[1].Value }
    else { throw "Could not read s_buildVersion from $appSource" }
}

$name = "ES2D-Turbo-$Version"
$releaseDir = Join-Path $root "release"
$stage = Join-Path $releaseDir $name
$zipPath = Join-Path $releaseDir "$name.zip"

# Older release zips: keep them in release\old_versions\, so the release\
# folder only ever holds the zip that was just built. Any ES2D-Turbo-*.zip in
# release\ that is not the zip being built now is moved there first.
$oldVersionsDir = Join-Path $releaseDir "old_versions"
$newZipName = "$name.zip"
Get-ChildItem -Path $releaseDir -Filter "ES2D-Turbo-*.zip" -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -ne $newZipName } |
    ForEach-Object {
        if (-not (Test-Path $oldVersionsDir)) {
            New-Item -ItemType Directory -Path $oldVersionsDir -Force | Out-Null
        }
        Move-Item -Path $_.FullName -Destination (Join-Path $oldVersionsDir $_.Name) -Force
        Write-Host "Archived old release zip: $($_.Name) -> release\old_versions\"
    }

$binExe = Join-Path $root "bin\engine-sim-app.exe"
$buildExe = Join-Path $root "build\Release\engine-sim-app.exe"

# Prefer the freshly built exe if it is newer than the one in bin\.
if ((Test-Path $buildExe) -and ((-not (Test-Path $binExe)) -or
        ((Get-Item $buildExe).LastWriteTime -gt (Get-Item $binExe).LastWriteTime))) {
    Copy-Item $buildExe $binExe -Force
}

if (-not (Test-Path $binExe)) {
    throw "engine-sim-app.exe not found in bin\. Build it first (tools\build.ps1) and copy the DLLs from the official 0.1.12a release."
}

if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
New-Item -ItemType Directory -Path (Join-Path $stage "bin") -Force | Out-Null

# bin: the exe + runtime DLLs only (no logs, test WAVs or dev tools).
Copy-Item (Join-Path $root "bin\*.dll") (Join-Path $stage "bin")
Copy-Item $binExe (Join-Path $stage "bin")

# FFmpeg runtime DLLs (video recording, [Insert]): the exe links FFmpeg's
# av*.dll / sw*.dll. Copied straight from the dependencies folder when it is
# there, so the zip always ships them even if bin\ is missing them.
$ffmpegBin = Join-Path $root "dependencies\libraries\ffmpeg\bin"
if (Test-Path $ffmpegBin) {
    Copy-Item (Join-Path $ffmpegBin "*.dll") (Join-Path $stage "bin") -Force
    $ffmpegLicense = Join-Path $root "dependencies\libraries\ffmpeg\LICENSE.txt"
    if (Test-Path $ffmpegLicense) {
        Copy-Item $ffmpegLicense (Join-Path $stage "FFMPEG-LICENSE.txt") -Force
    }
}

# delta engine data (shaders + fonts) and delta.conf: the exe reads
# delta.conf from its own folder to find them (EngineSimApplication::
# initialize). Without delta.conf it falls back to the source-tree path and
# crashes on startup when there is no dependencies\ folder next to it.
$deltaSrc = Join-Path $root "dependencies\submodules\delta-studio\engines\basic"
$deltaDst = Join-Path $stage "delta"
New-Item -ItemType Directory -Path $deltaDst -Force | Out-Null
robocopy (Join-Path $deltaSrc "shaders") (Join-Path $deltaDst "shaders") /E | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy delta shaders failed" }
robocopy (Join-Path $deltaSrc "fonts") (Join-Path $deltaDst "fonts") /E | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy delta fonts failed" }
[System.IO.File]::WriteAllText(
    (Join-Path $stage "bin\delta.conf"),
    "../delta`n../assets`n",
    [System.Text.Encoding]::ASCII)

# assets: game content (unused\ backfire clips are not loaded by the game).
robocopy (Join-Path $root "assets") (Join-Path $stage "assets") /E /XD unused | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy assets failed" }

# es: the scripting library definitions.
robocopy (Join-Path $root "es") (Join-Path $stage "es") /E | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy es failed" }

# Docs at the zip root (MIT license notice + instructions + script docs).
Copy-Item (Join-Path $root "README.md") $stage
Copy-Item (Join-Path $root "LICENSE") $stage
Copy-Item (Join-Path $root "CHANGELOG.md") $stage
Copy-Item (Join-Path $root "SCRIPT_REFERENCE.md") $stage
Copy-Item (Join-Path $root "FEATURES.md") $stage

Compress-Archive -Path $stage -DestinationPath $zipPath -CompressionLevel Optimal

$size = [Math]::Round((Get-Item $zipPath).Length / 1MB, 1)
Write-Host "Release zip: $zipPath ($size MB)"
Write-Host "Layout: $name\bin\engine-sim-app.exe (+ delta.conf), $name\delta\..., $name\assets\..., $name\es\..."
