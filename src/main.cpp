#include <windows.h>
#pragma comment(                                                                                   \
    linker,                                                                                        \
    "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include "everything_ipc.h"
#include <algorithm>
#include <chrono>
#include <commctrl.h>
#include <cwctype>
#include <dwmapi.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <psapi.h>
#include <powrprof.h>
#include <wtsapi32.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include <vector>

#include <windowsx.h>
using std::max;
using std::min;
#include <gdiplus.h>
using namespace std;
namespace fs = std::filesystem;
using Clock = chrono::steady_clock;
double elapsed(Clock::time_point t) {
  return chrono::duration<double, milli>(Clock::now() - t).count();
}
struct Item {
  wstring name, path, key;
  int type = 0;
  wstring literal, alias, full, initials, original, programFolder;
  bool directory = false;
};
struct Row {
  RECT r;
  Item item;
  int action;
};
vector<Item> apps, docs,
    settings = {{L"控制面板", L"control.exe", L"control panel", 1},
                {L"设置", L"ms-settings:", L"settings", 1},
                {L"显示设置", L"ms-settings:display", L"display", 1},
                {L"更改鼠标设置", L"ms-settings:mousetouchpad", L"mouse", 1},
                {L"个性化", L"ms-settings:personalization", L"personalization", 1},
                {L"蓝牙和设备", L"ms-settings:bluetooth", L"bluetooth", 1},
                {L"网络和 Internet", L"ms-settings:network-status", L"network", 1},
                {L"已安装的应用", L"ms-settings:appsfeatures", L"apps", 1},
                {L"声音", L"ms-settings:sound", L"audio sound", 1},
                {L"Windows 更新", L"ms-settings:windowsupdate", L"windows update", 1},
                {L"电源和电池", L"ms-settings:powersleep", L"power battery", 1},
                {L"壁纸", L"ms-settings:personalization-background", L"wallpaper", 1},
                {L"主题", L"ms-settings:themes", L"themes", 1},
                {L"颜色", L"ms-settings:personalization-colors", L"colors", 1},
                {L"默认应用", L"ms-settings:defaultapps", L"default apps", 1},
                {L"日期和时间", L"ms-settings:dateandtime", L"date time", 1},
                {L"语言和区域", L"ms-settings:regionlanguage", L"region language", 1},
                {L"存储", L"ms-settings:storagesense", L"storage", 1},
                {L"通知", L"ms-settings:notifications", L"notifications", 1},
                {L"关于本机", L"ms-settings:about", L"about", 1},
                {L"任务栏设置", L"ms-settings:taskbar", L"taskbar", 1}};
vector<Row> rows;
HWND win, edit, ev;
HFONT normal, captionFont, glyph, symbolFont, arrowFont, menuFont;
int dpi = 96, sel = 0, hover = -1, page = 0;
bool keyboardSelection = false;
bool testFullscreen = false;
bool smoke = false, all = false, bench = false, online = false, waiting = false, modal = false,
     hot = false;
wstring query, downloads;
DWORD serial = 103;
map<wstring, HICON> cache;
constexpr int W = 412, homeRowHeight = 38;
int contentBottom();
int menuHeight();
constexpr COLORREF ink = RGB(10, 10, 10), blue = RGB(21, 84, 166), paper = RGB(255, 255, 255),
                   base = RGB(243, 243, 243);
int px(int a) { return MulDiv(a, dpi, 96); }
RECT box(int x, int y, int w, int h) { return {px(x), px(y), px(x + w), px(y + h)}; }
wstring lower(wstring s) {
  if (!s.empty())
    CharLowerBuffW(s.data(), DWORD(s.size()));
  return s;
}
wstring folder(REFKNOWNFOLDERID id) {
  PWSTR p = nullptr;
  if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &p)))
    return {};
  wstring s(p);
  CoTaskMemFree(p);
  return s;
}

