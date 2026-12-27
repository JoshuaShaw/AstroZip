# AstroZip Codec SDK 第一版

同一份 C++20 压缩引擎，向外提供 C 接口，不启动命令行进程，不依赖 Qt。
可源码集成，也可链接独立的 DLL／so／dylib。SDK 1.0.0 / ABI 1 与软件版本、AZ 格式
版本分别管理；本次不改变 AZ 1.2，不更新已发布的 preview.4 标签。

## 提供的接口

- `astrozip_compress_file`：显式输入、输出路径，生成 `.az`。
- `astrozip_decompress_file`：恢复原文件字节到显式路径。
- `astrozip_verify_file`：完整解码校验，可选与原文件逐字节比较。
- `astrozip_get_archive_info`：查询原始大小、归档大小、格式版本与文件类型。
- `astrozip_options_init`：初始化线程、内存调度预算及版本字段。
- `astrozip_sdk_abi_version`、`astrozip_sdk_version`：查询 ABI 和版本。

所有路径和错误信息为 UTF-8，错误缓冲区归调用方所有，不跨边界传 C++ 对象或异常。
输入始终保留，已有目标一律拒绝覆盖；SDK 没有继承桌面应用默认删除源文件的行为。
写入唯一临时文件，完成验证后无覆盖发布。极少数发布后的文件系统同步／身份检查失败
可能返回错误但目标已经存在；不要盲目删除或覆盖重试。

压缩复用现有强制 Full 验证，并额外与源文件完整比较。解压后同步、关闭、回读验证。
`get_archive_info` 只是结构信息，记录的 Full 标志不是当前完整性的证明，不可据此删除文件。
第一版不提供随机读取、流式回调、内存图像编码或中途取消接口。宿主应在后台线程调用，
不要强行终止线程或卸载正在使用的库。库不接管宿主的 SIGINT 处理。

现有核心还有共享状态，因此同一 SDK 实例的外部并发调用会串行执行；单次任务内部仍多线程。
自动线程最多 8 个，显式可设 1..64；256 MiB 默认值是调度预算，不是进程内存硬上限。
调用期间输入文件和目录必须保持稳定。SDK 不是文件系统沙箱。

## 开发者接入

源代码方式使用完整仓库，加入：

```cmake
set(ASTROZIP_BUILD_APPS OFF CACHE BOOL "" FORCE)
set(ASTROZIP_SDK_EXAMPLES OFF CACHE BOOL "" FORCE)
add_subdirectory(external/AstroZip)
target_link_libraries(their_app PRIVATE AstroZip::Codec)
```

父工程需要 C/C++20 工具链及 BLAKE3、zstd、CFITSIO、zlib、Expat 和 Threads。
嵌套源码不会自动替换父工程的 vcpkg manifest，需要父工程提供这些依赖。
不是把一个 `.c` 文件直接包含进去；公开头文件是 `sdk/include/astrozip.h`。

预编译共享库方式可以只使用 C 编译器：

```cmake
find_package(AstroZipCodec 1 CONFIG REQUIRED)
target_link_libraries(their_app PRIVATE AstroZip::Codec)
```

通过 `CMAKE_PREFIX_PATH` 指向解压后的 SDK。Windows 将 DLL 放在宿主 exe 旁，
Linux/Mac 配置库搜索路径并随自己的程序分发；架构、系统运行库仍需匹配。
完整 C 与 Python 示例及静态链接限制见 [英文接入文档](../sdk/README.md)。

## 本地验证与 SDK 打包

覆盖更新后，关闭 GUI，执行：

```powershell
cmake --build build-qt --config Release --parallel
ctest --test-dir build-qt -C Release --output-on-failure
```

新增 `sdk_api` 和 `sdk_consumer`：前者覆盖 C ABI、Unicode、保留输入、拒绝覆盖、
损坏归档、整数／浮点 FITS、并发调用和 CLI 双向互通；后者先安装 SDK，再用独立纯 C
工程 `find_package` 编译运行。默认仍构建现有 CLI/GUI；嵌入或 SDK-only 可关闭应用构建。

单独安装 SDK（不影响普通应用安装内容）：

```powershell
cmake --install build-qt --config Release --prefix sdk-install --component AstroZipSDK
```

本地打包（Python 3.12，当前构建已使用 x64-windows-static）：

```powershell
python .\tools\package_sdk.py --build .\build-qt --triplet x64-windows-static
```

输出位于所选构建目录的 `sdk_packages`。脚本收集实际依赖许可证，附上头文件、共享库、
CMake 配置、示例和说明，再检查实际归档解压移动后的 C ABI 压缩／解压往返。
SDK 不附带 Qt，也不需要用户安装 Qt。

## 提交到 GitHub 后

```powershell
git add -- CMakeLists.txt sdk src/common_types.hpp src/core_includes.hpp `
    tests/sdk_api.py tests/sdk_consumer.py tools/package_sdk.py `
    tools/package_windows.ps1 .github/workflows/build.yml README.md README.zh-CN.md docs/SDK.zh-CN.md
git commit -m "Add embeddable C SDK and standalone developer packages"
git push origin main
```

CI 三平台构建成功后，Artifacts 中新增独立的：

- AstroZip-SDK-x64-windows-static
- AstroZip-SDK-x64-linux
- AstroZip-SDK-arm64-osx

各内含版本化 SDK 压缩包与 SHA256SUMS。SDK 不使用 `*-download` 的附件命名，避免
误混入原先只接受四个程序／源码归档的预发布流程。先验证这些开发者产物，再单独发布
SDK 资产；此更新不会自动公开新版本，也不覆盖 preview.4。
