# AstroZip 1.3.4-dev

Add --reader=stream|native|native-sequential for real decompression. Default remains stream. The selected backend also handles paired-file verification during decompression and complete restored-file readback. Pre-scan and compression use the original default. Compression explicitly rejects the reader option.

NativeInput is shared with the existing I/O probe and uses read-only buffered native handles. Reader diagnostics retain separate allocation, positioning and read-call accounting. Archive format, codecs, integrity checks, publishing and deletion rules are unchanged.

Add native_reader regression coverage for Unicode paths, parallel restoration through every backend, complete readback, Full paired verification, deferred deletion and retaining damaged archives. Add benchmark_readers.ps1 for two-pass reverse-order real-decompression comparisons on identical archive copies, with cross-case SHA256 checks.

Linux regression tests cover POSIX native reads. Windows/MSVC and the PowerShell driver require local verification. See Native-Reader.zh-CN.md for instructions and cache limitations.
