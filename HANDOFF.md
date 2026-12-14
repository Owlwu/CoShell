# CoShell 1.0.1 正式版开发交接

接手时先运行 `git status`，再看[使用说明](README.md)和[测试记录](BENCHMARKS.md)。`build` 和 `out` 不纳入 Git。根目录的 `build.ps1` 只生成程序，`installer/build.ps1` 还会生成安装包。

## 验收重点

代码基线为 `7efc0f1`。优先复核升级后管理员游戏前台的 Win 键、任务栏右键和自动隐藏，以及注销再登录后的启动行为。具体步骤见[体验验收清单](EXPERIENCE.md)。

- CoShell 用 C++20、Win32 和 GDI 实现独立双栏菜单。推荐由 StartAllBack 保留任务栏透明、自动隐藏、布局及其他增强，仅关闭其增强开始菜单。保留 MToolBox 的资源管理器背景。用户已确认增强开始菜单关闭，任务栏与资源管理器增强保留。
- 在 StartAllBack 和 MToolBox 共用的环境下，检查有结果和空结果两种搜索状态的白底显示，并复测拼音和 Everything 搜索。
- 单按 Win 和开始按钮左键属于菜单体验。日常配置默认关闭两项，开发对照用 `--safe` 和 Ctrl + Alt + 空格。仅在明确的入口联调中启用 `--test-input`。不自行切换 StartAllBack、修改系统设置或开机启动，不开发独立任务栏。

## 构建与升级

- 1.0.1 程序和安装包的 SHA-256 前缀分别为 `1B536181` 和 `D92F9111`。这是本次测试产物的标识，重新构建后应重新计算。
- `integration.h` 的 `revealAutoHideBar()` 仅在显示动画期间临时关联 Explorer 任务栏。`checkBar()` 每 25 毫秒检查一次，在鼠标移入可见任务栏、菜单失焦、任务栏失效或达到 300 毫秒时解除关联。不要用任务栏坐标单独判断是否显示，StartAllBack 收起后可能保留原坐标。
- 升级前检查 `installer/CoShell.iss` 的 `PreviousHash`。安装器会核对来源程序的哈希和安装账户。升级保留登录任务与配置，失败时尝试还原旧程序。下次发版要更新版本号、旧版哈希和升级提示，并单测升级后卸载。

## PowerShell 复测

在项目根目录执行。先从托盘退出常驻实例，避免快捷键冲突。测试会短暂显示窗口。管理员实例的命令行可能无法从普通 PowerShell 读取。

```powershell
Get-CimInstance Win32_Process -Filter "Name='CoShell.exe'" | Select-Object ProcessId, CommandLine
if (Get-Process CoShell -ErrorAction SilentlyContinue) {
    throw '请先从托盘退出正在运行的 CoShell'
}
.\build.ps1
$exe = Resolve-Path .\build\Release\CoShell.exe
foreach ($mode in '--smoke', '--bench') {
    $p = Start-Process $exe.Path -ArgumentList $mode -PassThru -Wait
    if ($p.ExitCode -ne 0) { throw "$mode failed ($($p.ExitCode))" }
}
Get-Content .\build\Release\bench.txt
# 如需验证安装包，再执行以下两条命令
.\installer\build.ps1
.\installer\test.ps1
```

测试结束后按原使用方式启动安装版或便携版。`--safe` 仅在新进程初始化时生效。内部快照可能包含本机文件名，分享前请检查。安装脚本测试使用隔离目录和测试注册表项，未覆盖真实管理员任务注册和登录。升级测试需另行执行。

## 代码入口

本项目使用一个 C++ 编译单元。`src/main.cpp` 定义共用类型、状态和启动流程，按依赖顺序包含各模块。`.inl` 是从主文件拆出的实现片段，现有 `.h` 也含定义。新增文件需要在使用处之前包含，避免跨多个编译单元重复定义。CMake 自动列出 `src/` 下的头文件和实现片段供 IDE 导航。

| 目录 | 从哪里开始 |
| --- | --- |
| [src/app](src/app) | `messages.inl` 处理窗口消息和定时器，`window.inl` 管理定位、DPI、显示与隐藏 |
| [src/menu](src/menu) | `layout.inl` 生成行和点击区域，`render.inl` 绘制菜单，`activation.inl` 和 `keyboard.inl` 分发操作，`menu_actions.h` 处理拖放与右键，`places.h` 和 `flyouts.h` 管理右栏与弹出菜单 |
| [src/programs](src/programs) | `index.inl` 和 `catalog.h` 负责程序索引，`pins.h`、`library.h`、`shortcuts.h` 管理固定项和导入，`program_tree.h`、`viewport.inl`、`navigation.inl` 负责目录展开和滚动 |
| [src/documents](src/documents) | `documents.h` 读取最近与常用文档，`doc_panel.h` 管理面板、固定及键盘导航 |
| [src/search](src/search) | `search.h` 负责拼音与排序，`query.inl` 管理 Everything IPC 和过期回复，`results.h` 绘制匹配结果 |
| [src/settings](src/settings) | `appearance.h` 保存选项并处理透明合成，`preferences.h` 和 `place_editor.h` 管理两个设置窗口 |
| [启动与配置](src/settings) | `startup.h` 处理便携版快捷方式和授权，`scheduled.h` 管理安装版登录任务，`installed.h` 选择配置目录并校验文件 |
| [installer](installer) | `CoShell.iss` 负责安装、升级、回滚和卸载，`build.ps1` 校验打包工具，`test.ps1` 运行隔离测试 |
| [src/shell](src/shell) | `integration.h` 管理 Win 键、开始按钮和任务栏联动，`tray.inl`、`power.inl`、`launch.inl` 管理托盘、电源和启动 |
| [src/ui](src/ui) | `drawing.inl`、`icons.inl`、`surface.inl` 和 `portrait.h` 处理绘图、图标、双缓冲与头像 |
| [resources](resources) | `settings.rc` 定义对话框与控件编号，`CoShell.manifest` 声明 Windows 兼容性 |
| [tests/bench.h](tests/bench.h) | 基准、临时配置和固定列表测试。冒烟入口在 `src/main.cpp`，[正式版基准报告](benchmarks/benchmark-1.0.1.txt) |

## 持久化和待核对问题

安装版使用 `%LOCALAPPDATA%\CoShell.Installed`，便携版使用 `%LOCALAPPDATA%\CoShell`。安装版用 `:CoShell.SHA256` 数据流记录配置文件内容校验值。appearance.txt 保存外观和常规选项，library.txt 保存导入项与别名，pins.txt 保存首页顺序，places.txt 保存右栏和分组选项，favorites.txt 保存文档所属程序与路径。空所属程序代表全局固定。缺少配置文件时使用默认值，空 pins.txt 表示主动清空首页。

- 全局固定和程序固定可独立移除。固定最近项目时保存文件系统目标。
- Windows 提供的最近与常用列表依赖应用支持。应用专属任务、网页和自定义分类依 README 暂不纳入。
