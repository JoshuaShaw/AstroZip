# 窗口完成行为与百分比

底部新增 Close on success，默认勾选。任务完全成功、退出码为 0 后自动关闭界面。
出错、取消或拒绝操作时保留窗口查看日志。取消勾选后，成功也保留窗口。
Preview only 预演始终保留结果，便于检查计划。

进度条右侧显示完成百分比，保留一位小数，按完成文件数计算，不是字节进度或剩余时间。
扫描期间总文件数未知时显示滚动状态与省略号；获知任务数后显示明确比例。
单个大文件可能长时间保持当前比例，待该文件完成才增加。
新文件校验与删除操作完成、整个任务成功后最终显示 100.0%。

切换到确定进度时移除 PBS_MARQUEE，修复成功后绿色小块仍停留在中间的问题。
窗口大小、图标、编解码和删除默认值保持现有设置。

覆盖源码后关闭旧界面，编译并运行 GUI 自动测试：

```powershell
cmake --build build --config Release --parallel
ctest --test-dir build -C Release -R "^gui_smoke$" --output-on-failure
.\build\Release\astrozip_gui.exe
```

无需重新安装右键菜单。本次更新的 Windows GUI 测试需在 Windows 实际执行。
