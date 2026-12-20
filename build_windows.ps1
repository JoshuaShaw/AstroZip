param(
    [Alias('VcpkgRoot')]
    [string]$vcpkg_root = $env:VCPKG_ROOT
)

$ErrorActionPreference = 'Stop'

if (-not $vcpkg_root) {
    throw 'Set VCPKG_ROOT or pass -VcpkgRoot.'
}

$toolchain_file = Join-Path $vcpkg_root 'scripts/buildsystems/vcpkg.cmake'

if (-not (Test-Path $toolchain_file)) {
    throw 'vcpkg toolchain not found.'
}

Push-Location $PSScriptRoot

try {
    cmake -S . -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$toolchain_file" -DVCPKG_TARGET_TRIPLET=x64-windows-static -DBUILD_TESTING=ON
    if ($LASTEXITCODE) {
        throw 'CMake configuration failed.'
    }
    cmake --build build --config Release --parallel
    if ($LASTEXITCODE) {
        throw 'Build failed.'
    }
    ctest --test-dir build -C Release --output-on-failure
    if ($LASTEXITCODE) {
        throw 'Tests failed.'
    }
    Write-Host "EXE: $PSScriptRoot\build\Release\astrozip.exe"
} finally {
    Pop-Location
}
