# AstroZip 1.3.6-dev

## New defaults

- Compression and decompression default to deferred source deletion, only after the entire batch succeeds. Compression removes originals; decompression removes archives.
- Existing-pair checks default to Quick, including clean operations. Explicit --check=normal and --check=full remain available. New archives still undergo mandatory Full verification; newly restored files still undergo complete persisted-byte readback. Existing Quick deletion confirmations remain.
- Decompression defaults to --reader=native-sequential. Explicit --reader=stream or native remain available. Compression and pre-scan readers are unchanged. Writer default remains stream.
- --keep explicitly retains conversion sources. Combining --keep and --delete is rejected in either order. --keep is not a clean operation.
- --verify does not inherit conversion deletion. Dry-run stays read-only.

## Short commands

```powershell
.\build\Release\astrozip.exe "D:\example" -c
.\build\Release\astrozip.exe "D:\example" -d
```

Both commands now delete their corresponding source files after complete batch success. Add --keep to retain them. Threads/memory remain automatic, file jobs normally two, profile off, no log by default. Archive format remains AZ 1.2.

## Upgrade and validation

Extract the upgrade over the project, preserving local .vscode and vcpkg.json. Configure CMake, build Release/ALL_BUILD, run ctest --test-dir build -C Release --output-on-failure and verify version 1.3.6-dev. Windows should have ten tests, including defaults.

Linux regression and defaults tests passed. Native Windows verification is still required. Benchmark/diagnostic helpers now pass --keep explicitly so the changed defaults cannot discard reusable test fixtures. tests/legacy_options.py makes historical test intentions explicit; defaults.py invokes the CLI without that adapter to test the new behavior.
