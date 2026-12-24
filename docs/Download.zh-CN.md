# AstroZip 1.4.0 Preview 3 下载与安装

从 [GitHub Releases](https://github.com/JoshuaShaw/AstroZip/releases) 选择
`v1.4.0-preview.3`，展开 Assets，按平台下载。三个版本均包含图形界面和命令行工具，
无需自己编译。预览版建议先使用数据副本验证。

| 平台 | 下载文件 | 启动方式 | 运行库 |
| --- | --- | --- | --- |
| Windows x64 | AstroZip-1.4.0-preview.3-windows-x64.zip | 完整解压后运行 astrozip_gui.exe；CLI 为 astrozip.exe | 已包含 Qt 和微软运行库 |
| macOS Apple Silicon | AstroZip-1.4.0-preview.3-macos-arm64.zip | 解压后将 AstroZip.app 移至 Applications，双击启动 | 已包含 Qt |
| Linux x64 | AstroZip-1.4.0-preview.3-linux-x64.tar.gz | 用 tar 解压，运行 bin/astrozip_gui；CLI 为 bin/astrozip | Ubuntu 24.04 的系统 Qt 6 运行库 |

暂无 Intel Mac 和 ARM Linux 下载包。Linux 不是通用免依赖包；其他发行版需要
兼容的 glibc、libstdc++ 和 Qt，或自行编译。Ubuntu 24.04 可执行：

```sh
sudo apt-get update
sudo apt-get install libqt6widgets6t64 qt6-qpa-plugins libgl1
tar -xzf AstroZip-1.4.0-preview.3-linux-x64.tar.gz
cd AstroZip-1.4.0-preview.3-linux-x64
./bin/astrozip_gui
./bin/astrozip --help
```

Linux 图形界面在桌面会话中运行。解压时使用 tar 保留可执行权限；保持两个程序在同一 bin
目录中。普通用户不需要 Qt 开发包、Qt Creator 或编译器。详细说明见 [README-Linux.md](../README-Linux.md)。

Mac 的 CLI 位于 `/Applications/AstroZip.app/Contents/MacOS/astrozip-cli`。
Mac 包没有 Developer ID 签名或 Apple 公证，只有本地完整性签名。首次尝试启动后，
可能需要在系统设置“隐私与安全性”批准可信下载；不要关闭系统级安全检查。
数据目录访问也可能需要授权。自动化测试不代表覆盖所有 Finder、权限和安全提示场景。

## 更新 Windows 右键菜单

若旧版本已经安装菜单，先在旧版里点击 Remove menu，等待完成（Windows 可能需要数分钟），
关闭旧版。把新版完整解压到长期保留的位置，再用新版 Install menu 安装。
不要直接覆盖正在被 Explorer 加载的旧 DLL，不要在安装菜单后移动文件夹。
菜单安装仍需 Windows SDK 和管理员确认；普通压缩、解压不需要。
Windows 预览版未使用公众信任证书签名。完整说明见 [Windows 使用说明](../README-Windows.zh-CN.md)。

Linux 和 Mac 隐藏 Install menu / Remove menu；当前没有 Finder/Linux 文件管理器右键集成。

## 使用前确认

选择文件或目录，选择操作，按 Start。目录递归处理。输出仍在输入旁边。
**转换默认勾选校验后删除源文件**：需要保留时取消勾选；命令行加 `--keep`。
校验清理始终先 Full 比较配对，再确认删除；未处理文件的完整路径及原因写入日志。
预览、取消、错误或仍有遗留项目时不会自动关闭。

同一 Release 的 SHA256SUMS 文件列出 Windows、Mac、Linux 与源码四个压缩包的 SHA-256。
不要把 GitHub 自动提供的 Source code 当成可运行程序。
Windows/Mac 包包含匹配的 Qt 源码和许可证，项目源码采用 MIT；依赖保留各自许可证。
三平台由 Actions 构建和测试；界面自动测试为无窗口模式，欢迎反馈真实桌面使用情况。
