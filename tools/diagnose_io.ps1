<#
.SYNOPSIS
Compare read-only backends and real decompression on the same generated archive copies.
.DESCRIPTION
Input files remain unchanged. Generated archives, restored files and logs are retained.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$archive_dir,

    [Parameter(Mandatory)]
    [string]$work_dir,

    [ValidateRange(1, 8)]
    [int]$sample_files = 2,

    [ValidateRange(1, 4)]
    [int]$repeat_count = 2,

    [ValidateRange(1, 1024)]
    [int]$threads = 32,

    [string]$executable = "$PSScriptRoot\..\build\Release\astrozip.exe",

    [string]$probe = "$PSScriptRoot\..\build\Release\az_io_probe.exe"
)

$ErrorActionPreference = 'Stop'


# Execute a native tool and retain both output streams without hiding failures.
function invoke_logged {
    param([string]$program, [string[]]$program_arguments, [string]$log_path)

    & $program @program_arguments 2>&1 | Tee-Object -FilePath $log_path
    if ($LASTEXITCODE -ne 0) {
        throw "Tool failed with exit code $LASTEXITCODE; see $log_path"
    }
}


# Prepare isolated copies once, then compare reads and decompression of those exact files.
try {
    $archive_root = (Resolve-Path -LiteralPath $archive_dir).Path
    $work_root = (Resolve-Path -LiteralPath $work_dir).Path
    $compressor_path = (Resolve-Path -LiteralPath $executable).Path
    $probe_path = (Resolve-Path -LiteralPath $probe).Path
    if (-not (Get-Item -LiteralPath $archive_root).PSIsContainer -or
        -not (Get-Item -LiteralPath $work_root).PSIsContainer) {
        throw 'Archive and work paths must be directories.'
    }

    $prefix = $archive_root.TrimEnd([char[]]"\/") + [IO.Path]::DirectorySeparatorChar
    if ($work_root.Equals($archive_root, [StringComparison]::OrdinalIgnoreCase) -or
        $work_root.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Use a work directory outside the archive directory.'
    }

    $inputs = @(Get-ChildItem -LiteralPath $archive_root -Recurse -File -Filter '*.az' |
        Sort-Object FullName | Select-Object -First $sample_files)
    if (-not $inputs.Count) {
        throw 'No .az files found. Select a directory containing existing archives.'
    }

    $run_root = Join-Path $work_root ("astrozip_io_" + [guid]::NewGuid().ToString('N'))
    $case_dir = Join-Path $run_root 'cases'
    New-Item -ItemType Directory -Path $case_dir | Out-Null
    for ($file_index = 0; $file_index -lt $inputs.Count; ++$file_index) {
        $destination = Join-Path $case_dir ("sample_$file_index-" + $inputs[$file_index].Name)
        Copy-Item -LiteralPath $inputs[$file_index].FullName -Destination $destination
    }

    Write-Host 'Phase 1: read-only backend comparison. Copying may warm the OS cache.'
    invoke_logged -program $probe_path `
        -program_arguments @($case_dir, "$sample_files", "$repeat_count") `
        -log_path (Join-Path $run_root 'read_only.log')

    Write-Host 'Phase 2: decompress those same archive copies with Full restoration verification.'
    invoke_logged -program $compressor_path `
        -program_arguments @($case_dir, '-d', '--keep', "--threads=$threads", '--file-jobs=2', '--profile', '--progress=5') `
        -log_path (Join-Path $run_root 'decompression.log')

    Write-Host "PASS: diagnostic phases completed. Files and logs retained: $run_root"
    exit 0
} catch {
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
    exit 2
}
