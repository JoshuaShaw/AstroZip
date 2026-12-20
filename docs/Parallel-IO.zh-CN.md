# 1.3.5 并行校验与写入对照

## 改动

- 压缩后强制 Full 解压校验接入共享线程池。块按顺序消费、更新完整摘要；校验成功后才能设置已验证标志、发布及删除源文件。PROFILE 新增 full_verify（单文件校验墙钟时间，与 decode 累计时间重叠），进度新增 full-verify。
- 即时删除允许多个文件并发，默认通常2个（受计算线程与内存预算影响）。哪个文件先完成校验，就先发布并删除自己的源文件，不等待更早开始的慢文件。--file-jobs=1 仍可指定严格单文件处理。
- 多文件即时删除的空间估计采用保守上界：所有文件的正净增长，加上最多file-jobs个在途文件的临时占用；硬链接不计释放收益。它以预估输出上界和成功删除为前提，不是对运行期间可用空间的承诺。
- 解压新增 --writer=stream|native。默认stream。原生写入使用 Windows WriteFile/FlushFileBuffers 或 POSIX write/fsync，处理部分写入、中断和写入失败；必须同步并关闭后再完整回读校验。只有校验完成的临时文件才能发布。
- 写入接口选项当前只用于解压，压缩时显式传入会报参数错误。1.3.5读取默认stream；从1.3.6起解压默认native-sequential，可显式指定 --reader=stream 回退。AZ 1.2格式和编解码算法不变。

## 构建

更新包覆盖项目根目录，保留本机 .vscode 与 vcpkg.json。CMake Configure，选Release，F7构建ALL_BUILD。然后：

```powershell
ctest --test-dir build -C Release --output-on-failure
.\build\Release\astrozip.exe --version
```

版本为1.3.5-dev。Windows应有9项测试，包括新增parallel_io。本轮Linux回归通过；Windows原生写入及PowerShell对照脚本需本机验证。

## 写入接口对照

```powershell
New-Item -ItemType Directory -Path "E:\AstroZip-Benchmark" -Force | Out-Null
pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\benchmark_writers.ps1 `
    -archive_dir "E:\Telescope\Date\Jupiter\test\Capture" `
    -work_dir "E:\AstroZip-Benchmark"
```

脚本只在新建的独立测试目录处理副本。优先选择已有AZ；没有时复制SER/FITS并压缩生成样本。默认2文件、32计算线程、2文件并发，固定读取接口native-sequential，stream/native写入各测2轮、第二轮逆序。归档只准备一次。实际解压、同步和完整回读均计入时间，跨轮SHA256在计时外。若从原始文件生成样本，还会与初始测试副本的SHA256比较。成功后只删除本轮生成的恢复副本，保留压缩副本、所有日志和results.csv。原目录不修改。失败则保留现场。

系统缓存不会清除。复制、准备样本、第一轮操作、SHA256和SSD内部缓存都能影响后续结果。不要只根据第一轮或几份小样本推断整个目录的持续速度。sync统计包含原生接口同步和关闭，stream路径的close在原有sync计时外。

## 即时删除示例

```powershell
.\build\Release\astrozip.exe "X:\isolated_copies" -c --delete=immediate --check=quick --threads=32 --file-jobs=2 --profile
```

Quick主要影响已有配对；新压缩包和新恢复文件仍强制完整校验。immediate只删除各自成功发布的文件，之后其它文件失败不会恢复已删项；deferred仍要求整批无错误后统一复核和删除。

## 尚未改变

已有SCAN进度继续保留，未改格式预扫描实现。压缩操作仍用原来的流写入；本版不提前采用尚未实测的原生写入默认值，不移除解压回读，不加入复杂预读或修改块大小。
