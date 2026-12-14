#pragma once
// Process-lifetime only. Smoke and benchmark modes never install hooks.
namespace integration {
HHOOK keyboard = nullptr, mouse = nullptr;
bool trial = false;
constexpr WPARAM winSource = 2, buttonSource = 3;
// Remote control software may use injected events. Only the explicit input
// trial opts in. Our own mask/release must never re-enter the gesture logic.
constexpr ULONG_PTR releaseTag = 0x436F536854617055ull;
bool acceptKey(const KBDLLHOOKSTRUCT &event, bool allowRemote) {
  if (!(event.flags & LLKHF_INJECTED))
    return true;
  return allowRemote && event.dwExtraInfo != releaseTag && !(event.flags & LLKHF_LOWER_IL_INJECTED);
}
bool acceptClick(DWORD flags, bool allowRemote) {
  return !(flags & LLMHF_INJECTED) || (allowRemote && !(flags & LLMHF_LOWER_IL_INJECTED));
}
constexpr UINT inputReport = WM_APP + 11;
struct InputCounts {
  unsigned winUps = 0, injectedUps = 0, cancelled = 0, sendFailed = 0;
  unsigned startDown = 0, injectedDown = 0, rejected = 0, releasedOutside = 0;
  void changed() const {
    if (trial)
      PostMessageW(win, inputReport, 0, 0);
  }
} counts;
// A capture utility can inject Escape to dismiss a native popup while
// Ctrl+4 is still held. Cancel our menu directly to avoid invoking Ctrl+Esc.
struct PopupShortcut {
  bool active = false, armed = false;
  DWORD since = 0;
  bool cancelMenu(const KBDLLHOOKSTRUCT &key, bool ctrl, bool foreground) {
    if (!active || (key.flags & LLKHF_UP))
      return false;
    bool cancel = armed && foreground && ctrl && key.vkCode == VK_ESCAPE &&
                  (key.flags & LLKHF_INJECTED) && !(key.flags & LLKHF_LOWER_IL_INJECTED) &&
                  key.time - since <= 500;
    armed = foreground && ctrl && key.vkCode == '4' && !(key.flags & LLKHF_ALTDOWN);
    since = key.time;
    return cancel;
  }
} popupShortcut;
struct Tap {
  DWORD candidate = 0;
  void cancel() { candidate = 0; }
  bool down(DWORD key, bool modifier) {
    if (candidate && candidate != key) {
      cancel();
      return false;
    }
    if (modifier || candidate)
      return false;
    candidate = key;
    return true;
  }
  bool release(DWORD key) {
    bool result = candidate == key;
    cancel();
    return result;
  }
} tap;
bool combo() {
  for (int vk : {VK_SHIFT, VK_CONTROL, VK_MENU, VK_LBUTTON, VK_RBUTTON, VK_MBUTTON})
    if (GetAsyncKeyState(vk) & 0x8000)
      return true;
  return false;
}
LRESULT CALLBACK keys(int code, WPARAM event, LPARAM l) {
  if (code == HC_ACTION) {
    auto info = reinterpret_cast<const KBDLLHOOKSTRUCT *>(l);
    if (popupShortcut.active && !(info->flags & LLKHF_UP) &&
        popupShortcut.cancelMenu(*info, (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0,
                                 GetForegroundWindow() == win) &&
        EndMenu())
      return 1;
    if (acceptKey(*info, trial)) {
      auto key = info->vkCode;
      if (key == VK_LWIN || key == VK_RWIN) {
        if (event == WM_KEYDOWN || event == WM_SYSKEYDOWN) {
          int other = key == VK_LWIN ? VK_RWIN : VK_LWIN;
          tap.down(key, combo() || (GetAsyncKeyState(other) & 0x8000));
        } else if (event == WM_KEYUP || event == WM_SYSKEYUP) {
          if (trial) {
            ++counts.winUps;
            counts.injectedUps += (info->flags & LLKHF_INJECTED) != 0;
          }
          if (!tap.release(key) || combo()) {
            if (trial) {
              ++counts.cancelled;
              counts.changed();
            }
            return CallNextHookEx(nullptr, code, event, l);
          }
          // Win is already down here. Queue the mask and matching release
          // together so the shell never sees a bare Win-up before the mask.
          INPUT sequence[3]{};
          for (auto &e : sequence) {
            e.type = INPUT_KEYBOARD;
            e.ki.dwExtraInfo = releaseTag;
          }
          sequence[0].ki.wVk = sequence[1].ki.wVk = 0xE8;
          sequence[1].ki.dwFlags = KEYEVENTF_KEYUP;
          sequence[2].ki.wVk = WORD(key);
          sequence[2].ki.wScan = WORD(info->scanCode);
          sequence[2].ki.dwFlags = KEYEVENTF_KEYUP | KEYEVENTF_EXTENDEDKEY;
          UINT sent = SendInput(3, sequence, sizeof(INPUT));
          if (sent == 3) {
            PostMessageW(win, WM_HOTKEY, winSource, 0);
            return 1;
          }
          if (trial) {
            ++counts.sendFailed;
            counts.changed();
          }
          // On failure let the original release through.
          if (sent == 1)
            SendInput(1, &sequence[1], sizeof(INPUT));
        }
      } else if (tap.candidate)
        tap.cancel();
    }
  }
  return CallNextHookEx(nullptr, code, event, l);
}
bool classIs(HWND h, LPCWSTR name) {
  wchar_t cls[80]{};
  return GetClassNameW(h, cls, 80) && !wcscmp(cls, name);
}
bool startWindow(HWND child) {
  if (!classIs(child, L"Start"))
    return false;
  HWND root = GetAncestor(child, GA_ROOT);
  if (!classIs(root, L"Shell_TrayWnd") && !classIs(root, L"Shell_SecondaryTrayWnd"))
    return false;
  DWORD shell = 0, owner = 0;
  GetWindowThreadProcessId(GetShellWindow(), &shell);
  GetWindowThreadProcessId(root, &owner);
  return shell && shell == owner;
}
BOOL CALLBACK findStart(HWND h, LPARAM p) {
  if (startWindow(h) && IsWindowVisible(h)) {
    *reinterpret_cast<HWND *>(p) = h;
    return FALSE;
  }
  return TRUE;
}
// Read geometry only. This is independent of both optional input hooks.
HWND taskbar(HMONITOR monitor) {
  for (auto cls : {L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"}) {
    HWND bar = nullptr;
    while ((bar = FindWindowExW(nullptr, bar, cls, nullptr)))
      if (IsWindowVisible(bar) && MonitorFromWindow(bar, MONITOR_DEFAULTTONULL) == monitor)
        return bar;
  }
  return nullptr;
}
HWND startButton(HWND bar) {
  HWND button = nullptr;
  if (bar)
    EnumChildWindows(bar, findStart, LPARAM(&button));
  return button;
}
bool foundButton() { return startButton(FindWindowW(L"Shell_TrayWnd", nullptr)) != nullptr; }
struct Anchor {
  RECT area;
  int startX;
  bool detected;
};
bool autoHide() {
  APPBARDATA state{sizeof(state)};
  return (SHAppBarMessage(ABM_GETSTATE, &state) & ABS_AUTOHIDE) != 0;
}
// A sliding bottom bar can leave only a narrow strip on screen. Reserve the
// final height before revealing it, including monitors with negative origins.
LONG barTop(RECT screen, RECT bar, bool reserve) {
  LONG height = bar.bottom - bar.top;
  if (reserve && bar.bottom > screen.bottom && height > 0 &&
      height < (screen.bottom - screen.top) / 3)
    return screen.bottom - height;
  return bar.top;
}
bool barVisible(RECT screen, RECT bar) {
  return bar.bottom > bar.top && bar.top >= screen.top &&
         screen.bottom - bar.top >= (bar.bottom - bar.top + 1) / 2;
}
Anchor anchor(HMONITOR monitor, const MONITORINFO &info) {
  Anchor result{info.rcWork, 0, false};
  HWND bar = taskbar(monitor);
  RECT bounds{};
  if (!bar || !GetWindowRect(bar, &bounds) || IsRectEmpty(&bounds))
    return result;
  // Some replacement or auto-hidden taskbars do not reserve their full height.
  auto screen = info.rcMonitor;
  auto top = barTop(screen, bounds, (keyboard || mouse) && autoHide());
  if (bounds.right - bounds.left <= bounds.bottom - bounds.top ||
      top < screen.top + (screen.bottom - screen.top) / 2 || top >= screen.bottom ||
      top <= result.area.top)
    return result;
  result.area.bottom = min(result.area.bottom, top);
  RECT button{};
  auto start = startButton(bar);
  if (start && GetWindowRect(start, &button) && !IsRectEmpty(&button)) {
    result.startX = button.left + (button.right - button.left) / 2;
    result.detected = result.startX >= result.area.left && result.startX < result.area.right;
  }
  return result;
}
bool cloaked(HWND window) {
  DWORD value = 0;
  return SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_CLOAKED, &value, sizeof(value))) && value;
}
HWND revealed = nullptr;
void releaseBar() {
  HWND bar = revealed;
  revealed = nullptr;
  if (!bar)
    return;
  if (GetWindow(win, GW_OWNER) == bar)
    SetWindowLongPtrW(win, GWLP_HWNDPARENT, 0);
  if (IsWindow(bar) && GetForegroundWindow() != bar)
    PostMessageW(bar, WM_ACTIVATE, WA_INACTIVE, LPARAM(win));
}
void reveal() {
  if (bench || smoke || !(keyboard || mouse))
    return;
  auto bar = taskbar(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST));
  if (!bar || !autoHide())
    return;
  if (revealed != bar)
    releaseBar();
  // Explorer keeps the auto-hide bar open while its owned popup is active.
  // Detach before hiding, otherwise the bar itself inherits foreground focus.
  if (!GetWindow(win, GW_OWNER))
    SetWindowLongPtrW(win, GWLP_HWNDPARENT, LONG_PTR(bar));
  if (GetWindow(win, GW_OWNER) == bar) {
    revealed = bar;
    PostMessageW(bar, WM_ACTIVATE, WA_ACTIVE, LPARAM(win));
  }
}
bool onStart(POINT pt, bool *inside = nullptr) {
  auto monitor = MonitorFromPoint(pt, MONITOR_DEFAULTTONULL);
  HWND bar = taskbar(monitor);
  RECT bounds{}, r{};
  if (!bar || !GetWindowRect(bar, &bounds) || !PtInRect(&bounds, pt))
    return false;
  MONITORINFO info{sizeof(info)};
  if (bounds.right - bounds.left > bounds.bottom - bounds.top && GetMonitorInfoW(monitor, &info) &&
      !barVisible(info.rcMonitor, bounds))
    return false;
  HWND button = startButton(bar);
  if (!button || !GetWindowRect(button, &r) || !PtInRect(&r, pt))
    return false;
  if (inside)
    *inside = true;
  HWND top = GetAncestor(WindowFromPoint(pt), GA_ROOT);
  if (top == bar)
    return !cloaked(bar);
  // A themed Start button can be a separate Explorer-owned window.
  DWORD owner = 0, shell = 0;
  GetWindowThreadProcessId(top, &owner);
  GetWindowThreadProcessId(bar, &shell);
  RECT overlay{};
  return owner && owner == shell && classIs(top, L"Button") && !cloaked(top) &&
         GetWindowRect(top, &overlay) && EqualRect(&overlay, &r);
}
// Only aggregate launcher activations. Never write input data from a hook.
struct TrialStats {
  unsigned winCount = 0, buttonCount = 0, opened = 0, closed = 0, focused = 0, lost = 0, hidden = 0;
  bool hit = false, outside = false;
  unsigned barShown = 0, barHidden = 0;
  unsigned lateFocused = 0, lateLost = 0, lateHidden = 0;
  void report() const {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    ofstream out(fs::path(exe).parent_path() / L"input-test.txt");
    out << "keyboard " << bool(keyboard) << " mouse " << bool(mouse) << " start_hit " << hit
        << " outside_hit " << outside << " hotkey " << hot << "\nwin " << winCount << " button "
        << buttonCount << " opened " << opened << " closed " << closed << " focused " << focused
        << " lost_focus " << lost << " hidden " << hidden << " bar_shown " << barShown
        << " bar_hidden " << barHidden << "\nwin_up " << counts.winUps << " injected_win_up "
        << counts.injectedUps << " combo_or_cancel " << counts.cancelled << " send_failed "
        << counts.sendFailed << "\nstart_down " << counts.startDown << " injected_start_down "
        << counts.injectedDown << " rejected_target " << counts.rejected << " released_outside "
        << counts.releasedOutside << "\nfocused_1200 " << lateFocused << " lost_1200 " << lateLost
        << " hidden_1200 " << lateHidden << endl;
  }
  void probe() {
    outside = false;
    RECT r{};
    auto button = startButton(FindWindowW(L"Shell_TrayWnd", nullptr));
    hit = button && GetWindowRect(button, &r) && !IsRectEmpty(&r) &&
          onStart({(r.left + r.right) / 2, (r.top + r.bottom) / 2});
    if (hit)
      outside = onStart({r.left - 1, (r.top + r.bottom) / 2}) ||
                onStart({r.right, (r.top + r.bottom) / 2});
  }
  void begin() {
    probe();
    report();
  }
  void record(WPARAM source) {
    if (!trial || (source != winSource && source != buttonSource))
      return;
    ++(source == winSource ? winCount : buttonCount);
    KillTimer(win, 9);
    KillTimer(win, 11);
    if (IsWindowVisible(win)) {
      ++opened;
      SetTimer(win, 9, 300, nullptr);
      SetTimer(win, 11, 1200, nullptr);
    } else
      ++closed;
    report();
  }
  void verifyLater() {
    KillTimer(win, 11);
    if (!IsWindowVisible(win))
      ++lateHidden;
    else if (GetForegroundWindow() == win && GetFocus() == edit)
      ++lateFocused;
    else
      ++lateLost;
    report();
  }
  void verify() {
    KillTimer(win, 9);
    auto monitor = MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST);
    auto bar = taskbar(monitor);
    MONITORINFO info{sizeof(info)};
    RECT bounds{};
    if (bar && GetMonitorInfoW(monitor, &info) && GetWindowRect(bar, &bounds) && !cloaked(bar) &&
        barVisible(info.rcMonitor, bounds))
      ++barShown;
    else
      ++barHidden;
    probe();
    if (!IsWindowVisible(win))
      ++hidden;
    else if (GetForegroundWindow() == win && GetFocus() == edit)
      ++focused;
    else
      ++lost;
    report();
  }
} stats;
bool armed = false;
LRESULT CALLBACK clicks(int code, WPARAM event, LPARAM l) {
  if (code == HC_ACTION) {
    auto info = reinterpret_cast<const MSLLHOOKSTRUCT *>(l);
    if (acceptClick(info->flags, trial)) {
      if (event == WM_LBUTTONDOWN || event == WM_RBUTTONDOWN || event == WM_MBUTTONDOWN ||
          event == WM_MOUSEWHEEL)
        tap.cancel();
      if (event == WM_LBUTTONDOWN && mouse && (trial || appearance::current.startButton)) {
        bool inside = false;
        armed = onStart(info->pt, &inside);
        if (trial && inside) {
          ++counts.startDown;
          counts.injectedDown += (info->flags & LLMHF_INJECTED) != 0;
          counts.rejected += !armed;
          counts.changed();
        }
        if (armed)
          return 1;
      }
      if (event == WM_LBUTTONUP && armed) {
        armed = false;
        if (onStart(info->pt))
          PostMessageW(win, WM_HOTKEY, buttonSource, 0);
        else if (trial) {
          ++counts.releasedOutside;
          counts.changed();
        }
        return 1;
      }
    }
  }
  return CallNextHookEx(nullptr, code, event, l);
}
void stop() {
  if (mouse)
    UnhookWindowsHookEx(mouse);
  if (keyboard)
    UnhookWindowsHookEx(keyboard);
  keyboard = mouse = nullptr;
  tap.cancel();
  popupShortcut = {};
  armed = false;
}
void apply() {
  stop();
  if (bench || smoke)
    return;
  auto module = GetModuleHandleW(nullptr);
  if (trial || appearance::current.winKey)
    keyboard = SetWindowsHookExW(WH_KEYBOARD_LL, keys, module, 0);
  if (trial || appearance::current.startButton || keyboard)
    mouse = SetWindowsHookExW(WH_MOUSE_LL, clicks, module, 0);
  if (trial && (!keyboard || !mouse)) {
    stop();
    return;
  }
  if ((appearance::current.winKey && !keyboard) || (appearance::current.startButton && !mouse)) {
    MessageBoxW(nullptr, L"部分入口未能注册，请使用 Ctrl + Alt + 空格。", L"CoShell",
                MB_ICONWARNING);
  }
}
} // namespace integration
