# Exercise the real deployment script with isolated SDK/CRT fixtures, not a system installation.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = Join-Path ([IO.Path]::GetTempPath()) ('AstroZip-deploy-test-' + [guid]::NewGuid().ToString())
$saved_redist = $env:VCToolsRedistDir
$project = Split-Path $PSScriptRoot -Parent
try {
    $sdk = Join-Path $root 'sdk'
    $qt_bin = Join-Path $sdk 'bin'
    $platforms = Join-Path $sdk 'plugins/platforms'
    New-Item -ItemType Directory -Path $qt_bin,$platforms -Force | Out-Null
    [IO.File]::WriteAllText((Join-Path $platforms 'qoffscreen.dll'), 'isolated test plugin')
    if ($env:OS -eq 'Windows_NT') {
        Write-Host 'This fixture runner uses POSIX executable stubs; native Windows behavior is covered by Qt CTest.'
        return
    }
    [IO.File]::WriteAllText((Join-Path $qt_bin 'windeployqt.exe'), "#!/bin/sh`nexit 0`n")
    [IO.File]::WriteAllText((Join-Path $qt_bin 'qmake.exe'), "#!/bin/sh`necho 6.8.3`n")
    & chmod +x (Join-Path $qt_bin 'windeployqt.exe') (Join-Path $qt_bin 'qmake.exe')
    foreach ($layout in @('numeric','toolset-alias','mixed','environment')) {
        $base = Join-Path $root $layout
        $vc = Join-Path $base 'VC'
        $output = Join-Path $base 'output'
        New-Item -ItemType Directory -Path $output -Force | Out-Null
        $binary = Join-Path $output 'astrozip_gui.exe'
        [IO.File]::WriteAllText($binary, 'isolated executable fixture')
        $directories = switch ($layout) {
            'numeric'       { @(Join-Path $vc 'Redist/MSVC/14.51.36231/x64/Microsoft.VC145.CRT') }
            'toolset-alias' { @(Join-Path $vc 'Redist/MSVC/v145/x64/Microsoft.VC145.CRT') }
            'mixed'        { @(Join-Path $vc 'Redist/MSVC/14.51.36231/x64/Microsoft.VC145.CRT'); @(Join-Path $vc 'Redist/MSVC/v145/x64/Microsoft.VC145.CRT') }
            'environment'  { @(Join-Path $base 'custom-redist/x64/Microsoft.VC145.CRT') }
        }
        $env:VCToolsRedistDir = if ($layout -eq 'environment') { Join-Path $base 'custom-redist' } else { $null }
        foreach ($directory in $directories) {
            New-Item -ItemType Directory -Path $directory -Force | Out-Null
            foreach ($dll in @('vcruntime140.dll','msvcp140.dll','vcruntime140_1.dll')) {
                [IO.File]::WriteAllText((Join-Path $directory $dll), 'isolated CRT fixture')
            }
        }
        & (Join-Path $project 'tools/deploy_qt_windows.ps1') -qt_bin $qt_bin -binary $binary `
            -compiler (Join-Path $vc 'Tools/MSVC/14.51.36231/bin/Hostx64/x64/cl.exe')
        foreach ($file in @('vcruntime140.dll','msvcp140.dll','vcruntime140_1.dll',
                             'platforms/qoffscreen.dll','qt.conf','astrozip-qt-runtime.json')) {
            if (-not (Test-Path -LiteralPath (Join-Path $output $file))) {
                throw "Missing deployed file for ${layout}: $file"
            }
        }
        Write-Host "PASS CRT discovery: $layout"
    }
} finally {
    $env:VCToolsRedistDir = $saved_redist
    if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force }
}
