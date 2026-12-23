param(
    [string]$qt_root = (Join-Path $env:LOCALAPPDATA 'AstroZip\Qt'),
    [switch]$include_source
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT') { throw 'Run this helper on Windows.' }
$qt_root = [IO.Path]::GetFullPath($qt_root)
$qt_version = '6.8.3'
$qt_prefix = Join-Path $qt_root "$qt_version\msvc2022_64"
if (-not (Test-Path -LiteralPath (Join-Path $qt_prefix 'bin\windeployqt.exe'))) {
    python -m pip install aqtinstall==3.3.0
    if ($LASTEXITCODE -ne 0) { throw 'Could not install the Qt SDK downloader.' }
    python -m aqt install-qt windows desktop $qt_version win64_msvc2022_64 `
        --archives qtbase qttools -O $qt_root
    if ($LASTEXITCODE -ne 0) { throw 'Qt MSVC x64 SDK download failed.' }
}
if ($include_source) {
    $source = Join-Path $qt_root "$qt_version\Src\qtbase"
    if (-not (Test-Path -LiteralPath (Join-Path $source '.cmake.conf'))) {
        python -m pip install aqtinstall==3.3.0
        if ($LASTEXITCODE -ne 0) { throw 'Could not install the Qt source downloader.' }
        python -m aqt install-src windows desktop $qt_version --archives qtbase -O $qt_root
        if ($LASTEXITCODE -ne 0) { throw 'Matching Qt source download failed.' }
    }
}
Write-Host "Qt SDK ready: $qt_prefix"
Write-Host 'Build and test first; matching Qt source is required only for packaging a redistributable release.'
Write-Host ('Use: .\tools\build_qt_windows.ps1 -qt_prefix "' + $qt_prefix + '"')
