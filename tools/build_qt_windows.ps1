param(
    [string]$qt_prefix = (Join-Path $env:LOCALAPPDATA 'AstroZip\Qt\6.8.3\msvc2022_64'),
    [string]$build_dir = 'build-qt',
    [string]$vcpkg_root = $env:VCPKG_ROOT
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') { throw 'Run this helper on Windows.' }
$project = Split-Path $PSScriptRoot -Parent
if (-not $vcpkg_root) {
    # Reuse the known working toolchain from the user's existing native build.
    $old_cache = Join-Path $project 'build\CMakeCache.txt'
    if (Test-Path -LiteralPath $old_cache) {
        foreach ($line in Get-Content -LiteralPath $old_cache) {
            if ($line -match '^CMAKE_TOOLCHAIN_FILE:[^=]+=(.+)[/\\]scripts[/\\]buildsystems[/\\]vcpkg\.cmake$') {
                $vcpkg_root = $Matches[1]
            }
        }
    }
}
if (-not $vcpkg_root) { throw 'Set VCPKG_ROOT or pass -vcpkg_root with the existing vcpkg checkout.' }
$toolchain = Join-Path $vcpkg_root 'scripts\buildsystems\vcpkg.cmake'
if (-not (Test-Path -LiteralPath $toolchain)) { throw 'The vcpkg toolchain file is missing.' }
if (-not (Test-Path -LiteralPath (Join-Path $qt_prefix 'lib\cmake\Qt6\Qt6Config.cmake'))) {
    throw 'Run tools/setup_qt_windows.ps1 first, or pass -qt_prefix for a shared MSVC x64 Qt SDK.'
}
Push-Location $project
try {
    cmake -S . -B $build_dir -A x64 "-DCMAKE_TOOLCHAIN_FILE=$toolchain" `
        -DVCPKG_TARGET_TRIPLET=x64-windows-static "-DCMAKE_PREFIX_PATH=$qt_prefix" `
        -DBUILD_QT_GUI=ON -DBUILD_WINDOWS_GUI=ON -DBUILD_TESTING=ON
    if ($LASTEXITCODE -ne 0) { throw 'Qt GUI configuration failed.' }
    cmake --build $build_dir --config Release --parallel
    if ($LASTEXITCODE -ne 0) { throw 'Qt GUI build failed.' }
    ctest --test-dir $build_dir -C Release --output-on-failure
    if ($LASTEXITCODE -ne 0) { throw 'Tests failed; do not publish this build.' }
    Write-Host "GUI: $project\$build_dir\Release\astrozip_gui.exe"
} finally { Pop-Location }
