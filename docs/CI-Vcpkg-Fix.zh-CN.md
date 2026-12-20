# GitHub Actions vcpkg 基线读取修复

适用于当前 AstroZip 1.3.7；不包含尚在开发的 Windows GUI，不修改压缩算法、CLI 默认值或依赖清单。

## 已核实的根因

运行 https://github.com/JoshuaShaw/AstroZip/actions/runs/50673657461 的三个任务均在 Configure 阶段失败，尚未编译源码。runner 预装的 vcpkg 无法读取项目所锁定提交的 versions/baseline.json。

已通过微软官方仓库 API 确认提交 0e76439d21ed46792307e94b5b1b4c9890f5dae0 存在，且该提交的 versions/baseline.json 可读取，含 blake3、cfitsio、expat、zlib、zstd 的条目。因此不删除或替换项目 baseline，也不通过跳过测试掩盖失败。日志后续的 CMAKE_MAKE_PROGRAM/CMAKE_CXX_COMPILER 未设置是在配置中断后出现，不能先据此判断平台不支持。

## 修改

- 从项目 vcpkg.json 读取并校验完整 baseline 提交。
- 另行检出 microsoft/vcpkg 到 .ci/vcpkg，使用同一 baseline 且获取完整版本历史。
- 先验证 baseline 文件存在，再运行各平台 bootstrap 脚本。
- CMake 指向这份明确初始化的工具链，Windows 使用 x64、多配置 Release 构建，Linux/macOS 使用 Ninja 与 Release。
- 显式启用测试，保留三平台矩阵；升级官方 checkout/setup-python/upload-artifact 为当前 README 指示的 v7。
- 保留测试失败；额外上传依赖构建与 CTest 日志。首次下载并编译依赖会比原先几秒失败慢，可能需要数分钟到更久。

## 使用

将本包 AstroZip/ 中的内容合并到项目根目录，确认 .github/workflows/build.yml 被替换。执行：

```powershell
git add .github/workflows/build.yml docs/CI-Vcpkg-Fix.zh-CN.md
git commit -m "Fix CI vcpkg baseline checkout and bootstrap"
git push
```

新 push 会触发新的运行；旧的失败记录不会自动变绿。到仓库 Actions 查看最新一次运行。当前连接写入仓库被 GitHub 以 403 Resource not accessible by integration 拒绝，本修复没有直接提交到远端，也没有更改你的主分支。

## 验证范围

已读取真实三平台失败日志，核实公开 baseline 文件，完成 YAML、嵌入 Python 语法、嵌入 Bash 语法和矩阵/固定版本断言。当前本地未执行 GitHub 托管的三平台构建，尚不能声称远端 CI 已通过。推送后需继续检查；若有后续依赖、编译或测试错误，应按新的第一处失败继续修复。
