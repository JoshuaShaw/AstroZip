<#
.SYNOPSIS
Compare file jobs 1, 2 and 4 with fixed codec workers and identical archive copies.
.DESCRIPTION
Source files are read-only. Raw SER/FITS inputs can be copied and compressed into fixtures.
Only generated case directories are removed.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$archive_dir,

    [Parameter(Mandatory)]
    [string]$work_dir,

    [string]$executable = "$PSScriptRoot\..\build\Release\astrozip.exe",

    [ValidateRange(1, 1024)]
    [int]$threads = 8,

    [ValidateRange(1, 8)]
    [int]$sample_files = 4,

    [ValidateRange(1, 10)]
    [int]$repeat_count = 2,

    [ValidateSet(1, 2, 4)]
    [int[]]$file_jobs_to_test = @(1, 2, 4)
)

$ErrorActionPreference = 'Stop'


# Run timed decode cases, then validate their restored hashes outside the timed interval.
try {
    $archive_root = (Resolve-Path -LiteralPath $archive_dir).Path
    $executable_path = (Resolve-Path -LiteralPath $executable).Path
    $work_root = (Get-Item -LiteralPath $work_dir).FullName
    $input_prefix = $archive_root.TrimEnd([char[]]"\/") + [IO.Path]::DirectorySeparatorChar

    if ($work_root.Equals($archive_root, [StringComparison]::OrdinalIgnoreCase) -or
        $work_root.StartsWith($input_prefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Use a work directory outside the archive directory.'
    }

    $inputs = @(Get-ChildItem -LiteralPath $archive_root -Recurse -File -Filter '*.az' |
        Sort-Object FullName | Select-Object -First $sample_files)

    $benchmark_root = Join-Path $work_root ("astrozip_benchmark_" + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $benchmark_root | Out-Null

    if ($inputs.Count -eq 0) {
        $raw_inputs = @(Get-ChildItem -LiteralPath $archive_root -Recurse -File |
            Where-Object { $_.Extension.ToLowerInvariant() -in @('.ser', '.fits', '.fit', '.fts') } |
            Sort-Object FullName | Select-Object -First $sample_files)

        if ($raw_inputs.Count -eq 0) {
            throw 'No archives or supported raw SER/FITS inputs found.'
        }

        $fixture_dir = Join-Path $benchmark_root 'fixtures'
        New-Item -ItemType Directory -Path $fixture_dir | Out-Null

        for ($file_index = 0; $file_index -lt $raw_inputs.Count; $file_index++) {
            $destination = Join-Path $fixture_dir ("fixture_$file_index-" + $raw_inputs[$file_index].Name)
            Copy-Item -LiteralPath $raw_inputs[$file_index].FullName -Destination $destination
        }

        $fixture_log = Join-Path $benchmark_root 'fixture_compression.log'
        $fixture_arguments = @($fixture_dir, '-c', '--keep', "--threads=$threads", '--file-jobs=2', '--profile')
        & $executable_path @fixture_arguments 2>&1 | Tee-Object -FilePath $fixture_log

        if ($LASTEXITCODE -ne 0) {
            throw "Fixture compression failed. Test copies retained in $fixture_dir"
        }

        $inputs = @(Get-ChildItem -LiteralPath $fixture_dir -File -Filter '*.az' | Sort-Object Name)
        # These raw files were generated as test copies and have verified archives.
        Get-ChildItem -LiteralPath $fixture_dir -File |
            Where-Object { $_.Extension -ne '.az' } |
            Remove-Item -Force
    }

    $results = [Collections.Generic.List[object]]::new()
    $reference_hashes = $null

    for ($repeat_index = 0; $repeat_index -lt $repeat_count; $repeat_index++) {
        $job_counts = @($file_jobs_to_test)
        if ($repeat_index % 2 -ne 0) {
            [array]::Reverse($job_counts)
        }

        foreach ($file_jobs in $job_counts) {
            $case_name = "repeat_$repeat_index-jobs_$file_jobs"
            $run_dir = Join-Path $benchmark_root $case_name
            New-Item -ItemType Directory -Path $run_dir | Out-Null

            for ($file_index = 0; $file_index -lt $inputs.Count; $file_index++) {
                # Numeric archive names avoid collisions between source subdirectories.
                $destination = Join-Path $run_dir ("sample_$file_index-" + $inputs[$file_index].Name)
                Copy-Item -LiteralPath $inputs[$file_index].FullName -Destination $destination
            }

            $log_path = Join-Path $benchmark_root "$case_name.log"
            $arguments = @($run_dir, '-d', '--keep', "--threads=$threads", "--file-jobs=$file_jobs",
                '--profile', '--progress=5')
            $timer = [Diagnostics.Stopwatch]::StartNew()
            & $executable_path @arguments 2>&1 | Tee-Object -FilePath $log_path
            $exit_code = $LASTEXITCODE
            $timer.Stop()

            if ($exit_code -ne 0) {
                throw "Benchmark failed with exit code $exit_code. Files retained in $run_dir"
            }

            $hashes = @(
                Get-ChildItem -LiteralPath $run_dir -File |
                    Where-Object { $_.Extension -ne '.az' } |
                    Sort-Object Name |
                    ForEach-Object {
                        "$($_.Name) $((Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash)"
                    }
            )

            if ($null -eq $reference_hashes) {
                $reference_hashes = $hashes
            } elseif (@(Compare-Object $reference_hashes $hashes).Count) {
                throw "Restored hashes differ. Files retained in $run_dir"
            }

            $results.Add([pscustomobject]@{
                repeat_index = $repeat_index
                file_jobs = $file_jobs
                threads = $threads
                file_count = $inputs.Count
                seconds = $timer.Elapsed.TotalSeconds
                sha256_match = $true
            })

            $results | Export-Csv -LiteralPath (Join-Path $benchmark_root 'results.csv') -NoTypeInformation -Encoding utf8

            # This directory was created by this test and contains generated copies only.
            Remove-Item -LiteralPath $run_dir -Recurse -Force
        }
    }

    $results | Format-Table -AutoSize
    Write-Host "Logs and results: $benchmark_root"
    exit 0
} catch {
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
    exit 2
}
