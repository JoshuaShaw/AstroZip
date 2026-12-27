# AstroZip 1.4.0 开发版

Windows、macOS、Linux 现在共用 Qt 图形界面，见
[桌面版说明](README-Desktop.md) 和 [中文更新说明](docs/Qt-Desktop.zh-CN.md)。
Windows 本地可验证同一套界面。Windows/Mac 发布包自带 Qt，Linux 使用系统 Qt 6；开发者首次构建需配置 Qt SDK。Finder/Linux 文件管理器右键菜单尚未提供。

Preview 4 新增 13 种界面语言，底部提供紧凑的开始／取消、语言下拉框和关于按钮，
支持系统语言识别与选择记忆。引擎日志、右键菜单和安装脚本保持原样。
详见 [界面语言说明](docs/GUI-Languages.zh-CN.md)。

## 下载 1.4.0 Preview 4

[GitHub Releases](https://github.com/JoshuaShaw/AstroZip/releases) 提供 Windows x64、
macOS Apple Silicon ARM64、Ubuntu 24.04 x64 的 GUI 和命令行预编译包，无需自己编译。
详见 [中文下载与更新说明](docs/Download.zh-CN.md)。暂无 Intel Mac 或 ARM Linux 包。
Mac 未做 Apple 公证；Linux 需要系统运行库，不是通用免依赖包。

## 开发者 SDK（1.0 预览版）

其他软件可通过 **AstroZip Codec SDK** 加入 `.az` 支持。提供兼容 C 的接口，
内部复用现有 C++ 引擎，不依赖 Qt，也不启动命令行程序。支持源码集成和预编译共享库。

- [SDK 1.0.0 下载：Windows x64／Linux x64／macOS Apple Silicon](https://github.com/JoshuaShaw/AstroZip/releases/tag/sdk-v1.0.0)
- [中文接入说明](docs/SDK.zh-CN.md) · [英文文档与 C/Python 示例](sdk/README.md)
- [公开 C 头文件](sdk/include/astrozip.h)

支持文件压缩、解压、Full 校验与归档信息查询。**SDK 始终保留输入文件，拒绝覆盖已有
输出**，与桌面／命令行转换的默认删除策略不同。第一版为文件级接口，暂不提供流式或
随机访问。源码采用 MIT 授权，依赖保留各自许可证；SDK 与桌面应用分别管理版本。

预编译 SDK 解压后，将其根目录加入 `CMAKE_PREFIX_PATH`，通过
`find_package(AstroZipCodec 1 CONFIG REQUIRED)` 和 `AstroZip::Codec` 接入。
SDK 下载包与普通 GUI／命令行应用下载包分开提供。

**下载 Windows 版本后，请先阅读 [Windows 安装与使用说明](README-Windows.zh-CN.md)**（[English](README-Windows.md)）。包含右键菜单安装／删除、六个操作、目录移动、更新卸载及默认删除源文件的说明。

Windows 图形界面：编译后运行 `build\Release\astrozip_gui.exe`。支持选择或拖入文件／目录、压缩解压、进度、取消以及安装右键菜单。默认勾选删除源文件；需要保留时取消勾选。详见 [Windows 界面说明](docs/Windows-GUI.zh-CN.md)。

C++20 天文文件命令行归档工具，支持递归压缩、解压、校验及配对清理。当前支持 FITS、SER、AVI、XISF 和 TIFF；可信的已压缩内容采用 STORE。

本次任务供给和硬件CRC更新见 [1.3.7 说明](docs/Release-1.3.7.md)，默认删除策略见 [1.3.6 说明](docs/Release-1.3.6.md)，写入对照及即时删除设置见 [并行校验与写入](docs/Parallel-IO.zh-CN.md)。历史并发与规范说明见 [1.3 说明](docs/Release-1.3.md)。

## Windows 构建

使用 MSVC、CMake、vcpkg 和 Python。已有 VS Code 项目保留本机 .vscode 与 vcpkg.json 基线配置。执行 CMake: Configure，选择 Release，按 F7。或在开发者 PowerShell 中执行：

~~~powershell
.\build_windows.ps1 -VcpkgRoot "C:\你的vcpkg目录"
ctest --test-dir build-qt -C Release --output-on-failure
~~~

## 使用

~~~powershell
.\build\Release\astrozip.exe "E:\AstroZipTest" -c --keep --threads=8 --file-jobs=2 --profile
.\build\Release\astrozip.exe "E:\AstroZipTest" -d --keep --threads=8 --file-jobs=2 --profile
~~~

默认在整批成功后统一删除源文件：压缩删除原文件，解压删除对应归档。--keep 显式保留源文件，--delete=deferred 显式选择默认的统一删除，--delete=immediate 在每个文件验证并发布成功后逐项删除，允许多个文件并发；默认按字节加权文件规模、计算线程和内存预算选择文件并发；显式 --file-jobs 优先，严格一次只处理一个文件可指定 --file-jobs=1。默认 Quick，仅抽样检查已有配对，Normal 完整摘要检查，Full 实际解码配对比较。新归档与新恢复文件仍强制完整校验。

目录比较脚本位于 tools/compare_directories.ps1；并发对照脚本位于 tools/benchmark_file_jobs.ps1。脚本只在生成的测试目录工作，不修改输入目录原件。

本轮 Windows、Linux x64、macOS ARM64 均已通过 Actions 构建与测试。真实桌面、权限提示和其他系统版本仍欢迎验证；建议先用数据副本。

压缩后的强制 Full 校验现使用共享线程池。解压可指定 --writer=stream|native，默认 stream；解压 --reader 默认 native-sequential。原生写入同样必须同步、关闭和完整回读校验后才发布输出。

硬件利用对照见 [Hardware-Feed.zh-CN.md](docs/Hardware-Feed.zh-CN.md)。--profile 额外显示线程池占用、队列峰值和进程平均使用的CPU核数。--crc=portable 可用于对照校验耗时，默认auto在支持SSE4.2的x86/x64上使用CRC32C指令，其它平台保留相同结果的软件实现。
