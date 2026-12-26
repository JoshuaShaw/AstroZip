# GUI 多语言（13 种）

## 使用

窗口顶部不再显示文件／帮助／语言菜单栏。底部左侧是紧凑的开始、取消按钮，
右侧是语言下拉框和关于按钮。关于保留 AstroZip 的版本与许可证说明，
不再提供单独的 About Qt 入口。平台退出快捷键仍沿用安全关闭流程。

重新编译后，在窗口底部的 **Language / 语言** 下拉框选择“跟随系统”或固定语言：

Deutsch、English、Español、Français、Italiano、Nederlands、Polski、Português、
Русский、简体中文、繁體中文、日本語、한국어。

名称保留各语言原生写法。拉丁字母语言按显示名称排列，其余语言集中在后；
“跟随系统”固定在第一项。

“跟随系统”按系统首选界面语言顺序匹配。简体与繁体分别识别；地区变体使用对应
语言译文（例如加拿大法语使用法语、葡萄牙葡语使用巴西葡语），无匹配时回退英文。

立即更新界面，不重建窗口，不清空路径或复选框，也不改变下拉框所对应的操作。
选择自动记忆，下次启动继续使用。任务运行时禁用语言下拉框，完成后可切换。
关闭、成功后自动退出、预览和取消的条件保持原有行为。

本轮翻译主窗口、操作选项、应用提示框、状态、GUI 生成的摘要和常用 Qt
对话框按钮。引擎输出的原始日志、引擎确认问题、系统错误详情、Windows 安装脚本和
Explorer 右键菜单保留英文。引擎确认问题外加本地化说明，原始内容不改写。
Qt 自带的部分详细提示可能仍是英文；没有把 Qt 全部翻译包引入依赖。
旧的原生 Windows GUI 不在此次多语言范围内，默认 Qt GUI 三平台共用此实现。

## 文字集中位置

- `src/qt/i18n/en.json`：英文基准文字。
- `src/qt/i18n/zh_CN.json`、`zh_TW.json`：简体、繁体中文。
- `src/qt/i18n/fr.json`、`de.json`、`es.json`、`ru.json`、`ja.json`、`pt_BR.json`、
  `it.json`、`ko.json`、`pl.json`、`nl.json`：其余十种语言。
- `src/qt/i18n/languages.json`：语言注册表，控制支持范围、英文显示名称、显示顺序与原生名称。
- `src/qt/language.hpp`、`language.cpp`：语言选择、Qt 对话框翻译、英文回退与设置记忆。
- `src/qt/translations.qrc`：将语言资源嵌入程序，同时用于 GUI 与 Qt 测试。

应用文字使用稳定 ID，例如 `clean_archives`、`close_success`。
GUI 代码引用 ID，不再分散保存完整英文句子。品牌名、版本、文件名、内部对象名、
CLI 参数和进度解析协议不是翻译项。译文中的 `%1`、`%2` 等参数标记必须保留。
Qt 对话框的 `qt` 字典按 Qt context 和 source text 匹配，找不到时保留 Qt 原文。

JSON 是 UTF-8，可直接编辑，不需要 Qt Linguist 或额外安装 LinguistTools。
资源嵌入可执行文件，因此改译文后仍需重新编译；普通用户不需要额外下载语言文件。

后续新增语言：复制 en.json，修改 language/name 和 strings，保持全部 ID 和参数；
在 languages.json 注册，再把新 JSON 加入 translations.qrc。系统语言按 Qt Locale
匹配注册表，不必修改 C++ 语言列表。随后运行目录与界面测试。

## Windows 本地验证

关闭正在运行的 GUI，在仓库根目录执行：

```powershell
cmake --build build-qt --config Release --parallel
ctest --test-dir build-qt -C Release --output-on-failure
.\build-qt\Release\astrozip_gui.exe
```

CMake 会自动检测本次资源和源文件变更，重新配置并构建。
在语言下拉框切换后检查按钮、两项清理、提示框与路径；关闭再启动检查语言记忆。
不需要重新安装 Qt SDK。右键菜单未改动，不必为本更新移除或重装菜单。

`i18n_catalogs` 校验语言键、重复键、空译文及参数标记；`qt_smoke` 校验切换后路径／
操作／删除设置不变、语言偏好写入、简体系统语言识别、全部 13 种语言切换、Qt 按钮翻译、中文界面真实压缩
以及完成摘要切回英文。原有 Unicode 往返、校验清理、预览和取消测试继续执行。

## 提交（本地检查后）

```powershell
git add -- CMakeLists.txt src/qt/qt_main.cpp src/qt/qt_window.cpp src/qt/qt_window.hpp `
    src/qt/language.cpp src/qt/language.hpp src/qt/translations.qrc src/qt/i18n `
    tests/qt_smoke.cpp tests/i18n_catalogs.py README-Desktop.md docs/GUI-Languages.zh-CN.md
git commit -m "Add thirteen interface languages to Qt desktop"
git push origin main
```

先让新提交的 Windows、Linux、Mac Actions 通过，再决定下一预览编号。
不要移动已发布的 preview.3 标签或覆盖其下载包。
