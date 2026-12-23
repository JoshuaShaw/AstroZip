# Explorer 右键清理入口

AstroZip 子菜单由原四项扩展为六项，末尾新增：

- Verify & delete .az files...：打开窗口，选择删除压缩归档。
- Verify & delete original files...：打开窗口，选择删除原文件／解压恢复文件。

两个新入口只填入选中的文件／目录并选择对应操作，不启动任务。
用户点击 Start 后执行 Full 配对验证，确认删除后才执行清理。
压缩和解压原来的两个自动开始项保持原来的行为。

GUI 新增启动参数 --clean=compressed PATH、--clean=original PATH。
两者均禁止与 --start 组合。枚举器、命令工厂、标题和参数构造同步更新为六项。
原四个菜单项的 canonical ID 保持不变。

构建后运行 CTest，再从 GUI 重新安装菜单。如果 Windows 缓存旧菜单，保存工作后
注销并重新登录。若构建时 DLL 被占用，先用旧 GUI 的 Remove menu 卸载菜单并等待完成，
再重试构建。完成后用新 GUI 的 Install menu 恢复注册。

验证：便携 gui_vectors 实际通过，覆盖六项参数映射、Unicode 路径、两种清理禁止自动开始。
Windows GUI、COM DLL 和测试源码交叉编译检查通过；真实 Windows 的 shell_vectors 和
gui_smoke 需在本机执行，后者新增两种清理启动后等待 Start、输入路径和文件保留检查。
