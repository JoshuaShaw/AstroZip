<#
.SYNOPSIS
Compare compression task supply and hardware CRC using isolated, reusable copies.
.DESCRIPTION
Defaults to sixteen samples. Original files are only read. Generated archives are removed only
following successful Full verification and cross-case SHA256 agreement.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$archive_dir,

    [Parameter(Mandatory)]
    [string]$work_dir,

    [ValidateRange(1, 64)]
    [int]$sample_files = 16,

    [ValidateRange(1, 4)]
    [int]$repeat_count = 2,

    [ValidateRange(1, 1024)]
    [int]$threads = 32,

    [string]$executable = "$PSScriptRoot\..\build\Release\astrozip.exe"
)

$ErrorActionPreference = 'Stop'


# Prepare raw copies, then compare automatic/manual file concurrency and CRC dispatch.
try {
    $archive_root = (Resolve-Path -LiteralPath $archive_dir).Path
    $work_root = (Resolve-Path -LiteralPath $work_dir).Path
    $executable_path = (Resolve-Path -LiteralPath $executable).Path
    if (-not (Get-Item -LiteralPath $archive_root).PSIsContainer -or
        -not (Get-Item -LiteralPath $work_root).PSIsContainer) {
        throw 'Input and work paths must be directories.'
    }
    $prefix = $archive_root.TrimEnd([char[]]"\/") + [IO.Path]::DirectorySeparatorChar
    if ($work_root.Equals($archive_root, [StringComparison]::OrdinalIgnoreCase) -or
        $work_root.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Use a work directory outside the input directory.'
    }

    $raw_inputs = @(Get-ChildItem -LiteralPath $archive_root -Recurse -File |
        Where-Object { -not ($_.Attributes -band [IO.FileAttributes]::ReparsePoint) -and
            $_.Extension.ToLowerInvariant() -in @('.ser', '.fits', '.fit', '.fts') } |
        Sort-Object FullName | Select-Object -First $sample_files)
    $run_root = Join-Path $work_root ("astrozip_hardware_" + [guid]::NewGuid().ToString('N'))
    $case_dir = Join-Path $run_root 'cases'
    New-Item -ItemType Directory -Path $case_dir | Out-Null
    $raw_copies = [Collections.Generic.List[string]]::new()

    if ($raw_inputs.Count) {
        for ($index = 0; $index -lt $raw_inputs.Count; ++$index) {
            $destination = Join-Path $case_dir ("sample_$index-" + $raw_inputs[$index].Name)
            Copy-Item -LiteralPath $raw_inputs[$index].FullName -Destination $destination
            $raw_copies.Add($destination)
        }
    } else {
        $archives = @(Get-ChildItem -LiteralPath $archive_root -Recurse -File -Filter '*.az' |
            Where-Object { -not ($_.Attributes -band [IO.FileAttributes]::ReparsePoint) } |
            Sort-Object FullName | Select-Object -First $sample_files)
        if (-not $archives.Count) {
            throw 'No raw SER/FITS or .az files found.'
        }
        $fixture_dir = Join-Path $run_root 'fixtures'
        New-Item -ItemType Directory -Path $fixture_dir | Out-Null
        $fixture_archives = [Collections.Generic.List[string]]::new()
        for ($index = 0; $index -lt $archives.Count; ++$index) {
            $destination = Join-Path $fixture_dir ("sample_$index-" + $archives[$index].Name)
            Copy-Item -LiteralPath $archives[$index].FullName -Destination $destination
            $fixture_archives.Add($destination)
        }
        $arguments = @($fixture_dir, '-d', '--keep', "--threads=$threads", '--profile')
        & $executable_path @arguments 2>&1 | Tee-Object -FilePath (Join-Path $run_root 'fixture_restore.log')
        if ($LASTEXITCODE -ne 0) {
            throw "Fixture restoration failed; files retained: $fixture_dir"
        }
        foreach ($archive_copy in $fixture_archives) {
            $restored_path = [IO.Path]::ChangeExtension($archive_copy, $null)
            $destination = Join-Path $case_dir ([IO.Path]::GetFileName($restored_path))
            Copy-Item -LiteralPath $restored_path -Destination $destination
            $raw_copies.Add($destination)
        }
    }

    $expected_archives = @($raw_copies | ForEach-Object { ([string]$_ + '.az') })
    $reference_hashes = $null
    $results = [Collections.Generic.List[object]]::new()
    for ($repeat_index = 0; $repeat_index -lt $repeat_count; ++$repeat_index) {
        $cases = @(
            [pscustomobject]@{ name = 'automatic'; crc = 'auto'; jobs = 0 },
            [pscustomobject]@{ name = 'files2'; crc = 'auto'; jobs = 2 },
            [pscustomobject]@{ name = 'files4'; crc = 'auto'; jobs = 4 },
            [pscustomobject]@{ name = 'files6'; crc = 'auto'; jobs = 6 },
            [pscustomobject]@{ name = 'portable-files4'; crc = 'portable'; jobs = 4 }
        )
        if ($repeat_index % 2 -ne 0) {
            [array]::Reverse($cases)
        }
        foreach ($case in $cases) {
            foreach ($archive_path in $expected_archives) {
                if (Test-Path -LiteralPath $archive_path) {
                    throw "Unexpected output exists: $archive_path"
                }
            }
            $log_path = Join-Path $run_root "repeat_$repeat_index-$($case.name).log"
            $arguments = @($case_dir, '-c', '--keep', "--threads=$threads", "--crc=$($case.crc)", '--profile', '--progress=5')
            if ($case.jobs) {
                $arguments += "--file-jobs=$($case.jobs)"
            }
            $timer = [Diagnostics.Stopwatch]::StartNew()
            & $executable_path @arguments 2>&1 | Tee-Object -FilePath $log_path
            $exit_code = $LASTEXITCODE
            $timer.Stop()
            if ($exit_code -ne 0) {
                throw "Case $($case.name) failed with exit $exit_code. Files retained: $case_dir"
            }

            $hashes = @($expected_archives | ForEach-Object {
                "$([IO.Path]::GetFileName($_)) $((Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash)"
            })
            if ($null -eq $reference_hashes) {
                $reference_hashes = $hashes
            } elseif (@(Compare-Object $reference_hashes $hashes).Count) {
                throw "Archive bytes differ in case $($case.name). Files retained: $case_dir"
            }
            $text = Get-Content -LiteralPath $log_path -Raw
            $task_match = [regex]::Match($text, 'workers: (\d+)  file jobs: (\d+)')
            $crc_match = [regex]::Match($text, 'PROFILE_CRC backend=(\S+)')
            $cpu_match = [regex]::Match($text, 'PROFILE_CPU cpu_s=([0-9.eE+-]+) wall_s=([0-9.eE+-]+) mean_cores=([0-9.eE+-]+)')
            $results.Add([pscustomobject]@{
                repeat_index = $repeat_index
                case_name = $case.name
                file_count = $raw_copies.Count
                workers = $task_match.Groups[1].Value
                file_jobs = $task_match.Groups[2].Value
                crc_backend = $crc_match.Groups[1].Value
                seconds = [Math]::Round($timer.Elapsed.TotalSeconds, 3)
                mean_cores = $cpu_match.Groups[3].Value
                sha256_match = $true
            })
            $results | Export-Csv -LiteralPath (Join-Path $run_root 'results.csv') -NoTypeInformation -Encoding utf8
            foreach ($archive_path in $expected_archives) {
                # Only generated and verified test archives are removed, never original inputs.
                Remove-Item -LiteralPath $archive_path -Force
            }
        }
    }
    $results | Format-Table -AutoSize
    Write-Host "Logs, results and raw copies retained: $run_root"
    Write-Host 'Caches remain enabled; these repeats do not guarantee cold-device measurements.'
    exit 0
} catch {
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
    exit 2
}
