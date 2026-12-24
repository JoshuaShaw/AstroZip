# 发布 1.4.0 Preview 3（三平台 GUI + CLI）

不需要购买 Mac，也不需要在 Windows 虚拟机安装 macOS。
由各自的 GitHub 托管 runner 编译、测试、打包；Windows 本地仍可验证共用 Qt 界面。
Mac 的自动化测试不替代真实 Finder/Gatekeeper、权限和界面人工测试。

## 1. 提交和推送本次发布更新

解压更新包到仓库根目录，先检查变更：

```powershell
git diff --stat
git status --short
git add -- .github/workflows/build.yml README.md README.zh-CN.md README-Desktop.md `
    README-Linux.md docs/Download.zh-CN.md docs/Publish-Preview.zh-CN.md `
    docs/Release-1.4.0-preview.3.md docs/Package-Windows.zh-CN.md `
    docs/Qt-Desktop.zh-CN.md tools/package_linux.py tools/prepare_release.py `
    tests/release_packages.py

git commit -m "Prepare Qt desktop preview release for Windows macOS and Linux"
git push origin main
```

本次更新只修改打包、工作流和文档，不修改压缩引擎或 GUI 源码。
如另有本地源码改动，应先单独审阅、测试并提交，确保标签指向实际要发布的代码。
不要仅重新运行旧提交的 Actions，它不会采用新工作流。

## 2. 等待新的 main 构建三平台全部通过

打开 https://github.com/JoshuaShaw/AstroZip/actions ，确认本次提交 Windows、Linux、
Mac 三个 job 成功。普通 main 推送生成 Artifacts，不会创建 Release。

Mac runner 没有分配成功的容量错误可以重试；编译、测试、打包错误应修复后再发布。
Linux 新打包步骤会检查解压后 GUI 和 CLI 的启动，并保留程序执行权限。

## 3. 创建新标签

确认当前 HEAD 就是成功构建的提交，工作区没有未提交的发布源码修改：

```powershell
git status --short
git log -1 --oneline
git tag -a v1.4.0-preview.3 -m "AstroZip 1.4.0 Preview 3 - Qt desktop"
git push origin v1.4.0-preview.3
```

标签构建会再执行三平台测试和打包。不要移动已经公开发布的旧标签，不要覆盖 preview.2。
若 preview.3 已存在，先核实其状态；不要用 -f 强行改写。

## 4. 审阅并发布草稿

标签构建三平台全部成功后，工作流自动创建一个 **Draft + Pre-release**，包含：

- AstroZip-1.4.0-preview.3-windows-x64.zip
- AstroZip-1.4.0-preview.3-macos-arm64.zip
- AstroZip-1.4.0-preview.3-linux-x64.tar.gz
- AstroZip-1.4.0-preview.3-source.zip
- AstroZip-1.4.0-preview.3-SHA256SUMS.txt（上述四个归档的合并校验值）

发布说明来自 docs/Release-1.4.0-preview.3.md。
打开 https://github.com/JoshuaShaw/AstroZip/releases ，编辑对应草稿，核对五个附件、
版本、平台和 Pre-release 标记，然后点击 **Publish release**。
这一步之前用户看不到该草稿下载。Actions Artifacts 是构建产物，Release Assets 才是
面向普通用户的长期下载入口。

发布 job 使用 GITHUB_TOKEN 的 contents:write；构建 job 只有只读权限。
若自动创建草稿因仓库策略失败，构建附件仍可从标签运行的 Artifacts 下载，手动创建同标签
Pre-release 并上传内层实际程序归档。不要把 Actions 下载的外层 artifact ZIP 当成最终程序包，
尤其不要把解压后的 Linux bin 重新用普通 ZIP 打包而丢失可执行权限。
不要混用不同提交、不同标签或失败构建的产物。

## 支持范围和使用说明

本次提供 Windows x64、Mac Apple Silicon ARM64、Ubuntu 24.04 x64。
Windows/Mac 附带 Qt；Linux 用户安装系统 Qt 6 运行库，不需要 Qt SDK 或自行编译。
没有 Intel Mac、ARM Linux 下载包。Linux 不是通用免依赖包。
Mac 包只有 ad-hoc 签名，没有 Developer ID 签名或 Apple 公证。
参考 docs/Download.zh-CN.md 和 README-Linux.md，发布说明中不要省略这些区别。
