# AstroZip 1.3.5-dev

Parallelize mandatory post-compression Full verification through the shared codec pool, preserving ordered digest accumulation. Add full_verify wall timing and full-verify progress.

Allow concurrent file jobs with immediate deletion. Publish ready tasks instead of waiting behind the oldest task; each source is removed only after its own successful verification and publication. Use a conservative concurrent space estimate. File jobs normally default to two for immediate and deferred modes; explicitly select one for strict serial processing.

Add opt-in --writer=stream|native for decompression. Native output handles short writes and interruption, synchronizes and closes before complete restored-byte readback, and retains existing temporary publication and deletion guards. Stream remains the default reader and writer. No codec or AZ 1.2 format change.

Add benchmark_writers.ps1 using isolated archive copies, fixed native-sequential reads, reversed write-backend order and full restored SHA256 comparisons. Add parallel_io coverage, ready-task selection unit tests and native write-error/cancellation propagation tests. Linux regression passed; Windows/MSVC and the PowerShell benchmark require local verification. See Parallel-IO.zh-CN.md.
