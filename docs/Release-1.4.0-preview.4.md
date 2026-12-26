# AstroZip 1.4.0 Preview 4 — 13 interface languages

The Windows, macOS and Linux Qt GUI now supports English, Simplified and Traditional Chinese, French, German, Spanish, Russian, Japanese, Portuguese, Italian, Korean, Polish and Dutch.

Choose a language from the dropdown at the bottom of the window, or follow the system language. Changes take effect immediately and are remembered. Native language names are retained; Latin-script names are alphabetized, followed by Russian, Chinese, Japanese and Korean.

The top menu bar has been removed. Compact Start and Cancel buttons are at the bottom left; Language and About are on the right. The separate About Qt entry has been removed; license notices remain in About and the download.

Interface labels, tooltips, status and application dialogs are translated. Original engine logs and prompts, Windows Explorer menu entries, installer output and user documentation remain in their existing languages. Language switching preserves paths and operation/deletion settings and is disabled while a job runs.

Downloads include GUI and CLI:

- Windows x64 ZIP: extract the complete folder and run astrozip_gui.exe. Qt and Microsoft runtimes are included.
- macOS Apple Silicon ARM64 ZIP: extract AstroZip.app and move it to Applications. Qt is included. This preview is ad-hoc signed, not Developer ID signed or notarized; there is no Intel Mac download.
- Linux x64 tar.gz: targets Ubuntu 24.04; install its system Qt runtime and run bin/astrozip_gui or bin/astrozip. This is not a universal self-contained Linux package.

**Source deletion remains enabled by default.** Uncheck Delete source after check to retain inputs, or use --keep on the CLI. Output is written beside the input. Verified cleanup still requires Full comparison and confirmation; retained paths and reasons remain in the complete cleanup log.

This GUI update does not change the engine or AZ 1.2 archive format. Executables still report 1.4.0-dev. The source is MIT-licensed; dependencies retain their own licenses. Windows/Mac bundles include matching Qt source and license notices.

The three-platform tag build must pass tests and package relocation checks before creating the release draft. SHA256SUMS covers Windows, Mac, Linux and source archives. GUI automation is headless; real desktop feedback remains welcome.

[Desktop guide](https://github.com/JoshuaShaw/AstroZip/blob/v1.4.0-preview.4/README-Desktop.md) · [Language notes](https://github.com/JoshuaShaw/AstroZip/blob/v1.4.0-preview.4/docs/GUI-Languages.zh-CN.md)
