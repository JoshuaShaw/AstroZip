# AstroZip 1.3.7-dev

Improve task supply before the worker pool becomes idle:

- Select initial automatic file concurrency from the byte-weighted median raw/restored file size, worker count and memory budget. With enough files and memory, 32 workers typically select four controllers for ~32 MiB FITS and two for large SER. Tiny files may select up to sixteen. Explicit --file-jobs remains authoritative. This is scan-based selection, not closed-loop CPU-load control.
- Reclaim block slots as files finish. Decompression no longer stays divided by the configured maximum file count. Round upward across active files and allow two prefetch waves, capped using the working budget and declared maximum block size. Ordered output and digest accumulation remain unchanged.
- Runtime-dispatch CRC32C to x86/x64 SSE4.2 where supported, with unchanged portable fallback. --crc=portable permits controlled comparisons. The checksum polynomial, initialization/finalization and archive bytes remain unchanged. New tests compare alignments, tail lengths and complete encoded archives.
- --profile adds PROFILE_CRC, POOL active/queued snapshots, PROFILE_POOL task occupancy/service counts and PROFILE_CPU user+kernel process CPU seconds, wall time and mean equivalent cores. Task service occupancy is not OS CPU utilization.

Deletion, Quick default checks, mandatory Full verification, restored-file readback, native-sequential decompression and stream writer defaults are retained from 1.3.6. Archive format stays AZ 1.2.

Linux regression passed. Windows should have eleven CTest cases including hardware_feed. Windows/MSVC and the new PowerShell benchmark require local validation. See Hardware-Feed.zh-CN.md for reproduction and benchmark limits.
