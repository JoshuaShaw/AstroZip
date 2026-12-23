# AstroZip — Windows 安装与使用说明

[English installation guide](README-Windows.md)

## 下载与运行

1. 打开 [GitHub Releases](https://github.com/JoshuaShaw/AstroZip/releases)，下载名称以 **windows-x64.zip** 结尾的附件。source.zip 是源代码，不是可直接运行的程序。
2. 将整个 ZIP 解压到准备长期保留、允许写入的目录，例如 `D:\Applications\AstroZip`。不要在压缩包内直接运行。
3. 双击 **astrozip_gui.exe**。Qt 界面发布包已带齐运行库，普通使用不需要安装 Qt、编译器、Python、Conda、Windows SDK 或管理员权限。
4. 保留发布包内所有 DLL 和子目录（特别是 `platforms`），并保持两个 EXE、`astrozip_shell.dll`、脚本和 `shell_package` 文件夹的相对位置。安装右键菜单时会记录这个实际目录。

当前预览版尚未进行正式发布签名，Windows 可能提示发布者未知；请确认下载来源是本项目发布页面。下面的右键菜单集成适用于 Windows 11，目前仍采用开发安装流程。

## 压缩与解压

1. 点击 **Browse...** 选择文件或文件夹，也可以拖入一个项目。
2. 在 Operation 中选择 **Compress to .az**（压缩）或 **Decompress .az**（解压）。选择文件夹会递归处理子目录。
3. **希望保留原文件时，开始前取消勾选 Delete source after check。** 该选项默认勾选：压缩后删除原文件，解压后删除源归档；删除前进行校验。默认 **After batch** 表示整批成功后再统一删除。
4. **Threads** 和 **File jobs** 保持 **0** 即自动安排。勾选 **Preview only** 可预览而不修改文件。
5. 点击 **Start** 开始；**Cancel** 请求安全取消，需要等待清理完成，已经完成的操作不会回滚。

Quick 对已有文件／归档配对进行抽样检查，不等于逐字节完整比较；新生成的输出仍有强制完整校验。遇到目标已存在等情况，程序可能要求确认。
进度百分比按已完成文件数计算，不代表已处理字节比例或剩余时间；扫描时可能显示滚动进度条。
**Close on success** 默认勾选，成功后自动关闭；需要查看结果或点击 **Save log...** 保存日志时，请取消勾选。出错、取消和预览完成后窗口会保留。

## 清理已校验的文件配对

在原来的 **Operation** 下拉框中选择：

- **Verify & delete .az files**：删除压缩归档，保留对应的原文件／解压文件。
- **Verify & delete original files**：删除原文件／解压文件，保留对应的 .az 归档。

选择一个文件或文件夹，可以先勾选 **Preview only** 预览。清理固定使用
**Full 完整解码比对**；转换时的删除源文件复选框、Quick／Normal 不控制清理。
完成配对校验后，还需要确认删除提示。删除是永久删除，不经过回收站。

没有配对的文件、不支持的文件和链接会保留。现有的整批保护逻辑保持不变：
预检或配对校验出现错误时，整批不删除；删除前重新检查文件身份和只读状态，
身份检查或删除失败后停止继续删除。

清理遵循 **Close on success**：勾选时，成功且完整清单确认没有未处理项目才自动关闭。
取消勾选则保留窗口。存在未处理文件、报告不完整、出错、取消或仅预览时，窗口都会保留。
日志末尾 **CLEANUP RETAINED / NOT PROCESSED** 会列出
所有已发现但未处理项目的完整路径和原因，取消／拒绝时也会列出。
扫描未完成会明确标注；未访问目录中的文件无法逐个列出。

程序会在 Windows 临时目录保存完整的 UTF-8 清理日志，准确路径显示在窗口日志
开头和结尾。大目录请查看这份文件；**Save log...** 只导出窗口中保留的日志尾部。

## 安装右键菜单（可选）

不安装菜单也可以使用全部普通压缩、解压功能。当前预览版的 **Install menu** 需要 **Windows PowerShell 5.1** 和 Windows SDK 中的 **MakeAppx、SignTool**。缺少工具时可以直接使用 GUI，或安装 Windows SDK（也可通过 Visual Studio Build Tools 安装）。

1. 将程序放在最终目录，关闭其它 AstroZip 窗口。
2. 打开 GUI，点击 **Install menu**。GUI 会关闭，随后出现 PowerShell 窗口。
3. 首次安装可能请求 UAC 管理员确认：脚本在本机生成开发签名证书，并将其公有证书加入 **LocalMachine\TrustedPeople**。不会添加受信任的根 CA；拒绝授权则停止安装。
4. 等待出现 **Installed: right-click a file or folder -> AstroZip -> six actions.**，才表示安装完成。PowerShell 完成后会保留窗口，此时可以关闭。
5. 在资源管理器中右键一个文件或文件夹，展开 **AstroZip** 子菜单。如果资源管理器缓存了旧菜单，保存工作后注销并重新登录。

| 菜单项 | 行为 |
| --- | --- |
| Compress... | 打开压缩设置窗口，等待点击 Start。 |
| Decompress... | 打开解压设置窗口，等待点击 Start。 |
| Compress and start | 打开窗口并立即开始压缩。 |
| Decompress and start | 打开窗口并立即开始解压。 |
| Verify & delete .az files... | 打开删除压缩归档的清理设置，等待点击 Start。 |
| Verify & delete original files... | 打开删除原文件／恢复文件的清理设置，等待点击 Start。 |

两个删除菜单项不会自动开始。它们会选中 Full 完整校验，等待点击 Start，校验后仍需确认删除。

立即开始的两项使用默认设置，包括整批成功后删除源文件；它们跳过最初的通用删除确认，但冲突等核心确认仍可能出现。需要保留源文件或修改选项时，选择前两项。每次只选择一个文件或文件夹。

## 删除菜单、移动、更新与卸载

- **删除右键菜单：** 从原注册目录打开 GUI，点击 **Remove menu**。GUI 关闭，PowerShell 执行卸载。等待出现 **AstroZip Explorer menu removed. The app and local signing certificate are retained.** 后再关闭 PowerShell。Windows 包卸载可能需要几分钟；只有“部署操作已初始化”的横幅不代表已经完成。
- **移动或重命名目录：** 先删除菜单，再移动整个目录，然后从新位置重新安装菜单。直接移动文件不会自动更新注册路径。
- **更新程序：** 先删除菜单并关闭程序，再替换为同一个新版本的完整文件，最后重新安装菜单。需要保留旧版时将其另存到其它目录。
- **卸载程序：** 先删除菜单，再删除解压目录；从未安装菜单时直接删除目录即可。删除菜单会保留本机开发签名证书，不删除程序文件。
- 如果已经移动目录，先恢复到原位置，在那里删除菜单后再移动。

安装失败时请保留 PowerShell 的具体错误，通过 [GitHub Issues](https://github.com/JoshuaShaw/AstroZip/issues) 反馈。如果怀疑删除菜单卡住，可在另一个 PowerShell 中检查：

```powershell
Get-AppxPackage -Name AstroZip.Shell
```

没有输出表示当前用户的现代 AstroZip 菜单包已不再注册；资源管理器仍可能暂时缓存旧菜单。

## 命令行

在解压后的程序目录执行，以下命令均保留源文件：

```powershell
.\astrozip.exe "D:\AstroData" -c --keep
.\astrozip.exe "D:\AstroData" -d --keep
```

请保留随附的 LICENSE、THIRD_PARTY_NOTICES.md 和依赖许可证文件。

## 开发者编译 Qt 界面

开发者需要 MSVC x64 版 Qt SDK，不要求安装 Qt Creator。见 [Qt Windows 快速验证](docs/Qt-Windows-Quickstart.zh-CN.md)。普通用户只需完整解压发布包。
