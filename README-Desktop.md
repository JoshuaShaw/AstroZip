# Shared AstroZip desktop GUI — Windows, macOS and Linux

One Qt 6 Widgets interface calls the existing AstroZip CLI engine on all three
platforms. Archive format remains AZ 1.2. Conversion, Full verified cleanup,
progress, cancellation, preview, logging and close-on-success share the same code.
Windows retains its six Explorer actions and Install/Remove menu buttons. Finder
menu integration is not included in this first macOS GUI version.

## Downloaded application: do I install Qt?

**No.** Windows release ZIPs include the Qt DLLs, platform plugins and app-local
Microsoft release CRT DLLs. macOS ZIPs contain a self-contained `AstroZip.app`.
Extract the complete download; do not copy only the GUI executable. On Windows,
keep `platforms`, other supplied plugin folders and DLLs beside `astrozip_gui.exe`.
No compiler, Qt SDK, Qt Creator, Python or paid Qt account is needed for normal use.
The Linux tar.gz download targets Ubuntu 24.04 x64 and uses its system Qt 6
runtime; it is not a universal self-contained Linux package. See README-Linux.md.

## Developer: Windows setup and local testing

You need the **shared MSVC x64 Qt SDK**, not the MinGW or ARM kit. Qt Creator is
optional; the existing Visual Studio C++ Build Tools, CMake, Python and vcpkg are
sufficient. The helper downloads Qt 6.8.3 MSVC 2022 x64. Recent MSVC Build Tools
retain binary compatibility; use the installed newer release CRT with the newer
compiler. The CLI/Explorer DLL remain `/MT`; the shared-Qt GUI and tests use `/MD`.
See Microsoft's [binary compatibility documentation](https://learn.microsoft.com/cpp/porting/binary-compat-2015-2017).

From the repository root in the existing x64 Visual Studio development terminal:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\setup_qt_windows.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\build_qt_windows.ps1
.\build-qt\Release\astrozip_gui.exe
```

Setup downloads the SDK only once to `%LOCALAPPDATA%\AstroZip\Qt`. It does not
install Qt Creator or modify the machine-wide PATH. The build helper uses a new
`build-qt` directory, reuses VCPKG_ROOT or the toolchain in `build/CMakeCache.txt`,
and runs CTest. Pass `-vcpkg_root C:\dev\vcpkg` if no existing toolchain is found.
Pass `-qt_prefix C:\Qt\6.8.3\msvc2022_64` to use an existing suitable SDK. The GUI
post-build step deploys release Qt/CRT files beside the executable automatically.

To repeat build and tests after setup:

```powershell
cmake --build build-qt --config Release --parallel
ctest --test-dir build-qt -C Release --output-on-failure
```

Close the GUI before rebuilding. Existing registered Explorer menus still point
to the old installation until explicitly updated. For menu testing, remove the
menu using the OLD application, wait for success (Windows can take minutes), then
close it and install using the NEW Qt application in its permanent folder. Both
menu buttons intentionally close the GUI before Windows package registration.
Do not move that registered folder. The existing shell DLL interface/name and
GUI command-line arguments are unchanged.

The older native Windows frontend remains available explicitly with
`-DBUILD_QT_GUI=OFF -DBUILD_WINDOWS_GUI=ON`. CLI-only Windows builds use both OFF.
The normal/default GUI now uses Qt, including `build_windows.ps1`.

## Interface languages

The bottom-row Language dropdown offers System default and 13 interface languages:
English, Simplified/Traditional Chinese, French, German, Spanish, Russian,
Japanese, Portuguese, Italian, Korean, Polish and Dutch. Language names
appear in their native spelling: Latin-script names are alphabetized, followed
by Russian, Simplified/Traditional Chinese, Japanese and Korean. System default
stays first. The system preference list selects the first
supported language; regional variants use the corresponding available translation,
and unsupported languages fall back to English.
Changes apply immediately and are remembered. Switching preserves paths, selected
operations and deletion settings, and is disabled while a job runs. Compact
Start/Cancel buttons sit at the left; Language and About are at the right.
There is no top menu bar or separate About Qt entry.
Application strings and language registration are centralized in `src/qt/i18n/`,
embedded in the executable; no language downloads or Linguist SDK are required.
The engine's original logs/prompts, Windows shell menu, installer output and
user documentation are not translated. Common Qt dialog controls are translated;
some Qt-owned messages may retain their English source. See
[language notes](docs/GUI-Languages.zh-CN.md).

## Using the interface

1. Browse to a file or folder, paste its absolute path, or drag one onto the window.
   Directories are recursive. Selecting a path never starts deletion.
2. Choose Compress, Decompress, Verify & delete .az files, or Verify & delete original files.
3. Review settings and press Start. **Delete source after check is enabled by default**
   for conversion. Uncheck it to retain inputs. Output is written beside the input;
   a separate output directory is not provided.
4. Manual conversion with source deletion asks before launch. Cleanup forces Full
   pair comparison and asks after verification. Unmatched, changed, read-only or
   otherwise unsafe files are retained and listed. The two Explorer “and start”
   entries start conversion immediately; the two cleanup entries always wait for Start.
5. Preview makes no data-file changes. Progress counts completed files, not bytes;
   it may stay unchanged during a large file or initial verification.
6. Cancel requests cooperative cancellation through the Windows named event or
   POSIX SIGINT handler. Wait for it to finish. Completed work is not rolled back.
   Closing a running window asks to cancel safely. Quit uses the same safe path.

Close on success follows the checkbox. Preview, error and cancellation keep the
window open. Cleanup additionally requires a complete report with zero retained
files. Cleanup writes a complete UTF-8 log in the system temporary directory; its
path is displayed. Save log exports that full report even if the visible log was
trimmed. The About button shows AstroZip version and license information.

## Packaging Windows for users

After testing, obtain the matching Qt base source once for distribution notices
and LGPL source availability. It is not necessary for ordinary local compilation:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\setup_qt_windows.ps1 -include_source
pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\package_windows.ps1 `
    -build_dir .\build-qt -release_version 1.4.0-preview.4
