# Test compiler/tool discovery against realistic CMake metadata without running a compiler.
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$script = Join-Path $project 'tools/package_windows.ps1'
$parse_errors = $null
$tokens = $null
$syntax = [Management.Automation.Language.Parser]::ParseFile($script, [ref]$tokens, [ref]$parse_errors)
if ($parse_errors.Count) { throw ($parse_errors | Out-String) }
foreach ($name in @('find_cmake_compiler','find_dumpbin')) {
    $definition = $syntax.FindAll({ param($node)
        $node -is [Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq $name
    }, $true)
    if (@($definition).Count -ne 1) { throw "Missing packaging helper: $name" }
    Invoke-Expression $definition[0].Extent.Text
}
$root = Join-Path ([IO.Path]::GetTempPath()) ('AstroZip-compiler-test-' + [guid]::NewGuid().ToString())
try {
    $compiler = Join-Path $root 'Visual Studio Unicode 路径/VC/Tools/MSVC/14.51/bin/Hostx64/x64/cl.exe'
    New-Item -ItemType Directory -Path (Split-Path $compiler -Parent) -Force | Out-Null
    [IO.File]::WriteAllText($compiler, 'compiler metadata fixture')
    $dumpbin = Join-Path (Split-Path $compiler -Parent) 'dumpbin.exe'
    [IO.File]::WriteAllText($dumpbin, 'tool metadata fixture')
    foreach ($case in @('cached','visual-studio','stale-discovery','version-fallback','missing')) {
        $build = Join-Path $root $case
        New-Item -ItemType Directory -Path $build -Force | Out-Null
        $cache = Join-Path $build 'CMakeCache.txt'
        $content = "CMAKE_GENERATOR:INTERNAL=Visual Studio 18 2026`n"
        if ($case -ne 'version-fallback') {
            $content += "CMAKE_CACHE_MAJOR_VERSION:INTERNAL=4`nCMAKE_CACHE_MINOR_VERSION:INTERNAL=2`nCMAKE_CACHE_PATCH_VERSION:INTERNAL=1`n"
        }
        if ($case -eq 'cached') { $content += "CMAKE_CXX_COMPILER:FILEPATH=$compiler`n" }
        [IO.File]::WriteAllText($cache, $content)
        if ($case -ne 'cached' -and $case -ne 'missing') {
            $directory = Join-Path $build 'CMakeFiles/4.2.1'
            New-Item -ItemType Directory -Path $directory -Force | Out-Null
            $cmake_path = $compiler.Replace('\','/')
            [IO.File]::WriteAllText((Join-Path $directory 'CMakeCXXCompiler.cmake'),
                ('set(CMAKE_CXX_COMPILER "' + $cmake_path + '")' + "`n" + 'set(CMAKE_CXX_COMPILER_ID "MSVC")' + "`n"))
        }
        if ($case -eq 'stale-discovery') {
            $stale = Join-Path $build 'CMakeFiles/99.0.0'
            New-Item -ItemType Directory -Path $stale -Force | Out-Null
            [IO.File]::WriteAllText((Join-Path $stale 'CMakeCXXCompiler.cmake'),
                'set(CMAKE_CXX_COMPILER "/not/the/active/compiler.exe")')
        }
        if ($case -eq 'version-fallback') {
            New-Item -ItemType Directory -Path (Join-Path $build 'CMakeFiles/pkgRedirects') -Force | Out-Null
        }
        if ($case -eq 'missing') {
            $rejected = $false
            try { $null = find_cmake_compiler $cache } catch { $rejected = $true }
            if (-not $rejected) { throw 'Missing compiler metadata must fail clearly.' }
        } else {
            $actual = find_cmake_compiler $cache
            if ([IO.Path]::GetFullPath($actual) -ne [IO.Path]::GetFullPath($compiler)) {
                throw "Wrong compiler for ${case}: $actual"
            }
            if ([IO.Path]::GetFullPath((find_dumpbin $cache)) -ne [IO.Path]::GetFullPath($dumpbin)) { throw "Wrong dumpbin for $case" }
        }
        Write-Host "PASS compiler discovery: $case"
    }
} finally {
    if (Test-Path -LiteralPath $root) { Remove-Item -LiteralPath $root -Recurse -Force }
}
