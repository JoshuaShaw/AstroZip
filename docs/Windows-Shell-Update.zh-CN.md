# Windows 界面与右键菜单更新

覆盖升级源码后，关闭旧界面，执行：

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\Release\astrozip_gui.exe
```

Windows 默认构建新增 astrozip_shell.dll、az_shell_vectors，并把安装脚本与身份包模板复制到 Release。
然后点击 Install menu，等待安装窗口显示成功。此步骤为当前用户创建开发签名证书，
首次通过 UAC 请求管理员权限，只把确切的公开签名证书加入 LocalMachine\TrustedPeople。
辅助脚本不加入根证书库，不导出私钥；身份包仍由原进程为当前用户注册。
无需预先安装旧菜单或执行 regsvr32。

可单独执行安装（使用 Windows PowerShell，不是 pwsh）：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build\Release\install_shell.ps1 -app_dir "$PWD\build\Release" -mode Install
```

卸载用同一命令把 Install 改为 Remove。首次安装仍需在 Windows 实际确认。
四项行为、签名说明和尺寸修正见 Windows-GUI.zh-CN.md。

参考 Microsoft 官方文档：
- https://learn.microsoft.com/windows/apps/desktop/modernize/integrate-packaged-app-with-file-explorer
- https://learn.microsoft.com/windows/apps/desktop/modernize/grant-identity-to-nonpackaged-apps
