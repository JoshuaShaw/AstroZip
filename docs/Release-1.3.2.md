# AstroZip 1.3.2-dev

Add opt-in detailed read diagnostics to --profile: buffer allocation/initialization, stream seeks, stream reads, request counts and slowest request offset/size, separated by metadata, sampling, index, blocks and hash passes. Restored-file readback uses separate counters. Report decoder queue latency and file-controller result wait separately.

The benchmark helper can select a subset with -file_jobs_to_test (default 1,2,4). This release includes the explicit UTF-8 directory-test fix. Native Windows/MSVC validation remains required. Archive format and integrity/deletion policies are unchanged. See Diagnostics.zh-CN.md for reproduction and cache limitations.
