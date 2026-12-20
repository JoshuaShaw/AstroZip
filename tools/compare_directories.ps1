<#
.SYNOPSIS
Compares directory structure and exact file contents using SHA256.
.DESCRIPTION
Returns 0 for matching contents, 1 for differences, and 2 for errors.
Does not compare timestamps, permissions, alternate data streams or allocation.
Reparse points are rejected. Run against directories which are not being modified.
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$original_dir,

    [Parameter(Mandatory)]
    [string]$restored_dir,

    [string]$report_path
)

$ErrorActionPreference = 'Stop'

# Load the native path resolver lazily inside the script's handled execution scope.
function initialize_windows_path_api {
    if ('AstroZipDirectoryCompareNative' -as [type]) {
        return
    }
    Add-Type -TypeDefinition @'
using System.Runtime.InteropServices;
using System.Text;

public static class AstroZipDirectoryCompareNative {
    // Expand existing filesystem paths without launching a command or following report filenames.
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, ExactSpelling = true, SetLastError = true)]
    public static extern uint GetLongPathNameW(string short_path, StringBuilder long_path, uint capacity);
}
'@
}


# Normalize an existing directory so short/long Windows aliases compare identically.
function get_canonical_directory_path {
    param([string]$directory_path)

    $full_path = [IO.Path]::GetFullPath($directory_path)
    if ([Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT) {
        initialize_windows_path_api
        $buffer = [Text.StringBuilder]::new(32768)
        $length = [AstroZipDirectoryCompareNative]::GetLongPathNameW(
            $full_path, $buffer, [uint32]$buffer.Capacity)
        if ($length -eq 0 -or $length -ge $buffer.Capacity) {
            throw "Cannot canonicalize directory: $directory_path (Windows error $([Runtime.InteropServices.Marshal]::GetLastWin32Error()))"
        }
        $full_path = $buffer.ToString()
        if ($full_path.StartsWith('\\?\UNC\', [StringComparison]::OrdinalIgnoreCase)) {
            $full_path = '\\' + $full_path.Substring(8)
        } elseif ($full_path.StartsWith('\\?\', [StringComparison]::Ordinal)) {
            $full_path = $full_path.Substring(4)
        }
    }

    return $full_path
}


# Resolve an existing filesystem directory to an absolute path.
function resolve_directory {
    param([string]$directory_path)

    $directory_item = Get-Item -LiteralPath $directory_path -Force
    if (-not ($directory_item -is [IO.DirectoryInfo])) {
        throw "Not a filesystem directory: $directory_path"
    }
    if ($directory_item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "Reparse points are not supported: $directory_path"
    }

    return get_canonical_directory_path $directory_item.FullName
}


# Build a manifest including empty directories and complete file hashes.
function get_directory_manifest {
    param(
        [string]$root_path,
        [System.StringComparer]$path_comparer
    )

    $manifest = [Collections.Generic.Dictionary[string, object]]::new($path_comparer)
    $prefix = $root_path.TrimEnd([char[]]"\/") + [IO.Path]::DirectorySeparatorChar
    $items = @(Get-ChildItem -LiteralPath $root_path -Recurse -Force -ErrorAction Stop)
    $file_count = 0
    $directory_count = 0
    [long]$byte_count = 0

    try {
        for ($item_index = 0; $item_index -lt $items.Count; $item_index++) {
            $item = $items[$item_index]
            if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
                throw "Reparse points are not supported: $($item.FullName)"
            }

            $relative_path = $item.FullName.Substring($prefix.Length)
            $percent = [int](100.0 * $item_index / [Math]::Max(1, $items.Count))
            Write-Progress -Activity "Hashing $root_path" -Status $relative_path -PercentComplete $percent

            if ($item.PSIsContainer) {
                $entry = [pscustomobject]@{
                    entry_type = 'directory'
                    byte_count = [long]0
                    sha256 = ''
                }
                $directory_count++
            } else {
                $item.Refresh()
                $initial_length = $item.Length
                $initial_ticks = $item.LastWriteTimeUtc.Ticks
                $file_hash = (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256 -ErrorAction Stop).Hash
                $item.Refresh()

                if (-not $item.Exists -or $item.Length -ne $initial_length -or
                    $item.LastWriteTimeUtc.Ticks -ne $initial_ticks) {
                    throw "File changed while hashing: $($item.FullName)"
                }

                $entry = [pscustomobject]@{
                    entry_type = 'file'
                    byte_count = $initial_length
                    sha256 = $file_hash
                }
                $file_count++
                $byte_count += $initial_length
            }

            $manifest.Add($relative_path, $entry)
        }
    } finally {
        Write-Progress -Activity "Hashing $root_path" -Completed
    }

    return [pscustomobject]@{
        entries = $manifest
        file_count = $file_count
        directory_count = $directory_count
        byte_count = $byte_count
    }
}


# Verify inputs, compare both manifests and optionally export all differences.
try {
    $original_root = resolve_directory $original_dir
    $restored_root = resolve_directory $restored_dir
    $path_comparer = [StringComparer]::Ordinal
    if ([Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT) {
        $path_comparer = [StringComparer]::OrdinalIgnoreCase
    }

    $original_prefix = $original_root.TrimEnd([char[]]"\/") + [IO.Path]::DirectorySeparatorChar
    $restored_prefix = $restored_root.TrimEnd([char[]]"\/") + [IO.Path]::DirectorySeparatorChar
    $path_comparison = [StringComparison]::Ordinal
    if ([Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT) {
        $path_comparison = [StringComparison]::OrdinalIgnoreCase
    }

    if ($path_comparer.Equals($original_root, $restored_root) -or
        $original_prefix.StartsWith($restored_prefix, $path_comparison) -or
        $restored_prefix.StartsWith($original_prefix, $path_comparison)) {
        throw 'The comparison directories must be distinct and must not contain each other.'
    }

    if ($report_path) {
        $report_path = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($report_path)
        $report_path = [IO.Path]::GetFullPath($report_path)
        # The report does not exist yet. Canonicalize its existing parent through
        # the same resolver as both input roots before checking containment.
        $report_parent = resolve_directory ([IO.Path]::GetDirectoryName($report_path))
        $report_path = [IO.Path]::Combine($report_parent, [IO.Path]::GetFileName($report_path))
        if (Test-Path -LiteralPath $report_path) {
            throw "Report already exists: $report_path"
        }
        if ($report_path.StartsWith($original_prefix, $path_comparison) -or
            $report_path.StartsWith($restored_prefix, $path_comparison)) {
            throw 'Place the report outside both comparison directories.'
        }
    }

    $original_manifest = get_directory_manifest $original_root $path_comparer
    $restored_manifest = get_directory_manifest $restored_root $path_comparer
    $differences = [Collections.Generic.List[object]]::new()
    $all_paths = [Collections.Generic.SortedSet[string]]::new($path_comparer)

    foreach ($relative_path in $original_manifest.entries.Keys) {
        [void]$all_paths.Add($relative_path)
    }
    foreach ($relative_path in $restored_manifest.entries.Keys) {
        [void]$all_paths.Add($relative_path)
    }

    foreach ($relative_path in $all_paths) {
        $original_entry = $null
        $restored_entry = $null
        $reason = ''

        $has_original = $original_manifest.entries.TryGetValue($relative_path, [ref]$original_entry)
        $has_restored = $restored_manifest.entries.TryGetValue($relative_path, [ref]$restored_entry)

        if (-not $has_original) {
            $reason = 'extra_in_restored'
        } elseif (-not $has_restored) {
            $reason = 'missing_in_restored'
        } elseif ($original_entry.entry_type -ne $restored_entry.entry_type) {
            $reason = 'entry_type_mismatch'
        } elseif ($original_entry.byte_count -ne $restored_entry.byte_count) {
            $reason = 'size_mismatch'
        } elseif ($original_entry.sha256 -cne $restored_entry.sha256) {
            $reason = 'sha256_mismatch'
        }

        if ($reason) {
            $differences.Add([pscustomobject]@{
                relative_path = $relative_path
                reason = $reason
                original_bytes = if ($null -ne $original_entry) { $original_entry.byte_count } else { $null }
                restored_bytes = if ($null -ne $restored_entry) { $restored_entry.byte_count } else { $null }
                original_sha256 = if ($null -ne $original_entry) { $original_entry.sha256 } else { '' }
                restored_sha256 = if ($null -ne $restored_entry) { $restored_entry.sha256 } else { '' }
            })
        }
    }

    Write-Host "Original: $($original_manifest.file_count) files, $($original_manifest.directory_count) directories"
    Write-Host "Restored: $($restored_manifest.file_count) files, $($restored_manifest.directory_count) directories"

    if ($report_path) {
        if ($differences.Count) {
            $differences | Export-Csv -LiteralPath $report_path -NoTypeInformation -Encoding utf8
        } else {
            '"relative_path","reason","original_bytes","restored_bytes","original_sha256","restored_sha256"' |
                Set-Content -LiteralPath $report_path -Encoding utf8
        }
        Write-Host "Report: $report_path"
    }

    if ($differences.Count) {
        $differences | Select-Object -First 30 relative_path, reason | Format-Table -AutoSize | Out-Host
        Write-Host "FAIL: $($differences.Count) differing entries." -ForegroundColor Red
        exit 1
    }

    Write-Host 'PASS: directory structure, file sizes and SHA256 hashes match.' -ForegroundColor Green
    exit 0
} catch {
    Write-Host "ERROR: $($_.Exception.Message)" -ForegroundColor Red
    exit 2
}
