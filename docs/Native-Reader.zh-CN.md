# 1.3.4 实际解压读取接口对照

新增解压选项 `--reader=stream|native|native-sequential`。在1.3.4中默认stream；从1.3.6起解压默认native-sequential。
选择影响实际解压的压缩输入、已有配对文件检查以及恢复文件完整回读。前期扫描元数据继续使用默认 stream；不修改压缩操作的读取接口，压缩时显式传 --reader 会报参数错误。

native 使用 Windows ReadFile 或 Linux/macOS pread；native-sequential 在 Windows 增加顺序缓存提示，在 Linux 使用顺序读取建议（macOS 当前等同 native）。仍使用 OS 缓存，没有无缓冲或直接 I/O。

AZ 格式、编解码、校验、临时文件发布及删除规则不变。新恢复文件仍完整回读并验证摘要。从1.3.6起，压缩/解压默认整批成功后删除源文件；使用 --keep 保留。详细 PROFILE_IO 仍分别记录分配、定位与读取；native 的定位统计指逻辑位置改变，POSIX pread 不进行单独 lseek。

## 编译与测试

覆盖项目后 CMake Configure，选 Release，F7 构建 ALL_BUILD。

```powershell
ctest --test-dir build -C Release --output-on-failure
.\build\Release\astrozip.exe --version
```

版本应为 1.3.4-dev；Windows 应有 8 项测试，包括新增 native_reader。
Linux 验证不能代替本机 Windows 原生分支与 PowerShell 脚本的执行验证。

## 一键比较

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\benchmark_readers.ps1 `
    -archive_dir "E:\Telescope\Date\Jupiter\test\Capture" `
    -work_dir "E:\AstroZip-Benchmark"
```

目录需要已有 .az。默认选2个文件，固定32计算线程、2文件并发；三个后端各运行两次，第二轮反序。压缩文件只复制一次，实际解压始终读取同一组副本。每轮完整解压和程序内回读校验计入耗时；跨轮 SHA256 检查在计时外，通过后仅删除本轮生成的恢复文件，保留压缩副本、日志和 results.csv。失败则保留现场。原目录不改动。

缓存不会清除：复制、前一轮读取和额外 SHA256 都可能影响后续结果。不要只用第一轮对比就认定接口有多少加速。Windows 冷读长等待的根因仍需实测；本版不预先承诺性能收益。

## 手动选择接口

```powershell
.\build\Release\astrozip.exe "X:\isolated_archive_copies" -d --keep --reader=native --threads=32 --file-jobs=2 --profile
```

这个例子显式使用 --keep 保留归档；请在独立副本目录使用，已有目标会进入正常配对检查流程。
