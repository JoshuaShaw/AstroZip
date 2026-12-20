# AstroZip 1.3 开发版

## 已实现需求

- 容量、内存、空间需求、输入输出和速度使用二进制 K/M/G/T 等单位，按两位有效数字舍入。零显示为 0 B。单位每级 1024，超过 99 的数值可能以末尾零表示舍入结果，例如 120 M。不是固定两位小数。
- 卷信息显示目录路径，不再输出难以辨识的长整数卷编号。
- 自有 C++ 类/结构体各自独立文件，文件名使用 snake_case。无类型定义的工具函数文件可以包含多个相关函数。
- 四空格缩进，变量/函数/方法使用 snake_case，左大括号放行尾。
- 函数/方法及全局部分用两个空行分隔，逻辑段之间保留一个空行。
- 命名常量使用 UPPER_SNAKE_CASE，全局变量使用 g_ 前缀，均有说明注释。
- 每个自有命名函数/方法都有说明注释。构造/析构、语言入口、第三方接口和系统字段遵循语言或外部 API 的必需名称。只读引用及参数仍用 snake_case。
- PowerShell 构建脚本改名 build_windows.ps1，Linux 测试脚本改名 test_build.sh。CMakeLists.txt、vcpkg.json 和格式工具配置等保留工具要求的标准文件名。
- 新增独立文件并发、解压块级并行、定期进度、分阶段计时和本机对照脚本。
- 非 ASCII 警告只统计实际支持的文件，合并为一条提示，未知扩展不再逐个触发该提示。

## 并发控制

--threads=N 控制共享编解码线程池。
--file-jobs=N 独立控制最多同时转换的文件数，范围 1 至 64，受内存预算约束。
默认文件并发为 2，只有一个计算线程或使用立即删除时默认为 1。立即删除的空间模型仅支持 --file-jobs=1，冲突参数会在预检前拒绝。

解压使用有界块队列，在共享线程池中并行解码，并在每个文件内按原顺序写出、更新摘要。单文件缓冲槽约为 max(1, threads/file_jobs)，没有把所有解压数据放入内存。不同文件仍有独立的读写流。本版没有声称并发写入一定更快，需要本机对照决定。

示例：

~~~powershell
.\build\Release\astrozip.exe "E:\AstroZipTest" -d --threads=8 --file-jobs=2 --profile
~~~

## 进度和计时

--progress=5 默认约每五秒输出活跃文件的阶段、读取量、写入量和已处理块数。--progress=0 关闭定期输出。扫描阶段也定期报告已检查任务。PROGRESS 的阶段是并行操作的瞬时提示，可能在 codec、write、read/check 之间切换；不是精确的阶段占比。readback 为写完后的完整回读，ready 为等待发布。

--profile 在每个成功文件之后输出：
- read，读取、定位及读取缓冲分配的累计调用耗时；不包含独立完整回读阶段。
- encode/decode，各工作任务的累计调用耗时。
- write，输出流写入调用耗时。
- sync，关闭输出后请求同步落盘的耗时，不包含发布时目录元数据同步。
- readback，完整回读和摘要验证的总耗时。
- check，解压流程中独立的压缩块 CRC/摘要及原始摘要更新耗时。解码函数内部原始 CRC 仍包含在 decode 中。

这些是调用计时，不是操作系统 CPU 时间。并行任务耗时会重叠，不能相加当作总耗时。进程总 seconds 才是墙钟时间。缓存命中和缓冲写入不能当作 SSD 的物理吞吐量。没有禁用 Windows 缓存或强制冷缓存。

## 本机并发对照

等待现有任务结束。工作目录必须已经存在且在输入目录之外。脚本优先选择最多四个 .az；若没有归档，会复制最多四个 SER/FITS 原件，在工作目录生成测试归档。原输入只读。准备归档和复制的时间不计入解压计时。

~~~powershell
.\tools\benchmark_file_jobs.ps1 -archive_dir "E:\Telescope\Date\Jupiter" -work_dir "E:\" -threads 8 -sample_files 4 -repeat_count 2
~~~

两轮依次使用 1/2/4 和 4/2/1 文件并发。生成独立的 astrozip_benchmark_UUID 目录，保存每次 PROFILE 日志和 results.csv。每次完成后用 SHA256 比较各组恢复结果，再移除该次生成的测试副本以回收空间；如从原件生成了测试归档，fixtures 中的归档会保留。出现错误则保留失败现场。不会删除输入目录中的任何文件。

测试需要足够空间容纳样本的归档副本和解压数据，且不能与正在运行的压缩/解压争用磁盘。两轮顺序对照只能减轻顺序偏差，不构成严格冷缓存基准。

## 兼容性和验证

软件版本为 1.3.0-dev，归档格式仍为 AZ 1.2，编解码语义没有升级。继续识别 1.0、1.1、1.2 归档。新生成归档强制完整校验，新解压文件强制同步后回读。Quick/Normal/Full 和立即/延迟删除策略没有降低。

已在 Linux x86-64、GCC、系统 LLVM BLAKE3 测试适配中运行：
- 单元向量及容量格式测试。
- 原有 24 次 CLI 集成测试。
- 预测编码和损坏输入、配对、删除保护测试。
- POSIX SIGINT 中断测试，确认原件不变且临时文件清理。
- 固定 4 个计算线程，1/2/4 文件并发的多块还原、SHA256、延迟删除及临时文件检查。
- PowerShell 目录比较与并发测试脚本。
- 真实 FITS 和 SER 样本，用 1.2 归档由新版恢复，以及新版归档恢复后独立 SHA256 比较。
- 1.1 生成归档由新版恢复并比较 SHA256。
- 源码文件名、每文件类数量、函数注释和无 Tab 的静态审核。

本版尚未在 Windows 或 macOS 重新编译运行，也未在用户整批 45 GB 木星目录上测试。不能从虚拟机结果承诺本机提速比例。用 Windows Release 构建和本机 benchmark 结果决定最优并发。

## 升级

覆盖升级包里的 src、tests、tools、CMakeLists.txt、build_windows.ps1、test_build.sh 和格式配置，保留本机 .vscode、vcpkg.json 的既有配置。旧 build-windows.ps1 和 test-build.sh 已不再使用，可以在备份后移除。

执行 CMake: Configure，再选择 Release 构建。运行 ctest --test-dir build -C Release --output-on-failure。Windows 通常有五个 C++/Python 测试，能找到 pwsh 时再增加 directory_compare，共六个。POSIX 另有 cancellation 测试。旧数据不需要重新压缩。

docs 中 Review02、RANS-1.1、Predictive-1.2 和旧验证记录属于历史资料；本文件描述 1.3 行为。
