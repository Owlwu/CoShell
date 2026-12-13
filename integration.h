#pragma once
// Optional, process-lifetime shell integration. Never installed by diagnostics.
namespace integration {
HHOOK keyboard = nullptr, mouse = nullptr;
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
          if (tap.down(key, combo() || (GetAsyncKeyState(other) & 0x8000))) {
            // Mask the shell's bare modifier action with an unassigned key pair.
            // Real key events, including both Win transitions, always pass through.
            INPUT mask[2]{};
            for (auto &e : mask) {
              e.type = INPUT_KEYBOARD;
              e.ki.wVk = 0xE8;
            }
            mask[1].ki.dwFlags = KEYEVENTF_KEYUP;
            if (SendInput(2, mask, sizeof(INPUT)) != 2)
              tap.cancel();
          }
        } else if (tap.release(key) && !combo())
          PostMessageW(win, WM_HOTKEY, 1, 0);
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
bool foundButton() {
  HWND button = nullptr;
  auto bar = FindWindowW(L"Shell_TrayWnd", nullptr);
  if (bar)
    EnumChildWindows(bar, findStart, LPARAM(&button));
  return button != nullptr;
}
bool onStart(POINT pt) {
  HWND hit = WindowFromPoint(pt);
  for (int i = 0; hit && i < 4; ++i, hit = GetAncestor(hit, GA_PARENT))
    if (startWindow(hit))
      return true;
  return false;
}
bool armed = false;
LRESULT CALLBACK clicks(int code, WPARAM event, LPARAM l) {
  if (code == HC_ACTION) {
    auto info = reinterpret_cast<const MSLLHOOKSTRUCT *>(l);
    if (!(info->flags & LLMHF_INJECTED)) {
      if (event == WM_LBUTTONDOWN || event == WM_RBUTTONDOWN || event == WM_MBUTTONDOWN ||
          event == WM_MOUSEWHEEL)
        tap.cancel();
      if (event == WM_LBUTTONDOWN && mouse && appearance::current.startButton &&
          onStart(info->pt)) {
        armed = true;
        return 1;
      }
      if (event == WM_LBUTTONUP && armed) {
        armed = false;
        if (onStart(info->pt))
          PostMessageW(win, WM_HOTKEY, 1, 0);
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
  if (appearance::current.winKey)
    keyboard = SetWindowsHookExW(WH_KEYBOARD_LL, keys, module, 0);
  if (appearance::current.startButton || keyboard)
    mouse = SetWindowsHookExW(WH_MOUSE_LL, clicks, module, 0);
  if ((appearance::current.winKey && !keyboard) || (appearance::current.startButton && !mouse)) {
    MessageBoxW(nullptr, L"部分入口未能注册，请使用 Ctrl + Alt + 空格。", L"CoShell",
                MB_ICONWARNING);
  }
}
} // namespace integration
