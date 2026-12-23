param(
    [Parameter(Mandatory=$true)][string]$qt_bin,
    [Parameter(Mandatory=$true)][string]$binary,
    [ValidateSet('Release','Debug','RelWithDebInfo','MinSizeRel')][string]$configuration = 'Release',
    [Parameter(Mandatory=$true)][string]$compiler
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# Deploy only runtime dependencies selected from this executable, never the whole SDK.
$qt_bin = (Resolve-Path -LiteralPath $qt_bin).Path
$binary = (Resolve-Path -LiteralPath $binary).Path
$destination = Split-Path $binary -Parent
$deployment_tool = Join-Path $qt_bin 'windeployqt.exe'
if (-not (Test-Path -LiteralPath $deployment_tool -PathType Leaf)) {
    throw "windeployqt.exe is missing from the selected MSVC Qt SDK: $qt_bin"
}
$deploy_mode = if ($configuration -eq 'Debug') { '--debug' } else { '--release' }
& $deployment_tool $deploy_mode --no-compiler-runtime --no-translations `
    --no-system-d3d-compiler --no-opengl-sw --dir $destination $binary
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed: $LASTEXITCODE" }
$platforms = Join-Path $destination 'platforms'
New-Item -ItemType Directory -Path $platforms -Force | Out-Null
$plugin_name = if ($configuration -eq 'Debug') { 'qoffscreend.dll' } else { 'qoffscreen.dll' }
$offscreen = Join-Path (Split-Path $qt_bin -Parent) "plugins\platforms\$plugin_name"
if (-not (Test-Path -LiteralPath $offscreen -PathType Leaf)) { throw "Qt offscreen test plugin is missing: $offscreen" }
Copy-Item -LiteralPath $offscreen -Destination $platforms -Force

if ($configuration -ne 'Debug') {
    # App-local release CRT deployment: users need neither Visual Studio nor a Qt installer.
    $vc_root = Split-Path $compiler -Parent
    while ($vc_root -and (Split-Path $vc_root -Leaf) -ne 'VC') {
        $next = Split-Path $vc_root -Parent
        if ($next -eq $vc_root) { break }
        $vc_root = $next
    }
    $redist_root = if ($vc_root) { Join-Path $vc_root 'Redist\MSVC' } else { '' }
    $candidates = @()
    if ($redist_root -and (Test-Path -LiteralPath $redist_root)) {
        # VS may expose numeric folders and toolset aliases such as v145. Neither
        # the name nor enumeration order is a reliable runtime version.
        foreach ($version in Get-ChildItem -LiteralPath $redist_root -Directory) {
            $architecture = Join-Path $version.FullName 'x64'
            if (Test-Path -LiteralPath $architecture) {
                $candidates += @(Get-ChildItem -LiteralPath $architecture -Directory -Filter 'Microsoft.VC*.CRT')
            }
        }
    }
    if ($env:VCToolsRedistDir) {
        $architecture = Join-Path $env:VCToolsRedistDir 'x64'
        if (Test-Path -LiteralPath $architecture) {
            $candidates += @(Get-ChildItem -LiteralPath $architecture -Directory -Filter 'Microsoft.VC*.CRT')
        }
    }
    $crt = $candidates | Where-Object {
        (Test-Path -LiteralPath (Join-Path $_.FullName 'vcruntime140.dll')) -and
        (Test-Path -LiteralPath (Join-Path $_.FullName 'msvcp140.dll'))
    } | Sort-Object {
        $details = [Diagnostics.FileVersionInfo]::GetVersionInfo((Join-Path $_.FullName 'vcruntime140.dll'))
        [version]::new($details.FileMajorPart, $details.FileMinorPart,
                       $details.FileBuildPart, $details.FilePrivatePart)
    } -Descending | Select-Object -First 1
    if (-not $crt) {
        throw 'Visual C++ x64 release CRT redistributable files are missing. Add them through Visual Studio Build Tools.'
    }
    Get-ChildItem -LiteralPath $crt.FullName -File -Filter '*.dll' | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $destination -Force
    }
}
$qt_version = & (Join-Path $qt_bin 'qmake.exe') -query QT_VERSION
if ($LASTEXITCODE -ne 0) { throw 'Could not query the selected Qt SDK version.' }
[IO.File]::WriteAllText((Join-Path $destination 'qt.conf'), "[Paths]`nPrefix=.`nPlugins=.`n", [Text.UTF8Encoding]::new($false))
if ([IO.Path]::GetFileName($binary) -eq 'astrozip_gui.exe') {
    $metadata = @{ frontend='Qt Widgets'; qt_version=([string]$qt_version).Trim(); configuration=$configuration }
    [IO.File]::WriteAllText((Join-Path $destination 'astrozip-qt-runtime.json'),
        ($metadata | ConvertTo-Json), [Text.UTF8Encoding]::new($false))
}
Write-Host "Deployed shared Qt runtime beside $([IO.Path]::GetFileName($binary))."
