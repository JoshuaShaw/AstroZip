# AstroZip 1.3.2 读取诊断

本版本扩展现有 --profile，不改变 AZ 格式、压缩算法、Full/Normal/Quick 的定义或删除策略。

## 编译与检查

更新包解压覆盖项目根目录，保留本机 .vscode 设置与 vcpkg.json。重新 CMake Configure，选择 Release 并按 F7 编译。

```powershell
ctest --test-dir build -C Release --output-on-failure
.\build\Release\astrozip.exe --version
```

应显示 1.3.2-dev。Linux 回归验证不代替本机 MSVC 和 PowerShell 测试。

## 运行

等待目录一致性比较和其它磁盘测速结束，再运行：

```powershell
New-Item -ItemType Directory -Path "E:\AstroZip-Benchmark" -Force | Out-Null
pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\benchmark_file_jobs.ps1 `
    -archive_dir "E:\Telescope\Date\Jupiter\test\Capture" `
    -work_dir "E:\AstroZip-Benchmark" `
    -threads 32 -sample_files 4 -repeat_count 1 -file_jobs_to_test 2
```

仅在程序创建的独立目录处理副本，不修改输入目录。优先选择已有 .az；不存在时复制 SER/FITS 并生成压缩样本。每轮结束对恢复结果做 SHA256 比较，保留日志和 results.csv，删除已完成的测试目录。样本压缩生成的 fixtures 会保留。生成/复制样本会使缓存变热，不能将这个结果解释为冷缓存硬盘速度。

## 输出解释

PROFILE 保留原有累计计时。新增：

- PROFILE_IO：source=input 是输入，source=readback 是恢复文件回读。kind 分为 metadata（默认/其它读取）、sample（抽样）、index（完整索引）、blocks（压缩块头和负载）、hash_pass（完整摘要扫描）。
- calls/bytes：读取请求次数和总量；seeks：请求发生非连续位置跳转的次数。它不等于硬件寻道次数。
- alloc_s：缓冲区分配及初始化；seek_s：C++ 流定位调用；io_s：C++ 流读取调用。它包括运行库缓冲、操作系统缓存和底层等待，并非独立测得的物理设备服务时间。
- max_io_s：该类别最慢的一次读取调用；max_offset_bytes/max_size_bytes：对应偏移和请求长度。只有这两个定位字段特意输出精确整数字节，以便重现。
- PROFILE_WAIT：queue_sum_s 是解码任务提交到开始运行的累计延迟；consumer_wait_s 是文件控制线程在获取解码结果时的累计等待；consumer_calls 是结果获取次数。两项有重叠，不能相加。

同一文件的解码任务会并行，不同文件也会并行；所有累计计时均不能直接相加当作墙钟耗时。readback 段还包含摘要计算，所以 PROFILE 的 readback 与 PROFILE_IO 的读取调用时间不会相等。

详细计数由 --profile 开启。这里没有加入预读、改变块大小、跳过校验或修改读取实现，避免诊断与优化混在一起。Windows 读取慢的真正原因仍需要本机日志验证。
