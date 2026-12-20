# 1.3.7 CI 平台测试与报告路径修复

检查日期：2026-12-20。基于运行 https://github.com/JoshuaShaw/AstroZip/actions/runs/50676566537 ：Linux 全部成功，macOS 的 defaults 测试失败，Windows 的 directory_compare 测试失败。两者均已进入 Test 阶段，基线配置问题已越过。

## macOS：测试使用了过时的归档快照

defaults.py 先压缩并解压，再重新压缩同名文件，但仍以第一次压缩的整个归档字节作为第二次操作的基准。归档包含文件元数据；macOS 的新文件出生时间可变化，而当前 POSIX 恢复逻辑不恢复该字段，所以两次独立压缩不能无条件要求容器字节相同。这不能由文件内容相同推导出来。

修复只调整测试：记录刚生成的当前归档，断言用户拒绝删除后源文件及当前归档均未被改动。Full 检查失败后也明确断言原归档不变。为避免仅依赖 macOS 出生时间，测试主动改变源文件 mtime 一秒而不改变其内容，要求两次归档确有元数据差异。这使错误假设在所有平台都可复现，并没有删除断言或降低校验等级。

本次不修改压缩核心、不修改 POSIX 文件出生时间恢复能力、也不改变 AZ 格式。

## Windows：报告路径保护遗漏长短名称别名

Windows runner 的临时目录使用 RUNNER~1 形式。原脚本使用字符串前缀检查报告是否位于输入目录；长名称和 8.3 短名称混用时，相同位置可能被当成不同路径。测试已经发现实际报告写入原始目录但仍返回 PASS，因此这是脚本路径保护问题，不是应当忽略的测试。

修复在 Windows 上用 GetLongPathNameW 统一现存目录的路径拼写。输入根目录和待创建报告的现存父目录使用同一个解析方式，再做已有的目录嵌套、同目录及报告位置判断；无法解析则返回错误，而非跳过保护。新报告文件本身尚不存在，所以不能直接对它调用该 API。保持 Unicode、SHA256 全文件比较、原有重解析点拒绝和退出码定义。

回归测试增加：原始/恢复目录内报告均拒绝且不创建文件、相同目录拒绝、嵌套目录拒绝；Windows 还通过独立系统 API 取得长短名称，检查两种别名方向及同目录别名。若文件系统没有独立 8.3 名称，返回的拼写可能相同，测试仍执行对应检查。

本次不是对任意文件系统别名或比较期间并发修改的全面安全审计。不要在比较过程中修改输入目录。

## 验证与使用

已完成：

- 修复后的 defaults.py 对现有 1.3.7 Linux 可执行文件运行通过。
- 反向对照：保留旧快照写法、使用相同元数据变化样本，在 Linux 上重现失败。
- 在官方 PowerShell 7.7.1 Linux 版本上完成 directory_compare 全套现有和新增的跨平台检查。
- PowerShell Parser 语法检查以及原生 API 声明的 C# 编译通过。
- Python 语法检查通过。

尚待下一轮 CI：真实 macOS defaults、Windows 原生长短路径 API 与完整测试。上述 Linux 结果不是 Windows/macOS 结果。

将包内 AstroZip/ 的文件合并到项目根目录。只改 tests/、tools/ 和本文，不改 src/、CMakeLists.txt、vcpkg.json 或工作流；不含 GUI。无需重新编译，已有构建可直接运行：

```powershell
ctest --test-dir build -C Release --output-on-failure

git add tests/defaults.py tests/test_compare_directories.py tools/compare_directories.ps1 docs/CI-Platform-Fix.zh-CN.md
git commit -m "Fix platform-specific archive snapshot and report path guards"
git push
```

新 push 会触发三平台测试；旧运行记录不会自行变绿。仓库连接先前写入返回 403，本包未直接提交远端。
