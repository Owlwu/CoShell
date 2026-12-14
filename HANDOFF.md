# CoShell 开发交接 · 2026-12-14

接手时先运行 `git status`，再看[使用说明](README.md)和[测试记录](BENCHMARKS.md)。`build` 和 `out` 不纳入 Git。根目录的 `build.ps1` 只生成程序，`installer/build.ps1` 还会生成安装包。

## 当前阶段 · 1.0.1 全屏交互与升级验收

代码基线为 `7efc0f1`。优先复核从 1.0.0 升级后，管理员游戏前台的 Win 键、任务栏右键和自动隐藏，以及注销再登录后的启动行为。具体步骤见[体验验收清单](EXPERIENCE.md)。

- CoShell 用 C++20、Win32 和 GDI 实现独立双栏菜单。推荐由 StartAllBack 保留任务栏透明、自动隐藏、布局及其他增强，仅关闭其增强开始菜单。保留 MToolBox 的资源管理器背景。用户已确认增强开始菜单关闭，任务栏与资源管理器增强保留。
- 原问题出现在 StartAllBack 3.9.29 和 MToolBox 2.1.0 共用时，搜索有结果时黑底，空结果时白底。验收要保留背景环境，确保两种状态均为白底，保留拼音和 Everything 搜索。
- 单按 Win 和开始按钮左键属于菜单体验。日常配置默认关闭两项，开发对照用 `--safe` 和 Ctrl + Alt + 空格。仅在明确的入口联调中启用 `--test-input`。不自行切换 StartAllBack、修改系统设置或开机启动，不开发独立任务栏。

### 交接时的版本与下一步

- 1.0.1 程序和安装包的 SHA-256 前缀分别为 `1B536181` 和 `D92F9111`。这是本次测试产物的标识，重新构建后应重新计算。历史记录中的八位构建编号同样是文件哈希前缀。
- `integration.h` 的 `revealAutoHideBar()` 仅在显示动画期间临时关联 Explorer 任务栏。`checkBar()` 每 25 毫秒检查一次，在鼠标移入可见任务栏、菜单失焦、任务栏失效或达到 300 毫秒时解除关联。不要用任务栏坐标单独判断是否显示，StartAllBack 收起后可能保留原坐标。
- 升级前检查 `installer/CoShell.iss` 的 `PreviousHash`。当前只接受已验证的 1.0.0 主程序和原安装账户。升级保留登录任务与配置，失败时尝试还原旧程序。下次发版要更新版本号、旧版哈希和升级提示，并单测升级后卸载。
- 以下按时间倒序保留历史环境、配置及测试结果。旧记录中的程序路径和运行状态只适用于当轮。

## 2026-12-14 目录整理 · 3A9D65C6

功能基线为 Git `2062a37`。重新编译后已恢复入口测试进程，旧程序和当时的入口计数备份在 `build/entry-DBD25BCC-*`。仅整理工程，仍按第十三轮的清单验收。`build/` 也保存本机回退程序和历史样本，清理构建缓存时保留这些文件。重建测试截图可运行 `--bench`。

## 2026-12-14 第十三轮 · 首页数量与动态高度

`DBD25BCC` 已以 `--test-input` 启动。首页容量由「更多 → CoShell 设置 → 首页程序数量」控制。旧配置默认 10，支持 5–20。窗口按容量计算高度，固定程序保存上限与可见数量分离，右栏溢出收进「其他位置」。本轮仅用临时文件测试保存，用户配置保持原值。旧版和入口日志在 build/entry-6F8E799B-*。

## 2026-12-14 第十二轮 · 截图快捷键

候选 `6F8E799B` 已以 `--test-input` 启动。修复右侧文件夹菜单展开时 Ctrl + 4 截图触发 Windows 搜索的问题。旧版和日志在 build/entry-04F10210-*。实测范围见测试记录。保留日常版、系统和 PixPin 设置。

## 2026-12-14 第十一轮 · 固定更多按钮

用户确认第十轮复测无问题。当轮候选 `04F10210` 已以 `--test-input` 启动。关机正上方的「⋯ 更多」在首页、程序、文档和搜索中位置一致。原底栏最右侧已清空。上轮程序和入口日志备份在 build/entry-A3CD5A15-*。日常版未更新。

## 2026-12-14 第十轮 · 设置窗口与菜单独立开关

`build\Release\CoShell.exe` 当轮为 `A3CD5A15`，已启动 `--test-input`。用户已确认上轮远程单按 Win、左击开始按钮、Win + E / R 正常。旧进程隐藏设置窗口的问题已修复。复测「更多 → CoShell 设置」，设置保持打开时切换菜单，再取消设置。远程与物理操作分别记录。重新编译前留存 input-test.txt 并正常退出。上轮备份在 `build\entry-C517D30A-*`。日常版及系统开关未动。

## 2026-12-14 第九轮 · 远程入口排查

用户已确认 StartAllBack 增强开始菜单关闭，任务栏和资源管理器增强保留。当轮候选 `build\Release\CoShell.exe` 为 `C517D30A`，已用 `--test-input` 启动，重编译前先保存当前 `input-test.txt` 再正常退出。旧版 5D702821 的日志与可执行文件在 `build\entry-5D702821-*`。不调整系统或 StartAllBack 开关。

远程反馈、计数含义与验证范围见 [测试记录](BENCHMARKS.md)。关注 Win 松开、按钮按下、目标校验、1200 毫秒焦点。若远程端根本没有传递事件，不能从本地日志推断客户端行为。物理键鼠与远程会话分别验收。

