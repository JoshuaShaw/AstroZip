param(
    [ValidatePattern('^\d+\.\d+\.\d+-(preview|beta|rc)\.\d+$')]
    [string]$release_version = '1.4.0-preview.4',
    [string]$build_dir = '',
    [string]$vcpkg_installed_dir = '',
    [string]$qt_source_dir = ''
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'


# Write portable UTF-8 documents without a byte-order mark.
function write_utf8([string]$path, [string]$content) {
    [IO.File]::WriteAllText($path, $content, [Text.UTF8Encoding]::new($false))
}


# Accept only native Windows x64 executables and DLLs, not accidentally selected debug/test files.
function assert_x64_pe([string]$path) {
    $bytes = [IO.File]::ReadAllBytes($path)
    if ($bytes.Length -lt 64 -or $bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) {
        throw "Not a Windows PE binary: $path"
    }
    $offset = [BitConverter]::ToInt32($bytes, 0x3C)
    if ($offset -lt 0 -or $offset -gt $bytes.Length - 6 -or
        [BitConverter]::ToUInt32($bytes, $offset) -ne 0x4550 -or
        [BitConverter]::ToUInt16($bytes, $offset + 4) -ne 0x8664) {
        throw "Not an x64 PE binary: $path"
    }
}


# Visual Studio generators may store compiler discovery only in CMakeCXXCompiler.cmake.
function find_cmake_compiler([string]$cache_path) {
    $cache_text = Get-Content -LiteralPath $cache_path -Raw -Encoding utf8
    $cached = [regex]::Match($cache_text, '(?m)^CMAKE_CXX_COMPILER:[^=]+=(.+)$')
    if ($cached.Success) {
        $compiler_path = $cached.Groups[1].Value.Trim()
        if (Test-Path -LiteralPath $compiler_path -PathType Leaf) { return $compiler_path }
    }
    $files_root = Join-Path (Split-Path $cache_path -Parent) 'CMakeFiles'
    $version_parts = @()
    foreach ($part in @('MAJOR','MINOR','PATCH')) {
        $value = [regex]::Match($cache_text, ('(?m)^CMAKE_CACHE_' + $part + '_VERSION:[^=]+=(\d+)\s*$'))
        if ($value.Success) { $version_parts += $value.Groups[1].Value }
    }
    $configurations = @()
    if ($version_parts.Count -eq 3) {
        # Do not pick stale compiler discovery left by another CMake version.
        $configurations = @(Join-Path (Join-Path $files_root ($version_parts -join '.')) 'CMakeCXXCompiler.cmake')
    } elseif (Test-Path -LiteralPath $files_root -PathType Container) {
        $versions = @(Get-ChildItem -LiteralPath $files_root -Directory | Where-Object {
            $parsed_version = $null
            [version]::TryParse($_.Name, [ref]$parsed_version)
        } | Sort-Object { [version]$_.Name } -Descending)
        $configurations = @($versions | ForEach-Object { Join-Path $_.FullName 'CMakeCXXCompiler.cmake' })
    }
    foreach ($configuration in $configurations) {
        if (-not (Test-Path -LiteralPath $configuration -PathType Leaf)) { continue }
        $text = Get-Content -LiteralPath $configuration -Raw -Encoding utf8
        $discovered = [regex]::Match($text, '(?m)^\s*set\(CMAKE_CXX_COMPILER\s+"([^"\r\n]+)"\s*\)')
        if ($discovered.Success) {
            $compiler_path = $discovered.Groups[1].Value.Replace('\\', '\')
            if (Test-Path -LiteralPath $compiler_path -PathType Leaf) { return $compiler_path }
        }
    }
    throw "Cannot locate the build compiler in CMakeCache.txt or CMakeFiles. Reconfigure the selected build directory: $(Split-Path $cache_path -Parent)"
}


# Locate the actual build tool from the cache, generated compiler discovery or developer shell.
function find_dumpbin([string]$cache_path) {
    foreach ($line in Get-Content -LiteralPath $cache_path -Encoding utf8) {
        if ($line -match '^CMAKE_(CXX_COMPILER|LINKER):FILEPATH=(.+)$') {
            $candidate = Join-Path (Split-Path $Matches[2] -Parent) 'dumpbin.exe'
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
    }
    $compiler_path = find_cmake_compiler $cache_path
    $candidate = Join-Path (Split-Path $compiler_path -Parent) 'dumpbin.exe'
    if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
    $command = Get-Command dumpbin.exe -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    throw 'dumpbin.exe was not found. Run from the Visual Studio Developer PowerShell used for the build.'
}


# Verify that the statically linked build needs only bundled or Windows-provided DLLs.
function inspect_dependencies([string]$tool_path, [string]$binary_path, [string]$bundle_directory = '') {
    $output = & $tool_path /DEPENDENTS $binary_path 2>&1
    if ($LASTEXITCODE -ne 0) { throw "Dependency inspection failed: $binary_path" }
    $names = @($output | ForEach-Object {
        if ([string]$_ -match '^\s*([A-Za-z0-9_.-]+\.dll)\s*$') { $Matches[1].ToLowerInvariant() }
    } | Sort-Object -Unique)
    if (-not $names.Count) { throw "No DLL imports found while inspecting $binary_path" }
    $system_dlls = @('kernel32.dll','kernelbase.dll','ntdll.dll','user32.dll','gdi32.dll',
        'gdi32full.dll','advapi32.dll','shell32.dll','ole32.dll','oleaut32.dll','combase.dll',
        'comctl32.dll','comdlg32.dll','shlwapi.dll','shcore.dll','ws2_32.dll','rpcrt4.dll',
        'crypt32.dll','bcrypt.dll','bcryptprimitives.dll','secur32.dll','version.dll',
        'winmm.dll','winhttp.dll','wininet.dll','iphlpapi.dll','dnsapi.dll','normaliz.dll',
        'uxtheme.dll','dwmapi.dll','msvcrt.dll','ucrtbase.dll','setupapi.dll','userenv.dll',
        'profapi.dll','powrprof.dll','netapi32.dll','dbghelp.dll','imm32.dll','wtsapi32.dll',
        'opengl32.dll','d3d11.dll','d3d12.dll','d3d9.dll','dxgi.dll','dwrite.dll','d2d1.dll',
        'dcomp.dll','d3dcompiler_47.dll','msimg32.dll','wintrust.dll','imagehlp.dll','hid.dll',
        'cfgmgr32.dll','dinput8.dll','windowscodecs.dll','propsys.dll','ncrypt.dll','mpr.dll',
        'uiautomationcore.dll','dxcore.dll','authz.dll','netutils.dll','winspool.drv','oleacc.dll','dwmapi.dll','winhttp.dll',
        'win32u.dll','wldap32.dll','srvcli.dll','sspicli.dll','dhcpcsvc.dll','cryptbase.dll')
    foreach ($name in $names) {
        if ($name -in $system_dlls -or $name -eq 'astrozip_shell.dll' -or
            $name -like 'api-ms-win-*.dll' -or $name -like 'ext-ms-*.dll') { continue }
        if ($bundle_directory -and (Test-Path -LiteralPath (Join-Path $bundle_directory $name) -PathType Leaf)) { continue }
        throw "Unbundled runtime dependency $name in $binary_path."
    }
    return $names
}


# Copy a tree of approved project material while excluding private keys and build output.
function copy_source_tree([string]$source_path, [string]$destination_path) {
    New-Item -ItemType Directory -Path $destination_path -Force | Out-Null
    foreach ($item in Get-ChildItem -LiteralPath $source_path -Force) {
        if (($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "Review source reparse point before packaging: $($item.FullName)"
        }
        if ($item.PSIsContainer) {
            if ($item.Name -in @('.git','.vscode','__pycache__','.venv','node_modules','license_evidence') -or
                $item.Name -like 'build*') { continue }
            copy_source_tree $item.FullName (Join-Path $destination_path $item.Name)
        } else {
            if ($item.Extension.ToLowerInvariant() -in @('.pfx','.p12','.key','.pem','.cer',
                '.msix','.appx','.exe','.dll','.lib','.obj','.pdb','.pyc','.tmp')) { continue }
            Copy-Item -LiteralPath $item.FullName -Destination $destination_path
        }
    }
}


# Create a ZIP with one named root, including dotfiles used by GitHub Actions.
function create_zip([string]$directory, [string]$destination) {
    [IO.Compression.ZipFile]::CreateFromDirectory($directory, $destination,
        [IO.Compression.CompressionLevel]::Optimal, $true)
    $archive = [IO.Compression.ZipFile]::OpenRead($destination)
    try {
        foreach ($entry in $archive.Entries) {
            if ($entry.FullName -match '(?i)\.(pfx|p12|key|pem|cer|msix|appx)$') {
                throw "Unexpected development certificate/package in ZIP: $($entry.FullName)"
            }
        }
    } finally { $archive.Dispose() }
}


# Collect end-user files, exact installed notices, source snapshot and release checksums.
$work_dir = $null
try {
    if ($env:OS -ne 'Windows_NT') { throw 'Run this script on the Windows build machine.' }
    $project_dir = Split-Path $PSScriptRoot -Parent
    if (-not $build_dir) {
        $qt_build = Join-Path $project_dir 'build-qt'
        $build_dir = if (Test-Path -LiteralPath (Join-Path $qt_build 'CMakeCache.txt')) {
            $qt_build
        } else { Join-Path $project_dir 'build' }
    }
    $build_dir = (Resolve-Path -LiteralPath $build_dir).Path
    $binary_dir = Join-Path $build_dir 'Release'
    $cache_path = Join-Path $build_dir 'CMakeCache.txt'
    if (-not (Test-Path -LiteralPath $cache_path -PathType Leaf)) { throw 'CMakeCache.txt is missing.' }
    $cache = Get-Content -LiteralPath $cache_path -Raw -Encoding utf8
    if ($cache -notmatch '(?m)^VCPKG_TARGET_TRIPLET:[^=]+=x64-windows-static\s*$') {
        throw 'This release recipe requires VCPKG_TARGET_TRIPLET=x64-windows-static.'
    }
    if (-not $vcpkg_installed_dir) { $vcpkg_installed_dir = Join-Path $build_dir 'vcpkg_installed' }
    $vcpkg_installed_dir = (Resolve-Path -LiteralPath $vcpkg_installed_dir).Path
    $share_dir = Join-Path $vcpkg_installed_dir 'x64-windows-static\share'
    foreach ($port in @('blake3','cfitsio','expat','zlib','zstd')) {
        if (-not (Test-Path -LiteralPath (Join-Path $share_dir "$port\copyright") -PathType Leaf)) {
            throw "Installed dependency notice missing: $port/copyright"
        }
    }
    $required_binaries = @('astrozip.exe','astrozip_gui.exe','astrozip_shell.dll')
    foreach ($name in $required_binaries) { assert_x64_pe (Join-Path $binary_dir $name) }
    $cli_path = Join-Path $binary_dir 'astrozip.exe'
    $version_output = @(& $cli_path --version 2>&1)
    if ($LASTEXITCODE -ne 0) { throw 'astrozip.exe --version failed.' }
    $software_version = ($version_output -join ' ').Trim()
    $base_version = $release_version -replace '-.*$', ''
    if ($software_version -notmatch ('^AstroZip\s+' + [regex]::Escape($base_version) + '(?:-|\s)')) {
        throw "Release label $release_version does not match executable: $software_version"
    }
    $dumpbin = find_dumpbin $cache_path
    $dependency_report = @()
    foreach ($name in $required_binaries) {
        $dependencies = @(inspect_dependencies $dumpbin (Join-Path $binary_dir $name) $binary_dir)
        $dependency_report += "$name : $($dependencies -join ', ')"
    }
    $output_dir = Join-Path $build_dir 'release_packages'
    New-Item -ItemType Directory -Path $output_dir -Force | Out-Null
    $binary_stem = "AstroZip-$release_version-windows-x64"
    $source_stem = "AstroZip-$release_version-source"
    $binary_zip = Join-Path $output_dir "$binary_stem.zip"
    $source_zip = Join-Path $output_dir "$source_stem.zip"
    $checksum_path = Join-Path $output_dir "AstroZip-$release_version-SHA256SUMS.txt"
    $release_notes_path = Join-Path $output_dir "AstroZip-$release_version-release-notes.md"
    foreach ($path in @($binary_zip,$source_zip,$checksum_path,$release_notes_path)) {
        if (Test-Path -LiteralPath $path) { throw "Output already exists; choose a new preview number or move the old output: $path" }
    }
    $work_dir = Join-Path $output_dir ('.staging_' + [guid]::NewGuid().ToString('N'))
    $binary_stage = Join-Path $work_dir $binary_stem
    $source_stage = Join-Path $work_dir $source_stem
    New-Item -ItemType Directory -Path $binary_stage,$source_stage | Out-Null
    foreach ($name in $required_binaries) {
        Copy-Item -LiteralPath (Join-Path $binary_dir $name) -Destination $binary_stage
    }
    $qt_enabled = $cache -match '(?m)^BUILD_QT_GUI:BOOL=ON\s*$'
    if ($qt_enabled) {
        $qt_config = [regex]::Match($cache, '(?m)^Qt6_DIR:[^=]+=(.+)$')
        if (-not $qt_config.Success) { throw 'Qt6_DIR is missing from the selected build cache.' }
        $qt_prefix = [IO.Path]::GetFullPath((Join-Path $qt_config.Groups[1].Value.Trim() '..\..\..'))
        $qt_bin = Join-Path $qt_prefix 'bin'
        $compiler_path = find_cmake_compiler $cache_path
        & (Join-Path $PSScriptRoot 'deploy_qt_windows.ps1') -qt_bin $qt_bin `
            -binary (Join-Path $binary_stage 'astrozip_gui.exe') -configuration Release `
            -compiler $compiler_path
        if (-not $qt_source_dir) { $qt_source_dir = Join-Path (Split-Path $qt_prefix -Parent) 'Src\qtbase' }
        if (-not (Test-Path -LiteralPath $qt_source_dir -PathType Container)) {
            throw 'Matching Qt source is missing. Run tools/setup_qt_windows.ps1 -include_source before packaging, or pass -qt_source_dir.'
        }
        $qt_source_dir = (Resolve-Path -LiteralPath $qt_source_dir).Path
        $qt_version = ([string](& (Join-Path $qt_bin 'qmake.exe') -query QT_VERSION)).Trim()
        if ($LASTEXITCODE -ne 0 -or -not $qt_version) { throw 'Qt SDK version query failed.' }
        $source_config = Join-Path $qt_source_dir '.cmake.conf'
        if (-not (Test-Path -LiteralPath $source_config) -or
            (Get-Content -LiteralPath $source_config -Raw) -notmatch ('"' + [regex]::Escape($qt_version) + '"')) {
            throw 'Provide the matching unmodified Qt base source directory for this SDK.'
        }
        if (-not (Test-Path -LiteralPath (Join-Path $qt_source_dir 'LICENSES\LGPL-3.0-only.txt'))) {
            throw 'The selected Qt source has no LGPLv3 license text.'
        }
        $qt_source_name = "qtbase-$qt_version-source.zip"
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::CreateFromDirectory($qt_source_dir, (Join-Path $binary_stage $qt_source_name),
            [IO.Compression.CompressionLevel]::Optimal, $true)
        New-Item -ItemType Directory -Path (Join-Path $binary_stage 'licenses') -Force | Out-Null
        Copy-Item -LiteralPath (Join-Path $qt_source_dir 'LICENSES') -Destination (Join-Path $binary_stage 'licenses\Qt-LICENSES') -Recurse
        Copy-Item -LiteralPath (Join-Path $project_dir 'README-Desktop.md') -Destination $binary_stage
        write_utf8 (Join-Path $binary_stage 'Qt-NOTICE.txt') @"
This GUI dynamically links Qt $qt_version Core, Gui and Widgets under LGPLv3.
Copyright (C) The Qt Company Ltd. and other contributors.
License texts: licenses/Qt-LICENSES. Matching unmodified Qt base source and its
third-party notices are included in $qt_source_name. See README-Desktop.md for
rebuilding/replacing Qt. AstroZip source remains MIT licensed.
Qt and Microsoft release CRT DLLs are deployed app-locally; no Qt installation
or compiler is required on the user's Windows computer.
"@
        write_utf8 (Join-Path $binary_stage 'Microsoft-Runtime-NOTICE.txt') @"
This download includes Microsoft Visual C++ release runtime redistributable DLLs
from the Visual Studio Build Tools used to build the GUI. Microsoft retains all
rights in those files; the AstroZip MIT license does not relicense them.
https://learn.microsoft.com/cpp/windows/redistributing-visual-cpp-files
"@
        $dependency_report = @()
        $runtime_binaries = @(Get-ChildItem -LiteralPath $binary_stage -File -Recurse | Where-Object {
            $_.Extension -in @('.exe','.dll')
        })
        foreach ($runtime_binary in $runtime_binaries) {
            assert_x64_pe $runtime_binary.FullName
            $dependencies = @(inspect_dependencies $dumpbin $runtime_binary.FullName $binary_stage)
            $dependency_report += "$($runtime_binary.FullName.Substring($binary_stage.Length + 1)) : $($dependencies -join ', ')"
        }
        # Launch a relocated copy without Qt SDK/plugin environment overrides.
        $saved_environment = @{}
        foreach ($variable in @('PATH','QT_PLUGIN_PATH','QT_QPA_PLATFORM_PLUGIN_PATH','QT_QPA_PLATFORM')) {
            $saved_environment[$variable] = [Environment]::GetEnvironmentVariable($variable, 'Process')
        }
        try {
            $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
            Remove-Item Env:QT_PLUGIN_PATH, Env:QT_QPA_PLATFORM_PLUGIN_PATH -ErrorAction SilentlyContinue
            $env:QT_QPA_PLATFORM = 'offscreen'
            $probe = Start-Process -FilePath (Join-Path $binary_stage 'astrozip_gui.exe') `
                -ArgumentList '--self-test' -PassThru
            if (-not $probe.WaitForExit(30000)) { $probe.Kill(); throw 'Relocated Qt GUI startup check timed out.' }
            if ($probe.ExitCode -ne 0) { throw "Relocated Qt GUI startup check failed: $($probe.ExitCode)" }
        } finally {
            foreach ($variable in $saved_environment.Keys) {
                [Environment]::SetEnvironmentVariable($variable, $saved_environment[$variable], 'Process')
            }
        }
    }
    foreach ($name in @('install_shell.ps1','trust_shell_certificate.ps1')) {
        Copy-Item -LiteralPath (Join-Path $project_dir "tools\$name") -Destination $binary_stage
    }
    Copy-Item -LiteralPath (Join-Path $project_dir 'packaging\windows') -Destination (Join-Path $binary_stage 'shell_package') -Recurse
    foreach ($name in @('LICENSE','THIRD_PARTY_NOTICES.md')) {
        Copy-Item -LiteralPath (Join-Path $project_dir $name) -Destination $binary_stage
    }
    Copy-Item -LiteralPath (Join-Path $project_dir 'licenses') -Destination $binary_stage -Recurse -Force
    $third_party_dir = Join-Path $binary_stage 'licenses\third_party'
    New-Item -ItemType Directory -Path $third_party_dir -Force | Out-Null
    foreach ($port_dir in Get-ChildItem -LiteralPath $share_dir -Directory) {
        $notice_files = @(Get-ChildItem -LiteralPath $port_dir.FullName -File | Where-Object {
            $_.Name -match '^(?i:copyright|licen[sc]e|copying|notice)(?:\..*|-.*)?$'
        })
        if (-not $notice_files.Count) { continue }
        $port_destination = Join-Path $third_party_dir $port_dir.Name
        New-Item -ItemType Directory -Path $port_destination | Out-Null
        foreach ($notice in $notice_files) {
            Copy-Item -LiteralPath $notice.FullName -Destination $port_destination
        }
    }
    $status_path = Join-Path $vcpkg_installed_dir 'vcpkg\status'
    if (-not (Test-Path -LiteralPath $status_path -PathType Leaf)) { throw 'Installed vcpkg version inventory is missing.' }
    $installed_records = @((Get-Content -LiteralPath $status_path -Raw) -split '\r?\n\r?\n' | Where-Object {
        $_ -match '(?m)^Architecture: x64-windows-static\s*$' -and $_ -match '(?m)^Status: install ok installed\s*$'
    })
    if (-not $installed_records.Count) { throw 'No installed x64-windows-static version records found.' }
    write_utf8 (Join-Path $binary_stage 'DEPENDENCY-VERSIONS.txt') ($installed_records -join "`r`n`r`n")
    write_utf8 (Join-Path $binary_stage 'RUNTIME-DEPENDENCIES.txt') ($dependency_report -join "`r`n")
    foreach ($directory in @('src','sdk','tests','tools','docs','assets','licenses','packaging','.github')) {
        $source = Join-Path $project_dir $directory
        if (Test-Path -LiteralPath $source -PathType Container) {
            copy_source_tree $source (Join-Path $source_stage $directory)
        }
    }
    foreach ($item in Get-ChildItem -LiteralPath $project_dir -File -Force) {
        if ($item.Name -in @('CMakeLists.txt','vcpkg.json','LICENSE','THIRD_PARTY_NOTICES.md',
            '.clang-format','.clang-tidy','.editorconfig','.gitattributes','.gitignore',
            'build_windows.ps1','build-windows.ps1','test_build.sh','test-build.sh','obsolete_files.txt') -or
            $item.Name -match '^README(?:[.-][A-Za-z-]+)?\.md$') {
            Copy-Item -LiteralPath $item.FullName -Destination $source_stage
        }
    }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    create_zip $source_stage $source_zip
    $source_hash = (Get-FileHash -LiteralPath $source_zip -Algorithm SHA256).Hash.ToLowerInvariant()
    $source_commit = 'not recorded'
    $source_dirty = 'unknown'
    if (Get-Command git -ErrorAction SilentlyContinue) {
        $commit_output = & git -C $project_dir rev-parse HEAD 2>$null
        if ($LASTEXITCODE -eq 0) {
            $source_commit = [string]$commit_output
            $status_output = @(& git -C $project_dir status --porcelain --untracked-files=all 2>$null)
            $source_dirty = [string]($status_output.Count -gt 0)
        }
    }
    write_utf8 (Join-Path $binary_stage 'BUILD-INFO.txt') @"
Release label: $release_version
Executable version: $software_version
Architecture: Windows x64
Git commit at packaging: $source_commit
Working tree has changes: $source_dirty
Source snapshot: $source_stem.zip
Source snapshot SHA256: $source_hash
The accompanying snapshot is the local source tree; confirm it matches the tested build before publication.
"@
    foreach ($guide_name in @('README-Windows.md','README-Windows.zh-CN.md')) {
        Copy-Item -LiteralPath (Join-Path $project_dir $guide_name) -Destination $binary_stage
    }
    create_zip $binary_stage $binary_zip
    $checksum_lines = @($binary_zip,$source_zip) | ForEach-Object {
        $hash = (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  $([IO.Path]::GetFileName($_))"
    }
    write_utf8 $checksum_path (($checksum_lines -join "`r`n") + "`r`n")
    $gui_description = if ($qt_enabled) { 'shared Qt Windows GUI' } else { 'native Windows GUI' }
    $runtime_note = if ($qt_enabled) {
        'The Qt GUI package includes required Qt and Microsoft release runtimes; users do not install Qt.'
    } else { 'This native GUI build does not use Qt.' }
    write_utf8 $release_notes_path @"
# AstroZip $release_version - Windows x64 preview

Executable reports: $software_version. AZ archive format remains 1.2.
Includes the $gui_description, directory/file selection, drag and drop, automatic scheduling,
file-count percentage, optional close-on-success, verified cleanup, CLI and developer Explorer integration.
$runtime_note

Download $binary_stem.zip, unzip it and run astrozip_gui.exe.
Read README-Windows.md first: source deletion is enabled by default; --keep retains CLI inputs.
This preview is unsigned. Explorer menu integration still uses a local development signing
workflow requiring the Windows SDK and administrator approval; ordinary GUI/CLI use does not.

SHA-256 hashes are in $([IO.Path]::GetFileName($checksum_path)).
$source_stem.zip contains the local source snapshot used for this candidate.

Before publishing: commit/push the corresponding source, confirm it matches the tested binaries,
review the bundled dependency notices, and mark the GitHub Release as a pre-release.
"@
    Write-Host "Created release candidate files in: $output_dir"
    foreach ($path in @($binary_zip,$source_zip,$checksum_path,$release_notes_path)) {
        Write-Host ([IO.Path]::GetFileName($path))
    }
    Write-Host "Executable: $software_version"
    Write-Host 'No AstroZip signing keys, pre-signed development MSIX packages or test executables were bundled.'
    Write-Host 'Next: review the candidate, commit/push the matching source, and create a GitHub pre-release.'
} finally {
    if ($work_dir -and (Test-Path -LiteralPath $work_dir)) {
        Remove-Item -LiteralPath $work_dir -Recurse -Force
    }
}
