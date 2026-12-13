# CoShell 开发交接 · 2026-12-13

项目根目录为 `E:\WorkSpace\coshell`。新会话先看本页，再读 [使用说明](README.md) 和 [测试记录](BENCHMARKS.md)。源码和文档已纳入 Git，接手时先运行 git status 查看本地更改。build 和 out 被忽略，构建不会自动更新 out。

## 目标与边界

- 用 C++20、Win32 和 GDI 实现独立的双栏开始菜单。原问题是 StartAllBack 3.9.29 在 MToolBox 2.1.0 开启文件资源管理器背景时，搜索有结果出现黑底，空结果仍白。用户已确认背景开启，保留该环境做兼容性测试。
- 优先补齐功能，交互和外观最后优化。左栏参考 StartAllBack 的大图标、10 个固定程序和跳转箭头，右栏允许逐项选择不显示、链接或菜单。
- 保持独立运行。单按 Win 和开始按钮接管已有可选实现，默认都关闭。测试使用 --safe 和 Ctrl + Alt + 空格。保持 StartAllBack、MToolBox、任务栏、系统设置和开机启动不变。
- 第五版常驻路径为 `out\CoShell.exe`。第六版候选位于 `build\Release\CoShell.exe`，已编译并生成[基准报告](benchmark-places-26H2.txt)，尚未发布到 out。重新接手时先核对实际进程和文件时间。

## 下一步按顺序验收

1. 按下方命令退出旧实例并独占快捷键，重新构建、跑 smoke 和 bench。上次 bench 的 errors 为 0，但 hotkey 为 0，当时第五版仍在运行。核对这次 hotkey 为 1、hooks_installed 为 0、places_roundtrip_nested 为 1。
2. 使用候选版打开“CoShell 设置 → 开始菜单项目…”。检查分页、模式切换、排序、新增与移除文件夹、取消、保存和重启恢复。测试前备份已有用户配置，避免把测试项留在日常配置里。
3. 对照 README 的表格验收右栏三种模式、更多项目、空目录和多级目录。默认仅在本机路径存在时添加 `E:\Tools\工具`、`E:\WorkSpace\script`、`E:\Tools\沙箱`。工具目录已枚举 15 项。script 和沙箱按同名目录推定，未从 StartAllBack 导入，需核对实际目标。
4. 用临时文档验证左栏程序名启动与箭头展开、固定与取消、右栏汇总、键盘右键和悬停。逐项关闭三个文档分组，检查箭头可见性。验证菜单退出后焦点、Esc 和再次展开。保持 MToolBox 背景开启，复查有结果、无结果两种搜索底色。
5. 修复验收发现的问题。通过后再备份 out 中旧程序、退出测试实例、复制 Release 程序并用 --safe 启动。保留许可文件，更新 README 版本说明和基准记录。切回第五版时退出候选程序并运行原 out 版本即可，若已覆盖 out 则先恢复备份。

## PowerShell 复测

在项目根目录执行。普通实例按窗口类名单实例运行，不同路径也会互相唤起。--safe 仅在新进程初始化时生效。测试会短暂显示窗口。

```powershell
Get-Process CoShell -ErrorAction SilentlyContinue | Select-Object Id, Path, Responding
Get-Item .\out\CoShell.exe, .\build\Release\CoShell.exe | Select-Object FullName, LastWriteTime
Start-Process .\out\CoShell.exe -ArgumentList '--exit' -Wait
Get-Process CoShell -ErrorAction SilentlyContinue | Wait-Process -Timeout 5 -ErrorAction Stop
.\build.ps1
$exe = Resolve-Path .\build\Release\CoShell.exe
foreach ($mode in '--smoke', '--bench') {
    $p = Start-Process $exe.Path -ArgumentList $mode -PassThru -Wait
    if ($p.ExitCode -ne 0) { throw "$mode failed ($($p.ExitCode))" }
}
Get-Content .\build\Release\bench.txt
Start-Process $exe.Path -ArgumentList '--safe'
```

若测试失败，检查退出码与输出，按需用原 out 程序 --safe 恢复日常运行。不要在候选进程仍运行时重新链接该 exe。测试快照含本机文件名，避免直接对外分享。

## 代码入口

| 文件 | 关注点 |
| --- | --- |
| main.cpp | 单实例、初始化、行布局、绘制、键鼠、拖动、WM_INITMENUPOPUP、定时器 6 |
| places.h | 右栏默认值、显示模式、文档固定、持久化、左栏展开状态 |
| place_editor.h、settings.rc、preferences.h | “开始菜单项目…”按钮 124、对话框 103、配置副本与保存 |
| flyouts.h | Popup、按需枚举文件夹、应用跳转列表、图标释放、go 和 watch |
| documents.h、menu_actions.h | 最近记录、应用最近与常用列表、右键操作 |
| pins.h、library.h、shortcuts.h | 首页固定、导入、别名与快捷方式 |
| catalog.h、search.h、results.h | 应用与设置目录、拼音排序、结果呈现。Everything IPC 另见 main.cpp |
| appearance.h、integration.h | 外观与选项、可选系统入口 |
| bench.h | placesCheck、临时测试数据、基准与冒烟检查 |

## 持久化和待核对问题

配置位于 `%LOCALAPPDATA%\CoShell\`。appearance.txt 保存外观和常规选项，library.txt 保存导入项与别名，pins.txt 保存首页顺序，places.txt 保存右栏和分组选项，favorites.txt 保存文档所属程序与路径。空所属程序代表全局固定。缺少配置文件时使用默认值，空 pins.txt 表示主动清空首页。

- 同一文档可属于多个程序。核对搜索结果右键取消固定时能否准确区分所属程序，检查汇总列表去重后是否仍能分别取消。
- 检查从 Windows 最近目录固定的目标是否仍指向临时 .lnk，清理最近记录后应能继续打开原文件。用临时快捷方式验证，勿清空真实历史。
- 原生弹出菜单和文件夹枚举在界面线程执行。待测大型目录、慢速位置和悬停切换。内部位图不覆盖这些弹窗，需实际交互验证。
- Windows 提供的应用最近与常用列表依赖应用支持。CoShell 自行保存固定文档，尚未实现应用专属任务或自定义跳转分类。
