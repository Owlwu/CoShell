#pragma once
// Process-lifetime only. Smoke and benchmark modes never install hooks.
namespace integration {
HHOOK keyboard = nullptr, mouse = nullptr;
bool trial = false;
constexpr WPARAM winSource = 2, buttonSource = 3;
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
    if (!(info->flags & LLKHF_INJECTED)) {
      auto key = info->vkCode;
      if (key == VK_LWIN || key == VK_RWIN) {
        if (event == WM_KEYDOWN || event == WM_SYSKEYDOWN) {
          int other = key == VK_LWIN ? VK_RWIN : VK_LWIN;
          tap.down(key, combo() || (GetAsyncKeyState(other) & 0x8000));
        } else if ((event == WM_KEYUP || event == WM_SYSKEYUP) && tap.release(key) && !combo()) {
          // Win is already down here. Queue the mask and matching release
          // together so the shell never sees a bare Win-up before the mask.
          INPUT sequence[3]{};
          for (auto &e : sequence)
            e.type = INPUT_KEYBOARD;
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
Anchor anchor(HMONITOR monitor, const MONITORINFO &info) {
  Anchor result{info.rcWork, 0, false};
  HWND bar = taskbar(monitor);
  RECT bounds{};
  if (!bar || !GetWindowRect(bar, &bounds) || IsRectEmpty(&bounds))
    return result;
  // Some replacement or auto-hidden taskbars do not reserve their full height.
  auto screen = info.rcMonitor;
  if (bounds.right - bounds.left <= bounds.bottom - bounds.top ||
      bounds.top < screen.top + (screen.bottom - screen.top) / 2 || bounds.top >= screen.bottom ||
      bounds.top <= result.area.top)
    return result;
  result.area.bottom = min(result.area.bottom, bounds.top);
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
  APPBARDATA state{sizeof(state)};
  auto bar = taskbar(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST));
  if (!bar || !(SHAppBarMessage(ABM_GETSTATE, &state) & ABS_AUTOHIDE))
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
bool onStart(POINT pt) {
  HWND bar = taskbar(MonitorFromPoint(pt, MONITOR_DEFAULTTONULL));
  RECT bounds{}, r{};
  if (!bar || !GetWindowRect(bar, &bounds) || !PtInRect(&bounds, pt))
    return false;
  HWND button = startButton(bar);
  if (!button || !GetWindowRect(button, &r) || !PtInRect(&r, pt))
    return false;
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
  void report() const {
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    ofstream out(fs::path(exe).parent_path() / L"input-test.txt");
    out << "keyboard " << bool(keyboard) << " mouse " << bool(mouse) << " start_hit " << hit
        << " outside_hit " << outside << " hotkey " << hot << "\nwin " << winCount << " button "
        << buttonCount << " opened " << opened << " closed " << closed << " focused " << focused
        << " lost_focus " << lost << " hidden " << hidden << endl;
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
    if (IsWindowVisible(win)) {
      ++opened;
      SetTimer(win, 9, 300, nullptr);
    } else
      ++closed;
    report();
  }
  void verify() {
    KillTimer(win, 9);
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
    if (!(info->flags & LLMHF_INJECTED)) {
      if (event == WM_LBUTTONDOWN || event == WM_RBUTTONDOWN || event == WM_MBUTTONDOWN ||
          event == WM_MOUSEWHEEL)
        tap.cancel();
      if (event == WM_LBUTTONDOWN && mouse && (trial || appearance::current.startButton) &&
          onStart(info->pt)) {
        armed = true;
        return 1;
      }
      if (event == WM_LBUTTONUP && armed) {
        armed = false;
        if (onStart(info->pt))
          PostMessageW(win, WM_HOTKEY, buttonSource, 0);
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
