# AstroZip 1.4.0-dev

Native Windows GUI with file/directory selection, single-item drag/drop,
compression/decompression, source-deletion policy, verification selection,
thread/file-job controls, progress, bounded UTF-8 log export and cooperative cancellation.
Explicit per-user Explorer menu installation/removal supports traditional context menus.
Windows 11 exposes these under Show more options.

The GUI launches the adjacent CLI directly with restricted handle inheritance and
correct Windows argument quoting. CLI prompts remain explicit Yes/No decisions.
An internal named-event option enables cooperative cancellation without terminating workers.
The archive format, codecs, mandatory verification and existing CLI defaults remain unchanged.

CMake builds the GUI by default on Windows and adds portable helper vectors,
Windows named-event cancellation tests, and an interactive Windows GUI smoke test.
Existing CI baseline/platform fixes are retained. No new external library is required.

See [English GUI guide](Windows-GUI.md) or [中文界面说明](Windows-GUI.zh-CN.md).
This is a development preview. Local validation: GUI Windows cross-compile/link,
portable helper tests and Linux regressions. Native Windows runtime validation remains pending.
