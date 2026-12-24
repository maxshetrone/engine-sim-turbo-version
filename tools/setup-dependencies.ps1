# Fetches the dependency repositories used by Engine Simulator.
#
# They belong to AngeTheGreat (https://github.com/ange-yaghi) and are pinned
# to the same commits as the original Engine Simulator v0.1.12a source, so a
# fresh clone of this repository can be built.
#
# Usage (from the repository root):
#   powershell -ExecutionPolicy Bypass -File tools\setup-dependencies.ps1

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$deps = Join-Path $root "dependencies\submodules"

$dependencies = @(
    @{ Name = "delta-studio";                Url = "https://github.com/ange-yaghi/delta-studio.git";                Commit = "b7d0a046733b924d12706baf1e5e59ba427aa7b1" },
    @{ Name = "simple-2d-constraint-solver"; Url = "https://github.com/ange-yaghi/simple-2d-constraint-solver.git"; Commit = "e009f4ff1c9c4c5874e865e893cdb62e208fb2b3" },
    @{ Name = "direct-to-video";             Url = "https://github.com/ange-yaghi/direct-to-video.git";             Commit = "19f939c88d740d9e42755d6191daff5719be198f" },
    @{ Name = "csv-io";                      Url = "https://github.com/ange-yaghi/csv-io.git";                      Commit = "2112c55e1e831c8f7a1b91de23722b7926ad3d00" },
    @{ Name = "piranha";                     Url = "https://github.com/ange-yaghi/piranha.git";                     Commit = "432f0b122bb1663b686c553c7e7269300afac3bc" }
)

New-Item -ItemType Directory -Path $deps -Force | Out-Null

foreach ($dep in $dependencies) {
    $dir = Join-Path $deps $dep.Name

    if (-not (Test-Path (Join-Path $dir ".git"))) {
        if (Test-Path $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
        Write-Host "Cloning $($dep.Name)..."
        git clone --quiet $dep.Url $dir
        if ($LASTEXITCODE -ne 0) { throw "Failed to clone $($dep.Name)" }
    }

    Push-Location $dir
    git checkout --quiet $dep.Commit 2>$null
    if ($LASTEXITCODE -ne 0) {
        git fetch --quiet origin
        git checkout --quiet $dep.Commit
    }
    if ($LASTEXITCODE -ne 0) { Pop-Location; throw "Failed to check out $($dep.Name) at $($dep.Commit)" }
    Pop-Location
}

# Build fix for piranha needed by engine-sim (std::filesystem path check).
$patch = Join-Path $root "patches\piranha_boost_compat.patch"
Push-Location (Join-Path $deps "piranha")
git apply --reverse --check $patch 2>$null
if ($LASTEXITCODE -ne 0) {
    git apply $patch
    if ($LASTEXITCODE -ne 0) { Pop-Location; throw "Failed to apply piranha patch" }
}
Pop-Location

# direct-to-video: FFmpeg 5+ compatibility (const AVCodec / AVOutputFormat) and
# wall-clock frame timestamps (the video plays in real time whatever frame
# rate the game renders at). Needed for the [Insert] video recorder.
$dtvPatch = Join-Path $root "patches\direct-to-video_ffmpeg8.patch"
Push-Location (Join-Path $deps "direct-to-video")
git apply --reverse --check $dtvPatch 2>$null
if ($LASTEXITCODE -ne 0) {
    git apply $dtvPatch
    if ($LASTEXITCODE -ne 0) { Pop-Location; throw "Failed to apply direct-to-video patch" }
}
Pop-Location

# FFmpeg (video recording): direct-to-video links against FFmpeg. The BtbN
# win64 GPL *shared* build has the headers, the MSVC import libraries
# (.lib) and the runtime DLLs (libx264 included, so the H.264 encoder is
# available without a GPU). Goes into dependencies\libraries\ffmpeg (not
# tracked by git). Skipped when it is already there.
$ffmpegDir = Join-Path $root "dependencies\libraries\ffmpeg"
if (-not (Test-Path (Join-Path $ffmpegDir "lib\avcodec.lib"))) {
    $ffmpegUrl = "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-n8.1-latest-win64-gpl-shared-8.1.zip"
    $ffZip = Join-Path $env:TEMP "ffmpeg-n8.1-win64-gpl-shared.zip"
    $ffTmp = Join-Path $env:TEMP "ffmpeg_extract"
    Write-Host "Downloading FFmpeg (video recording)..."
    Invoke-WebRequest -Uri $ffmpegUrl -OutFile $ffZip -UseBasicParsing
    if (Test-Path $ffTmp) { Remove-Item -LiteralPath $ffTmp -Recurse -Force }
    Expand-Archive -Path $ffZip -DestinationPath $ffTmp
    $inner = Get-ChildItem $ffTmp -Directory | Select-Object -First 1
    New-Item -ItemType Directory -Path $ffmpegDir -Force | Out-Null
    Copy-Item (Join-Path $inner.FullName "*") $ffmpegDir -Recurse -Force
    Remove-Item -LiteralPath $ffTmp -Recurse -Force
    Write-Host "FFmpeg extracted to dependencies\libraries\ffmpeg"
}

Write-Host "Dependencies are ready."
