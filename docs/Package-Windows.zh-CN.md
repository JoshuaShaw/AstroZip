# Windows 预览版发布候选打包

完成 Release 编译和完整测试后，在项目根目录运行：

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File .\tools\package_windows.ps1 -release_version 1.4.0-preview.1
```

脚本只做本地打包，不上传 GitHub，不签名，不修改证书或注册表，不重新运行数据压缩任务。
默认检查 build/Release 的三个应用文件，验证为 x64 PE，核对 CLI 版本，使用本次构建工具的
Dumpbin 检查直接与延迟加载 DLL 依赖。当前配方要求 x64-windows-static，发现未包含的非系统
动态库会停止。默认从 build/vcpkg_installed 收集实际安装版本与许可证。
可用 -build_dir 和 -vcpkg_installed_dir 指定不同目录。

输出目录为 build/release_packages，包含：

- AstroZip-1.4.0-preview.1-windows-x64.zip：两个 exe、Shell DLL、可选开发菜单安装脚本和模板、使用说明、许可证与依赖清单。
- AstroZip-1.4.0-preview.1-source.zip：白名单项目目录的本地源码快照，包含尚未提交的新文件。
- AstroZip-1.4.0-preview.1-SHA256SUMS.txt：两个 ZIP 的校验值。
- AstroZip-1.4.0-preview.1-release-notes.md：待检查的 GitHub 发布说明。

不打包整个 build/Release，不复制测试 exe、PDB、本机证书、私钥或本机签好的 MSIX。
源码快照也排除开发证书、构建产物和缓存；它不是一个全面的敏感信息扫描器，发布者仍需审阅。

普通用户解压后直接运行 astrozip_gui.exe，无需 Python、Conda、编译器或 Windows SDK。
菜单安装仍是开发测试流程，另需 Windows SDK 和管理员确认，不应描述为已完成的正式安装器。
本次工具不会把当前本机开发证书转化为公众信任签名。

发布前检查 README-Windows.md 中的默认删除、Quick 检查、成功关闭窗口等说明；检查实际许可证。
LICENSE 和 THIRD_PARTY_NOTICES.md 之外，各安装端口的许可证放在 licenses/third_party。
这是许可证资料收集和构建依赖检查，不替代对实际分发版本的最终审阅。

Build-Info 记录本地 Git 提交、工作区是否有改动和源码快照散列；有改动不等于已经发布了对应源码。
需要先提交并推送与测试二进制对应的源码，再用该提交创建 v1.4.0-preview.1 标签及预发布 Release。
上传程序 ZIP、源码快照和校验文件，把发布说明复制到 Release 正文。

如果同版本的输出文件已存在，脚本停止而不覆盖；可移走旧候选包或使用下一个预览编号。
打包辅助逻辑已检查语法、真实 x64 PE 识别、无效 PE 拒绝、Unicode/dotfile ZIP 往返和证书／缓存排除。
完整的 Windows DLL 检查和实际依赖收集需要在 Windows 构建机器执行。
