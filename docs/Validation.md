# 开发预览验证记录

## 已实际执行

Linux x86-64、GCC 14.2、C++20。链接本机 libzstd、CFITSIO 4.6.2、Expat。因没有独立 BLAKE3 开发包，本轮使用系统 LLVM 19 的 BLAKE3 C 接口作为测试适配，已核对 abc 向量。正式 CMake 构建使用独立 blake3.h。测试工作目录与用户观测目录隔离。

| 测试 | 结果 |
|---|---|
| tests/vectors.cpp | CRC32C、BLAKE3、Bitshuffle 向量、大小端 Rice、采样边界通过 |
| tests/test.py | 24 次 CLI 调用，覆盖五种合成格式、已压缩 AVI 的 STORE、三个校验级别、改名、清理、冲突、损坏、只读保护、中文和法文路径等 |
| tests/edge.py | 修改验证标志并重算尾 CRC 会触发 Full 和摘要错误。只改未取样字节时 Quick 可以通过，Normal 和默认清理会阻止误删。POSIX 锁及取消确认测试通过 |
| tests/large.py | 4,328,521,906 字节合成稀疏 SER，往返 SHA-256 一致。归档很小，测试原件跨 4 GiB 边界，未验证压缩后本身超过 4 GiB 的归档 |
| tests/benchmark.py | 见 synthetic.csv。三份合成数据随机数种子 13980，分别为低动态范围 8 位 SER、12 位左移与 16 位容器 FITS。均逐字节还原。ZIP 逐文件独立生成 |

合计原件 5,253,554 B，ZIP Deflate 6 为 2,713,172 B，Deflate 9 为 2,661,949 B，AZ 为 2,502,905 B。相对两组 ZIP 分别减少约 7.75% 和 5.97%。三份输入不代表真实星空、噪声、曝光和各相机。未安装 RAR，未验证超过 RAR 的目标。样本很小，不用作吞吐基准。

## 发布前仍须完成

- 本机没有 Windows、macOS 或 CMake 编译环境。Windows PowerShell 构建脚本和三平台 CI 工作流尚未实际运行。独立 BLAKE3 与 vcpkg 静态链接、Windows 文件锁和只读恢复、macOS 权限与可用内存估算均待验证。
- 当前只做常用结构预检，未覆盖五类格式的全部合法变体。XISF 以单文件 attachment 为主，外部引用拒绝。混合压缩 FITS/TIFF/AVI 等可整文件 STORE。AVI、TIFF 按文件块压缩，不承诺逐帧寻址。要求使用可信样本。未知或损坏的历史 .az 暂按严格预检失败处理。
- 并行度依据在途任务与队列变化调节，1.3.5 的 immediate 支持文件与块并行，完成项先发布并逐项删除。线程和内存是工作预算，不限制进程总占用。索引当前单独驻留内存，上限 256 MiB。吞吐调度、SIMD、快速并行采样和断电注入仍需优化或测试。
- 仅显示保守空间估计，未给出按相机试压的预期空间；即时删除对稀疏文件等可能高估可释放量。日志在预检成功后创建，尚不含完整预检明细。部分统计和错误分类需完善。
- 回读前尽量刷新文件并在 Linux 提示内核丢弃缓存，无法保证跨平台均绕过全部设备缓存。POSIX 文件锁是建议性的，路径身份复核不能消除最后瞬间的外部替换。未做并发写入、磁盘耗尽、异常断电及所有 NAS 场景的完整验证。暂勿用于删除唯一数据。
- 软件许可证与正式文件格式发布尚未确定。不得把开发版当成长期唯一解码保障。

## 1.3.5 补充验证

Linux 回归通过：原有 vectors、integration（24次CLI）、integrity_edges、predictive、concurrency、io_probe、native_reader；新增 parallel_io 验证并发即时/延迟删除、stream/native写入、完整回读和损坏保留。vectors 增加非 FIFO 就绪任务选择及原生写入错误/取消退出码传播；POSIX取消测试增加实际原生写入解压中断，确认归档保留和临时文件清理。此前 Windows 1.3.4 已由用户验证，当前1.3.5新增Windows写入分支和PS对照脚本仍需本机测试。

## 1.3.6 默认值验证

新增defaults.py直接按新默认运行（不经过历史测试参数适配）：压缩删除原文件、解压删除归档、默认deferred在整批失败时保留归档、Quick存量检查、native-sequential解压、--keep覆盖、--keep与--delete冲突拒绝、verify不删除。原有测试和对照脚本显式保留生成的样本，历史Normal行为通过显式参数继续验证。新增Windows分支验证仍由本机CTest完成。

## 1.3.7 任务供给验证

CRC参考与指令分支在不同地址对齐、短尾和长缓冲区上结果一致，含标准CRC32C向量。新hardware_feed测试验证portable/auto编码归档字节一致、还原一致、实际按扫描结果选择4个文件任务、显式并发覆盖及线程池/进程CPU统计。vectors另验证字节加权混合任务选择、尾部块额度回收和内存约束。原有完整性、默认删除、损坏保留、原生写入、中断保护等Linux回归通过。Windows与macOS的新增平台分支需本机验证。
