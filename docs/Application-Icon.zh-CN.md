# AstroZip 应用图标

采用确认后的青色 Z 形双悬臂星系图标，原始 PNG 保存在 assets/astrozip.png。
转换时只缩放并封装格式，没有重绘设计。

src/gui/astrozip.ico 包含 16、20、24、32、40、48、64、128、256 像素九档。
GUI 和命令行 exe 都嵌入此图标；窗口、任务栏按当前 DPI 选择合适尺寸。
Shell 扩展读取 GUI exe 的第一组图标，不再显示 Windows 默认应用图标。
身份包的 44、50、150 像素 PNG 资源同步更新。

覆盖后关闭旧界面，运行：

```powershell
cmake -S . -B build
cmake --build build --config Release --parallel
.\build\Release\astrozip_gui.exe
```

已安装的身份包如仍显示旧图标，需要点击 Install menu 重新注册，更新包内资源。
资源管理器和已固定任务栏快捷方式可能缓存图标；可取消固定后重新固定。

资源格式与 Windows 资源编译可在开发环境检查；实际显示以 Windows 构建为准。