// Implementation fragments share this translation unit. Keep dependency order.
#include "settings/installed.h"
#include "programs/index.inl"
#include "programs/pins.h"
void hide();
#include "settings/appearance.h"
int pins::limit() { return appearance::current.homeRows; }
int contentBottom() { return 8 + homeRowHeight * pins::limit(); }
int menuHeight() { return contentBottom() + 76; }
int rightSlots() {
  int top = appearance::current.avatar ? 52 : 10;
  return min(11, (contentBottom() - top) / 25);
}
#include "shell/integration.h"
#include "search/search.h"
#include "programs/library.h"
#include "programs/catalog.h"
wstring category(const Item &a);
extern int pressed, drop;
extern bool dragging;
enum {
  Place,
  Tools,
  Launch,
  Programs,
  Power,
  PowerMenu,
  Clear,
  More,
  Next,
  Prev,
  PanelMore,
  PanelClose,
  ProgramFolder
};
void label(HDC, RECT, const wstring &, COLORREF, HFONT, bool center = false);
void fill(HDC, RECT, COLORREF);
#include "menu/places.h"
void layout();
void repaint();
HICON icon(const Item &, bool);
void run(const wstring &, const wchar_t *args = nullptr);
namespace places {
void pinDoc(wstring, wstring);
void stopHover();
} // namespace places
#include "documents/documents.h"
#include "documents/doc_panel.h"
#include "ui/portrait.h"
#include "programs/program_tree.h"
#include "programs/viewport.inl"
#include "menu/layout.inl"
#include "search/query.inl"
#include "ui/surface.inl"
#include "ui/drawing.inl"
#include "search/results.h"
#include "ui/icons.inl"
#include "menu/render.inl"

#include "app/window.inl"
#include "shell/launch.inl"
#include "settings/place_editor.h"
int hit(LPARAM l);
#include "menu/flyouts.h"
#include "programs/shortcuts.h"
#include "settings/startup.h"
#include "settings/scheduled.h"
#include "settings/preferences.h"
#include "shell/power.inl"
#include "menu/activation.inl"
#include "menu/menu_actions.h"
#include "programs/navigation.inl"
#include "menu/keyboard.inl"
#include "shell/tray.inl"
#include "app/messages.inl"

