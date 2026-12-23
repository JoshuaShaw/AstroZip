# Windows 图形界面 — 1.4.0-dev

采用 Windows 原生界面，不需要 Qt、.NET 或 Python 来运行。界面直接调用同目录的
astrozip.exe，复用已有编解码和校验流程。AZ 格式仍为 1.2。

## 编译、启动

在已有配置的项目目录运行：

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\Release\astrozip_gui.exe
```

Windows 默认开启 BUILD_WINDOWS_GUI。需要编译全部目标，或选择 astrozip_gui 目标；
只编译 astrozip 不会生成界面。两个 exe 必须放在一起。首次配置仍需 README 中的依赖。
VS Code 也可以 CMake Configure 后选择 Release、全部目标，再 F7。

## 操作

选择或拖入一个文件／目录，选择压缩或解压，再点 Start。目录会递归处理。
Threads 和 File jobs 为 0 时使用自动调度；也可以自行指定。

Delete source after verification 默认勾选：压缩后删除原文件，解压后删除 .az。
默认整批成功后统一删除，也可选择逐文件删除。不需要删除时取消勾选。
开始删除模式任务前会再次确认。检查默认 Quick，可选择 Normal 或 Full；这些选项
针对已有配对文件，不会取消新生成文件的强制校验。Preview only 为预演，不改文件；
Detailed performance log 开启性能统计。命令行的确认问题会弹窗，需要手动选择。

Cancel 通过事件通知核心正常取消并清理，可能需要等待当前处理步骤结束，不会强杀进程。
已经完成的操作不会回滚，包括逐个删除模式下已经删除的源文件。
运行时关闭窗口会询问取消，并等待进程退出。

进度按文件数量显示，不是按字节计算的剩余时间。初始扫描显示滚动进度条。
日志窗口保留最近约一百万个 UTF-16 字符；结束后 Save log 导出保留部分的 UTF-8 日志。

## Windows 11 一级右键菜单

改用原生 IExplorerCommand 扩展和带签名的稀疏 MSIX 身份包。
点击 Install right-click menus，会打开 Windows PowerShell 安装窗口，界面随即关闭以释放身份包占用；查看安装窗口中的成功或错误提示。
需已安装 Windows SDK 的 MakeAppx 和 SignTool，当前 VS Build Tools 的 SDK 组件应已包含。

本地开发安装创建当前用户的代码签名证书。MSIX 的机器级校验需要把公开证书加入
LocalMachine\TrustedPeople；首次会弹出 UAC，仅为这个操作请求管理员权限。
辅助脚本先核对证书指纹、主体、代码签名用途和非 CA 约束，不加入根证书库、不导出私钥。
拒绝 UAC 会停止安装。身份包仍由原来的非提权安装进程为当前用户注册。
这是开发测试流程；正式发布应使用可信发布签名，避免让用户导入开发证书。

右键菜单显示一个折叠的 AstroZip，展开固定六项：

另新增 Verify & delete .az files... 与 Verify & delete original files...，分别打开删除压缩归档、删除原文件／恢复文件的清理设置；两项都等待 Start，固定 Full 校验并要求确认删除。原四项如下：

- Compress...：打开压缩窗口，等待点击 Start。
- Decompress...：打开解压窗口，等待点击 Start。
- Compress and start：打开窗口并立即开始压缩。
- Decompress and start：打开窗口并立即开始解压。

立即开始沿用默认的 Quick 和整批成功后删除源文件，跳过界面最初的通用删除确认。
已有目标、空间不足、已有配对文件抽样删除等核心确认仍保留。不会降低新文件的强制校验。
一次支持一个文件或目录；目录递归处理。

成功安装新版菜单后移除当前程序所属的旧菜单。Remove right-click menus 取消当前用户的
身份包注册并清理本路径的旧菜单，保留本地签名证书。安装后不要移动程序目录；移动后重新安装。
Explorer 可能缓存旧菜单，如没有刷新，可注销再登录。

## 初始窗口尺寸

按 DPI 缩放计算初始客户区与外框，并适配当前显示器工作区，避免默认窗口超出屏幕。
日志区仅使用底部按钮上方的剩余空间，不再强制最小高度造成重叠。

## 测试范围

本次开发已做界面的 Windows 交叉编译、链接及 Linux 回归。新增 Windows 测试覆盖
窗口压缩解压、中文路径、保留输入、拒绝确认、取消和临时文件清理，仍需在 Windows
实际执行；窗口测试需要交互桌面。新增 shell_vectors 检查真实 DLL 的六项折叠菜单与 COM 生命周期；gui_smoke 也覆盖自动开始和底部重叠检查。
身份包打包签名、安装移除与 Explorer 一级菜单的实际显示仍需 Windows 验证。