```

For a manually installed SDK, pass `-qt_source_dir` with that version's unmodified
qtbase source. The package helper collects actual vcpkg notices and Qt licenses,
includes matching Qt base source, invokes windeployqt, deploys the installed MSVC
release CRT, checks imports recursively and tests GUI startup from a relocated
staging folder with SDK/plugin environment overrides removed. It refuses to
publish an incomplete runtime bundle. Use Release builds; debug CRTs are not
included in release packages. Test on a clean Windows installation before release.

## macOS and Linux builds

GUI builds require shared Qt 6.4 or newer (Widgets and Test) and the existing C++20,
CMake 3.21.1+, Python and vcpkg prerequisites. `BUILD_QT_GUI` defaults ON. CLI-only
builds can set it OFF. The CI macOS recipe uses the Qt 6.8.3 SDK.

```sh
cmake -S . -B build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.8.3/macos \
  -DBUILD_QT_GUI=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

On Linux install the distribution's Qt development packages (Ubuntu/Debian:
`qt6-base-dev qt6-base-dev-tools libgl1-mesa-dev`) and omit the SDK prefix. Run
`build/astrozip_gui`, keeping the real `astrozip` beside it.

The macOS CLI is named `astrozip-cli` inside the bundle so it cannot overwrite the
GUI executable `AstroZip` on a case-insensitive filesystem. For an installed app:

```sh
/Applications/AstroZip.app/Contents/MacOS/astrozip-cli --help
```

On macOS run `open build/AstroZip.app` during development. A raw build bundle is
not a deployable download until dependencies are copied. On the Mac runner:

```sh
python tools/package_macos.py --build build --version 1.4.0-preview.4 \
  --qt-prefix /path/to/Qt/6.8.3/macos \
  --qt-source /path/to/Qt/6.8.3/Src/qtbase --triplet arm64-osx
```

The workflow produces an Apple Silicon ARM64 ZIP. There is no Intel download yet.
It deploys Qt/CLI, includes notices and matching Qt source, generates the existing
icon as ICNS, checks dependencies, ad-hoc signs and tests the extracted archive
from a new directory. This preview is **not Developer ID signed or Apple-notarized**.
macOS may require approval in System Settings > Privacy & Security after an
attempted launch. Approve only trusted downloads; do not disable system-wide checks.
Folder and volume permissions may also require approval. Qt 6.8 supports macOS 12+,
while the engine/runner SDK may raise the actual package minimum; test the intended
OS before advertising it. Human Mac testing of Finder launch, Retina layout,
permissions and downloaded-file approval remains necessary.

## Actions artifacts and releases

After successful build/test/packaging, download artifacts from the run summary:
`AstroZip-windows-x64-download`, `AstroZip-macos-arm64-download`, or
`AstroZip-linux-x64-download`. Each contains a versioned archive and checksums.
Windows also includes the project source snapshot. The Linux tar.gz preserves
executable permissions and needs system Qt 6; it is built on Ubuntu 24.04 x64.

Push the matching source and a new `v1.4.0-preview.4` tag. After all three jobs
pass, Actions verifies the four archives' checksums and creates a **draft
pre-release** with Windows, Mac, Linux, source and combined SHA256SUMS attached.
Review it under Releases, then click Publish release. Pushing main alone only
creates Actions artifacts. Existing releases are not overwritten. The release
job uses contents:write only for the tag-based draft assembly; build jobs stay
read-only. See [release instructions](docs/Publish-Preview.zh-CN.md).

## Qt licensing and replacement

AstroZip source remains MIT licensed. This GUI dynamically links Qt Core, Gui and
Widgets under LGPLv3. Windows/macOS release ZIPs contain Qt license texts,
matching unmodified qtbase source, and its third-party source notices. A commercial
Qt license is not required for this open-source build and distribution route.

To replace Qt, build shared Qt from the included source (including your changes),
then rebuild AstroZip with that SDK as CMAKE_PREFIX_PATH. Use the packaging helper
with the modified SDK and corresponding source. On macOS, changed bundles can be
locally re-signed using `codesign --force --deep --sign - /path/to/AstroZip.app`.
AstroZip does not restrict library replacement or debugging the modified program.
Microsoft runtime DLLs retain Microsoft's redistribution terms; they are not MIT.