#include "../tests/bench.h"

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  integration::trial = wstring(cmd) == L"--test-input";
  smoke = wstring(cmd) == L"--smoke";
  const bool testFallback = wstring(cmd) == L"--test-start-fallback";
  const bool testTaskbar = wstring(cmd) == L"--test-taskbar";
  testFullscreen = testTaskbar || wstring(cmd) == L"--test-fullscreen";
  bench = testFallback || testFullscreen || wstring(cmd) == L"--bench";
  installed::detect();
  if (installed::active && (!wcscmp(cmd, L"--setup-admin") || !wcscmp(cmd, L"--setup-normal"))) {
    if (!IsUserAnAdmin())
      return 7;
    auto file = installed::root / L"appearance.txt";
    if (GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES)
      return 7;
    auto options = appearance::read(installed::root.parent_path() / L"CoShell" / L"appearance.txt");
    options.admin = !wcscmp(cmd, L"--setup-admin");
    return appearance::save(file, options) ? 0 : 7;
  }
  if (installed::active && wstring_view(cmd).starts_with(L"--login-")) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool ok = false;
    for (auto mode : {scheduled::Mode::off, scheduled::Mode::normal, scheduled::Mode::admin})
      if (!wcscmp(cmd, scheduled::command(mode)) || cmd == wstring(scheduled::command(mode)) + L"-new")
        ok = scheduled::Login{}.set(mode, wstring_view(cmd).ends_with(L"-new"));
    CoUninitialize();
    return ok ? 0 : 7;
  }
  const bool background = wstring(cmd) == L"--startup";
  auto cls = bench ? L"CoShell.Benchmark"
                   : (wstring(cmd) == L"--smoke" ? L"CoShell.Smoke" : L"CoShell.Launcher");
  if (HWND prev = FindWindowW(cls, nullptr)) {
    if (background)
      return 0;
    if (!bench) {
      DWORD pid = 0;
      GetWindowThreadProcessId(prev, &pid);
      AllowSetForegroundWindow(pid);
      const wchar_t *action = wstring(cmd) == L"--exit" ? L"--exit"
                              : wstring(cmd) == L"--settings" ? L"--settings" : L"";
      UINT message = !*action ? WM_APP + 5 : !wcscmp(action, L"--exit") ? WM_CLOSE : WM_APP + 7;
      if (!PostMessageW(prev, message, 0, 0) && GetLastError() == ERROR_ACCESS_DENIED)
        startup::requestAdmin(action);
    }
    return 0;
  }
  if (wstring(cmd) == L"--exit")
    return 0;
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  if (!IsUserAnAdmin() && (!*cmd || background || !wcscmp(cmd, L"--settings"))) {
    auto dir = installed::root;
    if (!dir.empty() && appearance::read(dir / L"appearance.txt").admin &&
        startup::requestAdmin(cmd)) {
      CoUninitialize();
      return 0;
    }
  }
  catalog::start();
  if (wstring(cmd) == L"--test-calculator") {
    catalog::merge();
    auto hit = search::top(apps, L"jsq", 4);
    auto it = find_if(hit.begin(), hit.end(), [](auto &match) {
      return match.item->path ==
             wstring(catalog::prefix) + L"Microsoft.WindowsCalculator_8wekyb3d8bbwe!App";
    });
    bool launched = it != hit.end() && SUCCEEDED(catalog::launch(*it->item));
    CoUninitialize();
    return launched ? 0 : 5;
  }
  INITCOMMONCONTROLSEX init{sizeof(init), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
  InitCommonControlsEx(&init);
  WNDCLASSW wc{};
  wc.lpfnWndProc = proc;
  wc.hInstance = inst;
  wc.lpszClassName = cls;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  RegisterClassW(&wc);
  win =
      CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, cls, L"CoShell", WS_POPUP | WS_CLIPCHILDREN,
                      0, 0, W, menuHeight(), nullptr, nullptr, inst, nullptr);
  if (!win)
    return 1;
  DWORD corner = 2;
  DwmSetWindowAttribute(win, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
  edit = CreateWindowExW(WS_EX_LAYERED, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0,
                         1, 1, win, HMENU(1), inst, nullptr);
  if (!edit)
    return 2;
  // Isolate native EDIT painting from the transparent DWM surface.
  SetLayeredWindowAttributes(edit, 0, 255, LWA_ALPHA);
  SendMessageW(edit, EM_SETLIMITTEXT, 250, 0);
  SendMessageW(edit, EM_SETCUEBANNER, TRUE, LPARAM(L"搜索程序和文件"));
  SetWindowSubclass(edit, editProc, 1, 0);
  if (!bench && !smoke)
    DragAcceptFiles(win, TRUE);
  auto t = Clock::now();
  indexApps();

  catalog::moreSettings();
  auto local = installed::root;
  if (!local.empty())
    pins::file = local / L"pins.txt";
  if (!local.empty())
    library::file = pins::file.parent_path() / L"library.txt";
  places::root = pins::file.parent_path();
  places::load();
  library::read();
  for (auto &a : apps) {
    search::prepare(a);
    library::apply(a);
  }
  for (auto &a : settings)
    search::prepare(a);
  if (!local.empty())
    appearance::path = pins::file.parent_path() / L"appearance.txt";
  if (!bench && !smoke)
    appearance::current = appearance::read(appearance::path);
  if (wstring(cmd) == L"--safe-preview") {
    appearance::current.tint = appearance::Options{}.tint;
    appearance::current.opacity = appearance::Options{}.opacity;
    appearance::current.acrylic = appearance::Options{}.acrylic;
  }
  if (wstring(cmd) == L"--safe" || wstring(cmd) == L"--safe-preview")
    appearance::current.winKey = appearance::current.startButton = false;
  appearance::apply();
  // Preserve pinned package IDs on the initial paint, before a user can edit the list.
  ifstream pinned(pins::file);
  for (string line; getline(pinned, line);)
    if (line.starts_with("shell:AppsFolder")) {
      catalog::merge();
      break;
    }
  pinned.close();
  pins::load();
  stable_sort(apps.begin(), apps.end(), [](const Item &a, const Item &b) { return a.key < b.key; });
  double indexMs = elapsed(t);
  scale(GetDpiForWindow(win));
  hot = RegisterHotKey(win, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_SPACE) != 0;
  bool trayReady = !bench && addTray();
  integration::apply();
  if (integration::trial)
    integration::stats.begin();
  if (!hot && !bench && !smoke && !background)
    MessageBoxW(win, L"Ctrl + Alt + 空格已被占用，可再次运行 CoShell.exe 唤起菜单。", L"CoShell",
                MB_ICONINFORMATION);
  if (smoke || wstring(cmd) == L"--settings")
    catalog::merge();
  else if (!bench && catalog::job.valid())
    SetTimer(win, 3, 40, nullptr);
  if (wstring(cmd) == L"--settings")
    PostMessageW(win, WM_APP + 7, 0, 0);
  else if (!integration::trial && !background && !testFallback && !testFullscreen)
    openMenu();
  int result = 0;
  if (smoke) {
    bench = true;
    pump();
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    ofstream report(fs::path(exe).parent_path() / "smoke.txt");
    bool ok = true;
    auto check = [&](const char *name, bool passed) {
      report << name << " " << passed << endl;
      ok &= passed;
    };
    check("visible", IsWindowVisible(win));
    check("focus", GetFocus() == edit);
    check("hotkey", hot);
    check("tray", trayReady);
    check("no_hooks", !integration::mouse && !integration::keyboard);
    check("pins", pinSmoke());
    SetWindowTextW(edit, L"aa");
    pump();
    SendMessageW(edit, WM_KEYDOWN, VK_ESCAPE, 0);
    check("escape", !IsWindowVisible(win));
    SendMessageW(win, WM_HOTKEY, 1, 0);
    pump();
    check("reopen", IsWindowVisible(win) && query.empty() && GetFocus() == edit);
    bench = false;
    SendMessageW(win, WM_ACTIVATE, WA_INACTIVE, 0);
    check("deactivate", !IsWindowVisible(win));
    SendMessageW(win, WM_APP + 7, 0, 0);
    pump();
    HWND settingsWindow = preferences::dialog;
    check("settings_visible", settingsWindow && IsWindowVisible(settingsWindow) && !modal);
    if (settingsWindow) {
      SendMessageW(win, WM_HOTKEY, integration::winSource, 0);
      pump();
      check("settings_launcher_open",
            IsWindowVisible(win) && GetFocus() == edit && IsWindowVisible(settingsWindow));
      SendMessageW(win, WM_HOTKEY, integration::buttonSource, 0);
      pump();
      check("settings_launcher_close", !IsWindowVisible(win) && IsWindowVisible(settingsWindow));
      ShowWindow(settingsWindow, SW_HIDE);
      SendMessageW(win, WM_APP + 7, 0, 0);
      check("settings_restore",
            settingsWindow == preferences::dialog && IsWindowVisible(settingsWindow));
      SendMessageW(settingsWindow, WM_CLOSE, 0, 0);
      check("settings_close", !preferences::dialog && !IsWindow(settingsWindow));
    }
    result = ok ? 0 : 4;
    DestroyWindow(win);
  } else if (bench) {
    if (testFullscreen)
      result = (testTaskbar ? checkTaskbar() : checkFullscreen()) ? 0 : 8;
    else
      result = testFallback ? (checkStartFallback() ? 0 : 6) : benchmark(indexMs);
    DestroyWindow(win);
  } else {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
      if (preferences::translate(msg))
        continue;
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  if (documents::probe.valid())
    documents::probe.wait();
  for (auto &[k, h] : cache)
    if (h)
      DestroyIcon(h);
  for (auto f : {normal, captionFont, glyph, symbolFont, arrowFont, menuFont})
    DeleteObject(f);
  CoUninitialize();
  return result;
}
