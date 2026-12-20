# 1.3.7 任务供给与硬件指令

本版针对当前自动模式任务供给不足和串行校验热点。

## 自动文件并发

扫描后按未完成配对的原始/恢复文件大小计算字节加权中位数。以4MiB块估算每文件任务数，结合计算线程与内存预算选择初始文件并发，最多16个，不超过实际文件数。足够文件和预算下：32计算线程、约32MiB FITS通常选择4；大型SER通常2；小文件允许更多。大量小TIFF不会仅凭数量压过占绝大多数字节的SER。

--file-jobs=4/6等显式参数仍优先。--threads仍为计算线程，未增加后台忙等线程或降低校验标准。文件并发按扫描结果选择一次，不声称根据运行中的CPU百分比持续寻优。

## 块窗口

过去解压窗口始终按配置file-jobs分割，最后只剩一个文件时仍被限制。现在根据实际active_files回收额度，并允许两波在途块：一波计算，另一波补给，减少因头部、小尾块或顺序输出造成的供给间隙。上限结合working budget及归档声明最大块尺寸。编码和验证使用同一共享线程池，没有额外创建一组编解码线程。内存参数仍是工作预算，不是进程RSS硬限制（索引、库和系统缓存另有开销）。

## CRC32C

原代码逐字节查表。现在对支持SSE4.2的x86/x64运行时选择CRC32C指令，处理未对齐地址和尾字节；其它平台回退旧查表实现。校验值、格式和数据内容不变。--crc=portable可对照，--crc=auto为默认。不是加快其它加密摘要，也没有更换BLAKE3库或跳过任何校验。

本机单线程内存微测：对16MiB缓存数据累计扫描320MiB，portable约407MiB/s，hardware约8798MiB/s；只代表CRC计算，不是SSD带宽，也不是整程序加速比。完整流程的合成样本结果见hardware-feed-local-benchmark.csv。输入为8份约32MiB、16位低动态范围噪声FITS（总约256MiB），GCC14.2/O2、Linux、LLVM测试用BLAKE3适配，32计算线程，保留原件，每轮反序，包含完整压缩校验。样本短、缓存开启，不代表Windows实拍、持续写盘或大目录性能。

## 编译

覆盖升级包，保留本机.vscode与vcpkg.json。CMake Configure，Release，F7构建ALL_BUILD：

```powershell
ctest --test-dir build -C Release --output-on-failure
.\build\Release\astrozip.exe --version
```

应显示1.3.7-dev，Windows应有11项测试。新Windows指令分支与PS脚本需本机验证。

## 用户样本对照

```powershell
New-Item -ItemType Directory -Path "D:\AstroZip-Benchmark" -Force | Out-Null
pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\benchmark_hardware.ps1 `
    -archive_dir "D:\Telescope\Data\2026-12-16" `
    -work_dir "D:\AstroZip-Benchmark"
```

只处理新建目录中的副本，原目录不修改。默认取16个SER/FITS；原目录只有AZ时，先在fixtures中恢复测试副本。固定32计算线程，比较自动并发、2/4/6文件并发，以及4文件并发的portable CRC。各两轮、反序执行。所有压缩仍完成Full校验；计时外比较归档完整SHA256，成功后仅删除本轮生成的AZ，保留raw副本、日志和results.csv；失败保留现场。这里没有基于小样本假定缓存已清空。工作目录需要足够空间保留样本。

PROFILE_CRC显示实际后端。POOL显示瞬时active/总workers与queued；PROFILE_POOL汇总队列峰值、完成任务、任务服务时间，服务时间含任务运行期间的OS等待，不能当CPU时间。PROFILE_CPU基于Windows GetProcessTimes或POSIX getrusage，mean_cores=进程CPU秒/墙钟秒，例如25.6表示平均相当于25.6个核的CPU时间，不是百分数；扫描、收尾和交互等待都包含在墙钟区间。最后仍以总耗时及正确还原验证本机收益。
