# Qt 菜单按钮和待机提示更新

- Linux/macOS 不创建 Install menu 和 Remove menu 按钮。
- Windows 使用系统 AppModel API 读取当前用户的 AstroZip.Shell 包注册状态，不启动
  PowerShell 来检测，不修改注册信息，也不根据 DLL、证书或脚本文件是否存在猜测状态。
- 已注册：Install menu 灰色，Remove menu 可用；未注册：相反。
- 窗口打开时检测，空闲时每 3 秒刷新；点击菜单按钮前也重新检查。转换过程中两者禁用。
- 若检测失败，不把它当作“未安装”：两个按钮保留手动操作，鼠标提示显示 Windows 错误码。
- 当前检测身份与 packaging/windows/AppxManifest.xml 中的开发包名称和发布者对应。
  将来更换正式包身份时，需要同步更新 windows_menu_status.hpp。
- 检测的是用户包注册，不是 Explorer 的菜单缓存。卸载后仍看见旧菜单时，可能仍需
  等待缓存刷新或注销后重新登录。

Close on success 只控制转换/校验删除成功后的关闭。它不控制安装/移除菜单。
菜单按钮仍会主动关闭 GUI，让 Windows 释放包身份后执行安装/移除，避免阻碍部署。

删除固定的“Ready. Choose a file or folder.”待机提示。待机时隐藏该状态行，运行中
以及完成、取消、失败时显示实际状态。换路径或修改选项会清除旧的结果提示。

本包保留先前的选择器侧栏隐藏改动。覆盖仓库根目录，关闭旧 GUI，然后执行：

```powershell
cmake --build build-qt --config Release --parallel
ctest --test-dir build-qt -C Release -R "^qt_smoke$" --output-on-failure
.\build-qt\Release\astrozip_gui.exe
```

已验证 Linux GUI 冒烟测试、Windows 分支交叉编译；Windows 实际注册状态和按钮表现
仍需要在本机确认。本次不会自动安装、删除或更新任何右键菜单。
