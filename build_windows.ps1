param(
    [Alias('VcpkgRoot')][string]$vcpkg_root = $env:VCPKG_ROOT,
    [string]$qt_prefix = (Join-Path $env:LOCALAPPDATA 'AstroZip\Qt\6.8.3\msvc2022_64'),
    [string]$build_dir = 'build-qt'
)
$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot 'tools\build_qt_windows.ps1') `
    -vcpkg_root $vcpkg_root -qt_prefix $qt_prefix -build_dir $build_dir
