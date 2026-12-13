# CoShell 开发交接 · 2026-12-13

项目根目录为 `E:\WorkSpace\coshell`。新会话先看本页，再读 [使用说明](README.md) 和 [测试记录](BENCHMARKS.md)。源码和文档已纳入 Git，接手时先运行 git status 查看本地更改。build 和 out 被忽略，构建不会自动更新 out。

## 当前阶段 · 先对齐 StartAllBack 开始菜单体验

按[体验验收清单](EXPERIENCE.md)推进。下一次开发从同环境对照截图和行为记录开始，优先修复首页和右栏的可见差异。每轮只改一组差异，复测后更新[测试记录](BENCHMARKS.md)。体验验收完成并经用户确认后，再确定下一阶段。

- CoShell 用 C++20、Win32 和 GDI 实现独立双栏菜单。推荐由 StartAllBack 保留任务栏透明、自动隐藏、布局及其他增强，仅关闭其增强开始菜单。保留 MToolBox 的资源管理器背景。该分工是联调目标，需分别核实各模块开关。
- 原问题出现在 StartAllBack 3.9.29 和 MToolBox 2.1.0 共用时，搜索有结果时黑底，空结果时白底。验收要保留背景环境，确保两种状态均为白底，保留拼音和 Everything 搜索。
- 单按 Win 和开始按钮左键属于菜单体验。日常配置默认关闭两项，开发对照用 `--safe` 和 Ctrl + Alt + 空格。仅在明确的入口联调中启用 `--test-input`。不自行切换 StartAllBack、修改系统设置或开机启动，不开发独立任务栏。

## 2026-12-13 本机构建快照

| 文件 | SHA-256 前八位 | 范围 |
| --- | --- | --- |
| `out\CoShell.exe` | `0759D7CE` | 第六版后更新的日常版，含紧凑列表、文件夹分组、内嵌最近文档、任务栏定位和透明度 |
| `build\Release\CoShell.exe` | `A9432E59` | 入口测试版，增加 `--test-input`、Win 松开处理、开始按钮覆盖层识别和自动隐藏任务栏联动，未发布到 out |

前次完全停用 StartAllBack 后，运行的是未开启两个入口的日常版，不能据此判断测试版失效。本次整理文档时未检出 CoShell 进程，StartIsBack 的 Disabled 值为 0，单凭此值不能判断增强开始菜单是否开启。再次测试前核对实际进程、参数、模块开关和任务栏状态。

普通实例跨路径互斥。切换前先退出并等待进程结束。结束入口测试后可直接用 `out\CoShell.exe --safe` 恢复。发布前备份当前 out 程序和本机配置，保留两个许可文件，发布后核对哈希。`out\backup-v5\CoShell.exe` 是更早的第五版备份。`build\ui-check` 只用于历史实窗检查。

## PowerShell 复测

在项目根目录执行。普通实例按窗口类名单实例运行，不同路径也会互相唤起。--safe 仅在新进程初始化时生效。测试会短暂显示窗口。

```powershell
Get-CimInstance Win32_Process -Filter "Name='CoShell.exe'" | Select-Object ProcessId, CommandLine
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
Start-Process .\out\CoShell.exe -ArgumentList '--safe'
```

若测试失败，检查退出码与输出，按需用 out 程序 --safe 恢复日常运行。不要在候选进程仍运行时重新链接该 exe。测试快照含本机文件名，避免直接对外分享。

## 代码入口

| 文件 | 关注点 |
| --- | --- |
| main.cpp | 单实例、初始化、行布局、绘制、键鼠、拖动、WM_INITMENUPOPUP、定时器 6、7 和 WM_APP + 8 |
| places.h | 右栏默认值、显示模式、文档固定、持久化、左栏展开状态 |
| place_editor.h、settings.rc、preferences.h | “开始菜单项目…”按钮 124、对话框 103、配置副本与保存 |
| program_tree.h | “所有程序”目录合并、层级与展开状态，滚动及键盘操作在 main.cpp 的 programs 中 |
| doc_panel.h | 主窗口右栏应用与全局文档、图钉、滚动、键盘、自动加宽和恢复 |
| flyouts.h | Popup、按需枚举文件夹、文档面板入口、图标释放、go 和 watch |
| documents.h、menu_actions.h | 最近记录、应用最近与常用列表、右键操作 |
| pins.h、library.h、shortcuts.h | 首页固定、导入、别名与快捷方式 |
| catalog.h、search.h、results.h | 应用与设置目录、拼音排序、结果呈现。Everything IPC 另见 main.cpp |
| appearance.h、integration.h | 外观与选项、可选系统入口 |
| bench.h | placesCheck、临时测试数据、基准与冒烟检查 |

## 持久化和待核对问题

配置位于 `%LOCALAPPDATA%\CoShell\`。appearance.txt 保存外观和常规选项，library.txt 保存导入项与别名，pins.txt 保存首页顺序，places.txt 保存右栏和分组选项，favorites.txt 保存文档所属程序与路径。空所属程序代表全局固定。缺少配置文件时使用默认值，空 pins.txt 表示主动清空首页。

- favorites.txt 仍使用原有格式。全局和程序归属可独立移除。新固定的最近项目保存文件系统目标，未迁移旧候选版本的历史 .lnk 记录。
- Windows 提供的最近与常用列表依赖应用支持。应用专属任务、网页和自定义分类依 README 暂不纳入。
