# 1.3.3 I/O 读取对照

新增 az_io_probe.exe，不修改 AstroZip 的 Reader 和解压算法。CMake Configure 后选 Release，F7 构建 ALL_BUILD；ctest --test-dir build -C Release --output-on-failure 应增加 io_probe 测试。

## 一次完成对照

```powershell
New-Item -ItemType Directory -Path "E:\AstroZip-Benchmark" -Force | Out-Null
pwsh -NoProfile -ExecutionPolicy Bypass `
    -File .\tools\diagnose_io.ps1 `
    -archive_dir "E:\Telescope\Date\Jupiter\test\Capture" `
    -work_dir "E:\AstroZip-Benchmark"
```

选取两个已有 .az，各复制一次到新的独立目录，先只读测速，再对同一组副本正常解压。原目录不改动，不删除任何输入；生成的压缩副本、解压副本及 read_only.log/decompression.log 都保留。输入目录必须有 .az；没有则选择其它保留压缩样本的目录。停止其它磁盘读写后再测试。

## 只读工具

```powershell
.\build\Release\az_io_probe.exe "E:\Telescope\Date\Jupiter\test\Capture" 2 2
```

参数依次为文件或 .az 目录、最多文件数（1~8，默认2）、轮数（1~4，默认2）。支持直接传入任意普通文件；非 AZ 文件的两个读取布局相同，只有后端对照有意义。工具本身不写数据，读取可能引起系统访问时间等自动更新。

- ifstream：C++ 文件流，与现有 Reader 使用相同类型的底层接口。
- native：Windows 使用 CreateFileW/ReadFile；Linux/macOS 使用 open/pread。
- native_sequential：Windows 增加 FILE_FLAG_SEQUENTIAL_SCAN；Linux 使用 POSIX_FADV_SEQUENTIAL，macOS 当前与 native 相同。
- sequential_4MiB：完整文件按 4 MiB 顺序读取。
- archive_ranges：从小型 AZ 索引生成连续范围，按头部、每块44字节块头和压缩负载、索引、文件尾依次读取。生成计划只读元数据，不预读所有压缩负载。

每次覆盖整个文件，以完整 BLAKE3 比较不同后端和布局读到的内容。此处摘要一致仅验证读取对照，不代替解压后摘要检查。缓冲区提前分配并复用，打开文件和生成读取计划不计入测速。io_s 包含读取调用和必要的流定位，hash_s 单独统计。wall_s/speed 包含摘要扫描；不要当作裸设备带宽。max_io_s/max_offset_bytes/max_size_bytes 给出最慢请求。

第二轮把六种组合的顺序反转。没有清除 OS 缓存，不使用无缓冲 I/O；复制样本、第一轮读取和摘要扫描都会影响后续缓存。顺序提示不是保证，不应把结果直接等同于硬件冷读性能。只读对照一次处理一个文件，实际解压按2文件并发并包含写入和校验，这个区别本身就是需要观察的因素。

目前在 Linux 验证完整读取摘要一致、源文件内容和修改时间不变、Unicode路径、索引损坏拒绝和参数边界；Windows 原生分支需要本机编译与 io_probe 测试确认。
