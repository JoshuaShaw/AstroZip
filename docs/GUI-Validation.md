# GUI development validation

- Windows x64 GUI cross-compiled and linked with Zig/Clang, including the application manifest; -Wall -Wextra -Wconversion -Werror passed.
- Portable GUI argument-quoting and UTF-8-boundary vectors passed with GCC.
- Linux regression script passed: vectors, integration, integrity edges, predictive codecs, concurrency, cancellation, I/O probe, native reader, parallel I/O, defaults, hardware feed, GUI vectors and directory comparison (PowerShell 7).
- Windows-native MSVC build, gui_smoke and gui_cancellation runtime tests remain pending. Explorer registration/unregistration needs a manual Windows check.
- These checks do not claim complete validation of every Windows desktop configuration.

## Modern shell update

GUI and shell DLL cross-compilation/linking passed with warnings treated as errors.
The shell_vectors test executable also cross-compiled. XML manifests, Python
syntax, and the PowerShell installer parser were checked. New Windows-only
COM/autostart/layout tests and signed-package registration remain pending.
