<#
.SYNOPSIS
Compare real decompression with stream and native writers, fixing the reader backend.
.DESCRIPTION
Archives are copied once and reused across cases. Generated restored files are removed only
following successful SHA256 comparison. Input files are never modified or deleted.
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

    [ValidateRange(1, 64)]
    [int]$file_jobs = 2,

    [ValidateSet('stream', 'native', 'native-sequential')]
    [string]$reader = 'native-sequential',

    [string]$executable = "$PSScriptRoot\..\build\Release\astrozip.exe"
)

$ErrorActionPreference = 'Stop'


# Prepare isolated archives and time complete decompression through each writer backend.
try {
    $archive_root = (Resolve-Path -LiteralPath $archive_dir).Path
    $work_root = (Resolve-Path -LiteralPath $work_dir).Path
    $executable_path = (Resolve-Path -LiteralPath $executable).Path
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
    $run_root = Join-Path $work_root ("astrozip_writers_" + [guid]::NewGuid().ToString('N'))
    $case_dir = Join-Path $run_root 'cases'
    New-Item -ItemType Directory -Path $case_dir | Out-Null
    $expected_outputs = [Collections.Generic.List[string]]::new()
    if ($inputs.Count) {
        for ($file_index = 0; $file_index -lt $inputs.Count; ++$file_index) {
            $destination = Join-Path $case_dir ("sample_$file_index-" + $inputs[$file_index].Name)
            Copy-Item -LiteralPath $inputs[$file_index].FullName -Destination $destination
            $expected_outputs.Add([IO.Path]::ChangeExtension($destination, $null))
        }
    } else {
        $raw_inputs = @(Get-ChildItem -LiteralPath $archive_root -Recurse -File |
            Where-Object { $_.Extension.ToLowerInvariant() -in @('.ser', '.fits', '.fit', '.fts') } |
            Sort-Object FullName | Select-Object -First $sample_files)
        if (-not $raw_inputs.Count) {
            throw 'No .az or raw SER/FITS inputs found.'
        }
        for ($file_index = 0; $file_index -lt $raw_inputs.Count; ++$file_index) {
            $destination = Join-Path $case_dir ("sample_$file_index-" + $raw_inputs[$file_index].Name)
            Copy-Item -LiteralPath $raw_inputs[$file_index].FullName -Destination $destination
            $expected_outputs.Add($destination)
        }
        $compression_arguments = @($case_dir, '-c', '--keep', "--threads=$threads",
            "--file-jobs=$file_jobs", '--profile', '--progress=5')
        & $executable_path @compression_arguments 2>&1 |
            Tee-Object -FilePath (Join-Path $run_root 'fixture_compression.log')
        if ($LASTEXITCODE -ne 0) {
            throw "Fixture compression failed. Copies retained: $case_dir"
        }
    }

    $reference_hashes = $null
    if (-not $inputs.Count) {
        $reference_hashes = @($expected_outputs | ForEach-Object {
            "$([IO.Path]::GetFileName($_)) $((Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash)"
        })
        foreach ($output_path in $expected_outputs) {
            # These are explicit test copies with successfully verified compressed counterparts.
            Remove-Item -LiteralPath $output_path -Force
        }
    }
    $file_count = $expected_outputs.Count

    $results = [Collections.Generic.List[object]]::new()
    for ($repeat_index = 0; $repeat_index -lt $repeat_count; ++$repeat_index) {
        $writers = @('stream', 'native')
        if ($repeat_index % 2 -ne 0) {
            [array]::Reverse($writers)
        }

        foreach ($writer in $writers) {
            foreach ($output_path in $expected_outputs) {
                if (Test-Path -LiteralPath $output_path) {
                    throw "Target unexpectedly exists: $output_path"
                }
            }

            $log_path = Join-Path $run_root "repeat_$repeat_index-$writer.log"
            $arguments = @($case_dir, '-d', '--keep', "--reader=$reader", "--writer=$writer", "--threads=$threads",
                "--file-jobs=$file_jobs", '--profile', '--progress=5')
            $timer = [Diagnostics.Stopwatch]::StartNew()
            & $executable_path @arguments 2>&1 | Tee-Object -FilePath $log_path
            $exit_code = $LASTEXITCODE
            $timer.Stop()
            if ($exit_code -ne 0) {
                throw "Decompression failed: $writer, exit $exit_code. Files retained: $case_dir"
            }

            $hashes = @($expected_outputs | ForEach-Object {
                "$([IO.Path]::GetFileName($_)) $((Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash)"
            })
            if ($null -eq $reference_hashes) {
                $reference_hashes = $hashes
            } elseif (@(Compare-Object $reference_hashes $hashes).Count) {
                throw "SHA256 mismatch for $writer. Files retained: $case_dir"
            }

            $results.Add([pscustomobject]@{
                repeat_index = $repeat_index
                writer = $writer
                reader = $reader
                file_count = $file_count
                threads = $threads
                file_jobs = $file_jobs
                seconds = [Math]::Round($timer.Elapsed.TotalSeconds, 2)
                sha256_match = $true
            })
            $results | Export-Csv -LiteralPath (Join-Path $run_root 'results.csv') -NoTypeInformation -Encoding utf8

            # Remove only explicitly named outputs in the directory created by this test.
            foreach ($output_path in $expected_outputs) {
                Remove-Item -LiteralPath $output_path -Force
            }
        }
    }

    $results | Format-Table -AutoSize
    Write-Host "Logs, results and archive copies retained: $run_root"
    Write-Host 'Cache remains enabled; reversed order is not a cold-cache guarantee.'
    exit 0
} catch {
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
    exit 2
}
