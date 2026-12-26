# 发布 1.4.0 Preview 4：13 种界面语言

本次是在已发布 preview.3 上更新 Qt 界面：13 种语言、底部紧凑操作区和语言下拉框。
不移动 preview.3 标签，不覆盖它的附件。发布仍由用户自己提交、打标签和点击发布。

## 本地验证

覆盖完整更新包，关闭正在运行的 GUI，在项目根目录执行：

```powershell
cmake --build build-qt --config Release --parallel
ctest --test-dir build-qt -C Release --output-on-failure
.\build-qt\Release\astrozip_gui.exe
```

测试通过并确认界面后，关闭 GUI，再提交下列文件。不要把 .vscode 的个人 Qt 路径配置
提交到仓库。不需要本机生成 Windows 压缩包，三平台附件由 Actions 生成。

## 提交与推送

```powershell
git status --short
git add -- CMakeLists.txt README.md README.zh-CN.md README-Desktop.md README-Linux.md `
    src/qt tests/qt_smoke.cpp tests/i18n_catalogs.py .github/workflows/build.yml `
    tools/package_windows.ps1 docs/GUI-Languages.zh-CN.md docs/Download.zh-CN.md `
    docs/Package-Windows.zh-CN.md docs/Publish-Preview.zh-CN.md docs/Release-1.4.0-preview.4.md
git diff --cached --stat
git commit -m "Add 13 GUI languages and prepare 1.4.0 preview 4"
git push origin main
```

在 https://github.com/JoshuaShaw/AstroZip/actions 确认本次 main 提交的三平台构建成功。
本轮工作流的分支候选版本已经改为 preview.4；下载 Action 使用支持 Node.js 24 的
v8.0.2，替换会产生弃用提醒的 v5。

## 创建新标签

确认 HEAD 就是要发布且已经验证的提交。只创建新标签，不强制移动旧标签：

```powershell
git log -1 --oneline
git tag -a v1.4.0-preview.4 -m "AstroZip 1.4.0 Preview 4 - 13 GUI languages"
git push origin v1.4.0-preview.4
```

标签推送会触发三平台编译、测试、打包和解压后启动检查。全部成功后，工作流自动
创建 Draft + Pre-release，附上 Windows、macOS、Linux、源码四个归档与合并 SHA256SUMS。
发布说明自动读取 docs/Release-1.4.0-preview.4.md，不会误用 preview.3 说明。

打开 https://github.com/JoshuaShaw/AstroZip/releases ，编辑 preview.4 草稿，核对版本、
五个附件及 Pre-release 标记，点击 Publish release。main 推送本身不会公开发布版本。

Windows x64/Mac Apple Silicon ARM64 包自带 Qt；Linux x64 目标 Ubuntu 24.04，使用
系统 Qt 6。没有 Intel Mac 或 ARM Linux 包。Mac 未做 Developer ID 签名或 Apple 公证。
默认源文件删除、校验清理和 AZ 1.2 格式保持原有行为。不要混用不同提交的构建产物。
