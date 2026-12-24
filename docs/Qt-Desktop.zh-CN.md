# Windows / macOS / Linux 共用 Qt 图形界面

三个平台现在默认使用同一套 Qt 6 Widgets 界面，复用现有压缩核心。
包含文件/目录选择、拖放、压缩、解压、Full 校验后删除、线程和文件任务数、预览、
日志保存、百分比进度、安全取消、成功后自动关闭。
Windows 保留现有六项 Explorer 菜单以及 Install menu / Remove menu，程序仍叫
`astrozip_gui.exe`。命名事件取消接口不变；macOS/Linux 通过 SIGINT 安全取消。

Windows/Mac 普通用户不安装 Qt：Windows 下载包包含所需 Qt DLL、插件和微软 Release CRT，
Mac 下载包包含 Qt 框架、插件、CLI 和应用资源。开发者编译需要 Qt SDK，但无需
Qt Creator 或第二套 IDE。Windows 首次下载和验证见
[Qt Windows 快速验证](Qt-Windows-Quickstart.zh-CN.md)，英文完整说明见根目录 README-Desktop.md。

转换默认在原位置输出，默认勾选校验后删除源文件；需要保留时取消勾选。
校验删除始终要求 Full 比较和最终确认。未匹配、修改、只读、取消等未处理路径
写入完整日志，存在遗留文件时不自动关闭。两项校验删除菜单都不会自动开始。

Finder 右键菜单尚未加入。Mac 首阶段交付可双击启动的 `.app`，CI 生成 ARM64 包；
暂无 Intel 下载包。Mac 包使用本地完整性签名，没有 Developer ID 签名和 Apple 公证。
用户可能需要在系统设置“隐私与安全性”批准可信下载；不要关闭系统级安全检查。

推送后，Actions 对所有平台执行构建和真实 CLI/Qt 界面测试。成功后从 Artifacts 下载：

- AstroZip-windows-x64-download：Windows 最终 ZIP、项目源代码快照、校验文件和说明。
- AstroZip-macos-arm64-download：Mac 最终 ZIP 和校验文件。
- AstroZip-linux-x64-download：保留执行权限的 Linux tar.gz，需要系统 Qt 6 运行库，目标 Ubuntu 24.04 x64。

Windows/Mac 最终 ZIP 同时包含 Qt 许可证、匹配的 Qt base 源码及其第三方声明。
推送 main 只生成构建产物；推送预览标签后，三平台全部通过会自动汇总附件和校验文件，
创建预发布草稿。审阅后点击 Publish release。详见 [发布步骤](Publish-Preview.zh-CN.md)。
用户安装说明见 [中文下载说明](Download.zh-CN.md)。
