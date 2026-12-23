# Shared Qt desktop validation

Base: JoshuaShaw/AstroZip commit `022b1c52eae8938823817fe5766988481fe1976b`.
This complete overlay supersedes the unapplied macOS/Linux-only update.

Locally validated on Linux using GCC 14 and Qt 6.8.2 shared libraries. The engine
uses the existing LLVM-backed BLAKE3 test configuration (`AZ_TEST_LLVM`) only for
local validation. No binaries, local dependency overrides or SDK headers are
included in this update. CI continues building the engine against pinned vcpkg.

- Shared GUI, CLI and Qt Test executable compiled successfully through the actual
  project CMake configuration.
- All 14 available CTest entries passed (23.82 seconds): qt_smoke, vectors,
  gui_vectors, integration, cancellation, hardware_feed, cleanup, defaults,
  parallel_io, native_reader, io_probe, concurrency, predictive, integrity_edges.
- Qt coverage includes file/folder selection, Unicode and space paths, a real
  byte-preserving round trip, both cleanup directions with auto-close on/off,
  preview, retained orphan paths, a full-verification mismatch, declined cleanup,
  cooperative cancellation and external GUI processes for both Explorer auto-start
  conversion directions (including the default source-deletion policy).
- The Windows named-event adapter compiled for an x64 Windows target with warnings
  treated as errors. The complete Windows branch of the shared window also passed
  cross-compilation syntax checking against the matching public Qt headers; this
  is not an MSVC SDK link/run validation.
- PowerShell tool scripts passed the actual PowerShell parser on Linux.
- Workflow YAML and Bash syntax, Python packaging syntax and installed GUI/CLI
  startup checks are also checked during preparation.

Not locally validated: native MSVC link/run, Windows app-local deployment on a
clean installation, actual Windows menu registration, macOS compilation/Cocoa
rendering or actual macdeployqt/codesign/ZIP relocation. Those build/deployment
steps run in CI after pushing. The user can first run the shared GUI locally on
Windows, as described in Qt-Windows-Quickstart.zh-CN.md. Real Mac checks of Retina,
Finder launch, permissions and downloaded-file approval remain necessary.

The Windows native frontend remains only as an explicit fallback, and its old
Win32-control smoke test is selected only for that build. Default Qt Windows
builds run qt_smoke plus the existing shell/engine cancellation tests.
