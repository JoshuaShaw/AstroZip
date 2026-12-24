# Linux download — AstroZip 1.4.0 Preview 3

Download `AstroZip-1.4.0-preview.3-linux-x64.tar.gz` from the GitHub Release.
It contains both `bin/astrozip_gui` (Qt GUI) and `bin/astrozip` (CLI).
No compilation is required. This build targets **Ubuntu 24.04 LTS, x86-64**.
Other distributions need compatible glibc, libstdc++ and Qt libraries; this is
not an AppImage or a universal self-contained Linux download. ARM Linux is not
included. Exact build OS and linked libraries are recorded in BUILD-INFO.json
and DEPENDENCIES.json in the package.

## Start

On Ubuntu 24.04 install the system Qt runtime and plugins once:

```sh
sudo apt-get update
sudo apt-get install libqt6widgets6t64 qt6-qpa-plugins libgl1
```

Qt development tools and Qt Creator are not required. The distribution supplies
Qt and its updates; AstroZip's Linux archive does not redistribute Qt libraries.

Extract with `tar` to preserve executable permissions, then launch:

```sh
tar -xzf AstroZip-1.4.0-preview.3-linux-x64.tar.gz
cd AstroZip-1.4.0-preview.3-linux-x64
./bin/astrozip_gui
./bin/astrozip --help
```

Run the GUI in a graphical desktop session. For missing-library diagnostics use
`ldd ./bin/astrozip_gui` and `ldd ./bin/astrozip`. On other distributions use their
package manager for the equivalent dependencies or build from source.
Do not download individual shared libraries from arbitrary websites.

## Data and interface

Select a file/folder, choose an operation, and press Start. Directories are
recursive. The output is written beside each input. **Delete source after check
is enabled by default**; uncheck it to preserve original files during compression
or archives during decompression. Try copies first. For the CLI, retain inputs:

```sh
./bin/astrozip /path/to/data -c --keep
./bin/astrozip /path/to/data -d --keep
```

Verified cleanup always performs Full pair comparison before deletion. Retained
or unprocessed files are listed with paths and reasons in the complete cleanup
log. Preview, cancellation, errors and retained items keep the GUI open.
Install menu / Remove menu are Windows-only and are hidden on Linux and macOS.
Desktop file-manager integration is not included in this Linux preview.
See README-Desktop.md for all controls and license information.

## Verification and updates

Download the release's SHA256SUMS file alongside the archives and compare the
Linux entry with `sha256sum AstroZip-1.4.0-preview.3-linux-x64.tar.gz`.
Close the app, extract a new release into a separate directory, and launch it
there. Keep its two executables together. Do not unpack it over active binaries.
The automated tests include headless GUI/CLI tests and startup after extracting
and relocating the actual package; desktop/session testing is still welcome.
