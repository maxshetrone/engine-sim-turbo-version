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

# FFmpeg (dependencies\libraries\ffmpeg, fetched by setup-dependencies.ps1)
# turns on the video recorder ([Insert] -> workspace\video_capture\*.mp4,
# DTV=ON); without it the build simply has no video recording.
$ffmpegDir = Join-Path $src "dependencies\libraries\ffmpeg"
if (Test-Path (Join-Path $ffmpegDir "lib\avcodec.lib")) {
    cmake -S $src -B $build -DCMAKE_BUILD_TYPE=Release '-DCMAKE_POLICY_VERSION_MINIMUM=3.5' -DDTV=ON `
        "-DAVCODEC_INCLUDE_DIR=$ffmpegDir\include" "-DAVCODEC_LIBRARY=$ffmpegDir\lib\avcodec.lib" `
        "-DAVFORMAT_INCLUDE_DIR=$ffmpegDir\include" "-DAVFORMAT_LIBRARY=$ffmpegDir\lib\avformat.lib" `
        "-DAVUTIL_INCLUDE_DIR=$ffmpegDir\include" "-DAVUTIL_LIBRARY=$ffmpegDir\lib\avutil.lib" `
        "-DAVDEVICE_INCLUDE_DIR=$ffmpegDir\include" "-DAVDEVICE_LIBRARY=$ffmpegDir\lib\avdevice.lib" `
        "-DSWSCALE_LIBRARY=$ffmpegDir\lib\swscale.lib" "-DSWRESAMPLE_LIBRARY=$ffmpegDir\lib\swresample.lib"
}
else {
    Write-Host "FFmpeg not found in dependencies\libraries\ffmpeg - building without video recording (DTV=OFF)."
    cmake -S $src -B $build -DCMAKE_BUILD_TYPE=Release '-DCMAKE_POLICY_VERSION_MINIMUM=3.5' -DDTV=OFF
}
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

cmake --build $build --config Release --target engine-sim-app turbo-check
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

Write-Host ""
Write-Host "Build finished. Copy the executables into bin\ (see README.md):"
Write-Host "  $build\Release\engine-sim-app.exe -> $src\bin\"
Write-Host "  $build\Release\turbo-check.exe    -> $src\bin\"
if (Test-Path (Join-Path $ffmpegDir "lib\avcodec.lib")) {
    Write-Host "Video recording also needs the FFmpeg DLLs next to the exe:"
    Write-Host "  $ffmpegDir\bin\*.dll -> $src\bin\"
}