## 2026-12-14 第八轮 · 物理入口待联调

当轮 `build\Release\CoShell.exe` 为 `5D702821`，基于 107ee26 的工作区修改。`out` 仍为 `0759D7CE`。第 2 至 8 轮的构建、实窗差异与回归见 [测试记录](BENCHMARKS.md)。本轮开始时已有 `--safe-preview` 进程，重编译前正常退出，测试后按相同参数恢复。预览进程持有热键和 exe，下一次编译或切换联调前先正常退出。

1. 必须先确认 StartAllBack 的增强开始菜单关闭且任务栏增强保留。用户截图里的增强开始菜单已开启，本轮未改开关，也未启动 `--test-input`。本机自动隐藏开启。只有用户确认允许调整后才可切换。仅入口联调时临时使用 `--test-input`，物理 Win、开始按钮、组合键、任务栏出现和收起都需人工复核。诊断文件旧统计不能套用到本版本。
2. 候选版首页用 `documents.h` 后台探测 Windows 返回的文档记录。`bench.h` 的 referenceHome 仅在内存中排列参考的 9 个应用，未写入固定项。只有 ChatGPT 返回文档，少于参考图。保留 → 和右键进入空面板固定文件。应用专属跳转任务和自定义分类仍暂缓。
3. `portrait.h` 支持应用图标，`program_tree.h` 支持 Modern 分组，`src/shell/power.inl` 内 power 为确认后执行的真实电源功能，联调只展开和取消。`appearance.h` 追加五个可选字段，旧配置按默认值补齐。设置中的系统入口默认关闭。
4. 本机忽略目录下 `build\folders-expanded.png`、`build\r6-docs.png`、`build\r6-power.png`、`build\r6-right.png` 和 `build\r4-prefs.png` 是中间构建实窗样本，含个人信息，不纳入 Git。`--bench` 生成的 `build\Release\reference.bmp` 为内部绘制，缺头像、DWM 和原生输入框内容。其他未测项见体验清单。

## 2026-12-14 首页第一轮（历史）

基线提交 107ee26。当时 `build\Release\CoShell.exe` 为 `B90FDA59`，已覆盖下表历史入口构建，`out` 未变。普通实例已退出。实窗和回归范围见 [测试记录](BENCHMARKS.md)。本机保存了浅紫、40% 透明度和亚克力，使用 `--safe-preview` 对照新默认外观，`--safe` 核对原配置。只启动预览，不要在对照期间保存偏好。`build\preview.png`、`preview-key.png`、`preview-pressed.png`、`preview-4.png` 和 `preview-18.png` 是本机实窗图，含账户头像等个人信息，不纳入 Git。

- `portrait.h` 只读当前用户的 Image192，使用 GDI+ 生成不抢焦点的独立头像层。`CoShell.manifest` 和分层 EDIT 一起解决透明窗口中输入框提示、文字不可见的问题。`bench.h` 现检查桌面合成后的输入框。
- 继续核对同一组固定项、箭头显示条件、控制面板图标、悬停和阴影。保留底部“…”作为 CoShell 功能入口。文档面板的应用大图标、设置开关和电源子菜单交互后续按清单对照。
- 参考为用户提供的 StartAllBack 截图，未改 StartAllBack 或 MToolBox 设置。未复测物理入口。首轮记录不代表用户验收。

## 2026-12-13 本机构建快照（历史）

| 文件 | SHA-256 前八位 | 范围 |
| --- | --- | --- |
| `out\CoShell.exe` | `0759D7CE` | 第六版后更新的日常版，含紧凑列表、文件夹分组、内嵌最近文档、任务栏定位和透明度 |
| `build\Release\CoShell.exe` | `A9432E59` | 入口测试版，增加 `--test-input`、Win 松开处理、开始按钮覆盖层识别和自动隐藏任务栏联动，未发布到 out |

前次完全停用 StartAllBack 后，运行的是未开启两个入口的日常版，不能据此判断测试版失效。本次整理文档时未检出 CoShell 进程，StartIsBack 的 Disabled 值为 0，单凭此值不能判断增强开始菜单是否开启。再次测试前核对实际进程、参数、模块开关和任务栏状态。

普通实例跨路径互斥。切换前先退出并等待进程结束。结束入口测试后可直接用 `out\CoShell.exe --safe` 恢复。发布前备份当前 out 程序和本机配置，保留两个许可文件，发布后核对哈希。`out\backup-v5\CoShell.exe` 是更早的第五版备份。`build\ui-check` 只用于历史实窗检查，旧编译输出已清理。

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
| [tests/bench.h](tests/bench.h) | 基准、临时配置和固定列表测试。冒烟入口在 `src/main.cpp`，历史报告见 [benchmarks](benchmarks) |

## 持久化和待核对问题

安装版使用 `%LOCALAPPDATA%\CoShell.Installed`，便携版使用 `%LOCALAPPDATA%\CoShell`。安装版用 `:CoShell.SHA256` 数据流记录配置文件内容校验值。appearance.txt 保存外观和常规选项，library.txt 保存导入项与别名，pins.txt 保存首页顺序，places.txt 保存右栏和分组选项，favorites.txt 保存文档所属程序与路径。空所属程序代表全局固定。缺少配置文件时使用默认值，空 pins.txt 表示主动清空首页。

- favorites.txt 仍使用原有格式。全局和程序归属可独立移除。新固定的最近项目保存文件系统目标，未迁移旧候选版本的历史 .lnk 记录。
- Windows 提供的最近与常用列表依赖应用支持。应用专属任务、网页和自定义分类依 README 暂不纳入。
