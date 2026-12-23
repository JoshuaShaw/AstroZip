# Windows 验证三平台共用 Qt 界面

本更新包已合并之前未安装的 Mac/Linux 更新。不需要安装旧更新包。
覆盖到 `D:\Studio\C\AstroZip` 后，先在本地验证，确认满意再提交。

## 普通用户与开发者的区别

- 普通用户：完整解压正式打包的 Windows ZIP，直接运行 `astrozip_gui.exe`。
  Qt DLL、插件和微软 Release CRT 会随包提供，不必安装 Qt 或开发环境。
- 你作为开发者：编译需要 Qt 的头文件、链接库和部署工具，也就是 Qt SDK。
  现有 Visual Studio Build Tools 继续使用；不用安装 Qt Creator，不用再装一套 IDE。
  选择 MSVC x64 共享库版本，不选 MinGW 或 ARM 版。

## 首次配置与编译

在现有开发终端进入仓库根目录，执行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\setup_qt_windows.ps1

powershell.exe -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\build_qt_windows.ps1

.\build-qt\Release\astrozip_gui.exe
```

首条命令下载 Qt 6.8.3 MSVC 2022 x64 SDK，默认放在
`%LOCALAPPDATA%\AstroZip\Qt`，只需执行一次。不会安装 Qt Creator，也不会永久修改 PATH。
VS 2026 的新版 MSVC 可以链接兼容的 MSVC 2022 Qt SDK；部署时使用新版编译器自带 CRT。
如果已有该 SDK，可以跳过下载，通过 `-qt_prefix` 指定路径。

第二条命令自动从 VCPKG_ROOT 或原来的 `build\CMakeCache.txt` 读取 vcpkg 位置，
在独立的 `build-qt` 目录配置、编译并测试。Qt 和微软运行库会自动复制到 Release。
若未找到 vcpkg，增加 `-vcpkg_root 'C:\你的vcpkg目录'`。
旧 `build` 目录及其可执行程序不会被覆盖。

后续修改只需：

```powershell
cmake --build build-qt --config Release --parallel
ctest --test-dir build-qt -C Release --output-on-failure
.\build-qt\Release\astrozip_gui.exe
```

编译前关闭正在运行的 Qt GUI。Windows、Mac、Linux 的布局、参数、进度、日志、
校验删除和关闭策略使用同一套代码；Windows 保留原有命名事件安全取消和菜单安装功能。
Windows 可做主要功能验证，Mac 的权限、打包与显示仍需平台验证。

## 建议本地检查

请使用测试副本：压缩/解压的字节还原、保留源文件、两种校验删除、未配对文件报告、
预览、取消、成功后关闭及不关闭、中文路径、Browse 文件/文件夹、拖放。
Help 菜单中的 About Qt 可用于确认正在运行 Qt 版。

原右键菜单仍指向旧安装位置，不会因为编译新目录自动切换。
如需更新菜单，先在旧程序选择 Remove menu，等待成功，再在新程序选择 Install menu。
注册后不要移动新目录；安装/删除菜单时 GUI 关闭是主动释放包身份。
第一次只测试界面时，可以暂不操作右键菜单。

## 之后才打包、提交

本地编译不需要下载 Qt 源码。准备发布时，再运行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\setup_qt_windows.ps1 -include_source

pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\package_windows.ps1 `
    -build_dir .\build-qt -release_version 1.4.0-preview.3
```

匹配的 Qt base 源码和许可证会进入发布 ZIP，满足共享 Qt 的源码提供和告知要求。
不要只发编译目录里的单个 EXE。现有 `preview.2` 不变，新界面使用下一预览版本。

确认测试完成后：

```powershell
git diff --stat
git add -- CMakeLists.txt build_windows.ps1 .github/workflows/build.yml `
    README.md README.zh-CN.md README-Windows.md README-Windows.zh-CN.md `
    README-Desktop.md THIRD_PARTY_NOTICES.md src/qt tests/qt_smoke.cpp `
    tools/setup_qt_windows.ps1 tools/build_qt_windows.ps1 `
    tools/deploy_qt_windows.ps1 tools/package_windows.ps1 tools/package_macos.py `
    packaging/macos docs/Qt-Desktop.zh-CN.md docs/Qt-Desktop-Validation.md `
    docs/Qt-Windows-Quickstart.zh-CN.md
git commit -m "Unify desktop GUI with Qt on Windows macOS and Linux"
git push origin main
```

推送后 Actions 会新增一次运行。Windows 也会执行新的 Qt GUI 测试和部署检查。
Mac ARM64 如果仍因服务器容量不足无法启动，可以稍后重跑，这与界面编译错误不同。
