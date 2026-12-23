# Windows GUI — 1.4.0-dev

The GUI is a native Win32 C++20 application. It launches the adjacent astrozip.exe
directly; it does not invoke a command shell or use another compression implementation.
AZ stays at format version 1.2. Linux and macOS retain the CLI.

## Build and start

With an existing configured Windows build, run:

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\Release\astrozip_gui.exe
```

BUILD_WINDOWS_GUI defaults to ON on Windows. Build all targets, or build the
astrozip_gui target (which also builds astrozip). Keep both EXEs together.
A fresh build still requires the dependencies documented in README.md.

## Use

Choose a file or directory, or drag one item onto the window. Directories recurse.
Choose Compress or Decompress and press Start. Threads and file jobs at zero
use the existing automatic scheduler. Explicit values override it.

Delete source after verification is checked by default, with deferred deletion.
Compression removes original supported files; decompression removes source .az
archives. Uncheck it to keep inputs. The GUI asks before a deletion-enabled run.
Existing-pair check defaults to Quick; Normal and Full are also available.
These choices do not disable mandatory verification of newly produced files.
Preview only runs the existing CLI dry run. Detailed performance log enables --profile.
CLI confirmation questions appear as Yes/No dialogs; the GUI does not answer Yes automatically.

Cancel signals a Windows event checked at the CLI's normal cancellation points.
It waits for cooperative cleanup; it never force-kills the conversion. Already
completed files, including sources already deleted under immediate policy, are
not rolled back. Closing an active window asks to cancel and waits for exit.

File-count progress is not a byte-based ETA. Scanning/checking initially uses
an indeterminate progress bar. The log view retains about one million UTF-16
characters; Save log exports that retained view as UTF-8 after completion.

## Explorer menus

The Windows 11 main menu now uses a native IExplorerCommand DLL and a signed
sparse MSIX identity package. Click Install right-click menus. The GUI closes to release its package identity. A Windows
PowerShell installer window shows progress; its success message is the installation
result. The Windows SDK's MakeAppx and SignTool must be installed (included in the
Build Tools setup used for development).

For this local development build, the installer creates a code-signing certificate
in CurrentUser\My and signs the identity package. MSIX deployment requires the
exact public signing certificate in LocalMachine\TrustedPeople. The first install
requests UAC elevation only for a small trust helper, which validates the expected
thumbprint, subject, validity, code-signing usage and non-CA constraint. It never
adds a root CA or exports a private key. Declining UAC stops installation.
The original unelevated process then registers the package for the original user.
This is a local development workflow; public releases need trusted production signing.

AstroZip is a collapsed menu with six actions:

- Compress...: open the configured compression window and wait for Start.
- Decompress...: open the decompression window and wait for Start.
- Compress and start: show the window and begin immediately.
- Decompress and start: show the window and begin immediately.
- Verify & delete .az files...: open archive cleanup settings and wait for Start.
- Verify & delete original files...: open original/restored-file cleanup settings and wait for Start.

Cleanup entries never auto-start; they require Full pair verification and explicit deletion confirmation.

Immediate-start actions use the same defaults, including deferred source deletion
and Quick checks of existing pairs. They skip the GUI's initial generic deletion
confirmation because the action explicitly requested Start; core conflict/space/
sampled-deletion questions still require answers. They do not weaken verification.
Directories recurse and support both operations. Only one item is accepted at a time.

Remove right-click menus unregisters the identity package for this user and removes
old classic menu keys belonging to this GUI path. It retains the local signing
certificate. Successful modern installation also removes those old classic entries.
Keep the executables, DLL and support files at the installed path; reinstall after
moving them. Explorer can cache extensions: if needed, sign out and back in.

## Window sizing

Initial client dimensions are scaled for DPI before calculating the outer window,
and the result is centered and fitted within the current monitor's working area.
The log uses the space remaining above the bottom controls, without forcing a
minimum log height that overlaps the buttons.

## Validation

GUI helpers cover Windows argument quoting and UTF-8 pipe boundaries. Windows
CTest adds GUI smoke tests for Unicode paths, compression/decompression, retained
inputs and a declined existing-target prompt; named-event cancellation tests
check source preservation and temporary-file cleanup. The smoke test requires
an interactive desktop. The new shell_vectors test loads the real DLL to check flyout structure, six
actions, enumerator cloning and COM lifetime. GUI smoke tests also exercise
automatic compression/decompression and detect overlap of the bottom controls.
Package creation/signing, registration and Explorer rendering still need a Windows check.

Development validation used Windows cross-compilation/linking of the GUI and
Linux regression tests. Native MSVC execution and the new Windows-only tests
must still be run on Windows; these are not claimed as locally completed.
