# AstroZip 1.3.3-dev

Add the standalone read-only az_io_probe target, comparing stream/native/native-sequential reads using 4 MiB or AZ block ranges. Reverse test order on alternate passes and compare full-file digests. Add diagnose_io.ps1 to perform read-only and normal-decompression phases against identical isolated archive copies. Input files are retained.

The compressor Reader, codecs, AZ 1.2 format and integrity/deletion rules are unchanged. See IO-Probe.zh-CN.md for cache limitations and reproduction. Linux tests cover the POSIX backend; native Windows/MSVC and PowerShell verification remains required.
