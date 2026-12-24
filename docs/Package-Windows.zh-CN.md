# Windows Qt 预览版打包

三平台标签发布优先使用 [Actions 发布流程](Publish-Preview.zh-CN.md)，无需本机重新打包。
以下用于本地 Windows 候选验证，不会上传或发布 GitHub，也不改变菜单注册和证书。

先完成 Qt Release 编译和测试，然后取得匹配的 Qt base 源码：

```powershell
cmake --build build-qt --config Release --parallel
ctest --test-dir build-qt -C Release --output-on-failure
powershell.exe -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\setup_qt_windows.ps1 -include_source
pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\package_windows.ps1 -build_dir .\build-qt `
    -release_version 1.4.0-preview.3
```

若使用自己安装的 Qt SDK，可传 -qt_source_dir 指定该版本匹配的 qtbase 源码。
不要混用旧 build 目录的 native GUI 与新 build-qt 的程序。
默认检测 build-qt（存在时），否则 build；建议明确传入 -build_dir。

脚本检查 x64 PE、CLI 版本和实际 DLL 依赖。核心使用 x64-windows-static；Qt GUI
动态链接 Qt，打包时部署 Qt DLL、插件和微软 Release CRT。收集匹配的 Qt 源码、
Qt/第三方许可证和实际 vcpkg 端口声明，检查移动目录后的 GUI 自检。
普通用户完整解压后运行 astrozip_gui.exe，不需要 Qt SDK、编译器、Python 或 Windows SDK。

输出位于所选 build 目录的 release_packages：

- AstroZip-1.4.0-preview.3-windows-x64.zip
- AstroZip-1.4.0-preview.3-source.zip
- AstroZip-1.4.0-preview.3-SHA256SUMS.txt
- AstroZip-1.4.0-preview.3-release-notes.md（本地 Windows 候选说明）

同版本文件存在时停止，不自动覆盖。最终三平台 Release 使用
Release-1.4.0-preview.3.md，并合并 Windows、Mac、Linux 和源码四个归档的校验值。

不复制测试 exe、PDB、开发证书、私钥或本机签好的 MSIX。源码快照来自白名单目录，
发布者仍应审阅工作区，确保提交源码与实际构建一致。Build 信息记录提交和工作区状态。
菜单安装仍是可选开发签名流程，另需 Windows SDK 和管理员确认；不是正式安装器。
本预览没有公众信任证书签名。默认源文件删除等使用说明见 README-Windows.zh-CN.md。
