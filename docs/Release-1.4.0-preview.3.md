# AstroZip 1.4.0 Preview 3 — Qt desktop GUI for Windows, macOS and Linux

This preview brings the same Qt desktop interface to all three platforms, with
both GUI and command-line tools available as prebuilt downloads.

- Windows x64: `AstroZip-1.4.0-preview.3-windows-x64.zip`; extract the complete
  folder and run `astrozip_gui.exe`. Qt and Microsoft runtime files are included.
- macOS Apple Silicon: `AstroZip-1.4.0-preview.3-macos-arm64.zip`; extract and move
  `AstroZip.app` to Applications. Qt is included. No Intel Mac download yet.
- Linux x64: `AstroZip-1.4.0-preview.3-linux-x64.tar.gz`; extract with tar and run
  `bin/astrozip_gui` or `bin/astrozip`. Targets Ubuntu 24.04 LTS and requires its
  system Qt 6 runtime. See README-Linux.md; this is not a universal Linux bundle.

The shared GUI supports file/folder selection, drag and drop, compression,
decompression, Full verified cleanup, progress percentage, preview, logs,
cooperative cancellation and optional close on success. Windows retains its six
Explorer actions. Finder/Linux file-manager integration is not included.

**Source deletion is enabled by default.** Uncheck “Delete source after check”
to keep conversion inputs, or use `--keep` on the CLI. Output is written beside
the input. Test with copies first. Verified cleanup requires Full comparison and
confirmation, and lists retained/unprocessed paths in its complete log.

If updating an installed Windows Explorer menu, first use the OLD application's
Remove menu and wait for completion. Close it, extract the NEW version into its
permanent folder, then use Install menu there. Do not move that registered folder.
Explorer menu installation remains an optional development signing workflow
requiring the Windows SDK and administrator approval. Ordinary use does not.

The Windows preview is unsigned. The Mac application is ad-hoc signed, **not
Developer ID signed or Apple-notarized**; macOS may require approval in System
Settings > Privacy & Security after an attempted launch. Approve only a download
you trust; do not disable system-wide security. Folder permissions may also need
approval. Automated Mac testing does not cover every Finder/Gatekeeper scenario.

Archives are built by GitHub Actions from the release tag after platform tests.
Windows/Mac packaging also deploys dependencies and checks relocated startup;
Linux checks extracted startup against system libraries. GUI tests run headlessly.
SHA-256 checksums cover all four release archives, including the project source
snapshot. Windows/Mac downloads include matching Qt base source and license texts.
AstroZip remains MIT licensed; Qt and other dependencies retain their own licenses.

The executable still reports 1.4.0-dev; this download is labelled 1.4.0-preview.3.
The AZ archive format remains 1.2; this update does not change that format.

Usage: [Desktop guide](https://github.com/JoshuaShaw/AstroZip/blob/v1.4.0-preview.3/README-Desktop.md),
[Linux guide](https://github.com/JoshuaShaw/AstroZip/blob/v1.4.0-preview.3/README-Linux.md),
[中文下载说明](https://github.com/JoshuaShaw/AstroZip/blob/v1.4.0-preview.3/docs/Download.zh-CN.md).
