#pragma once
NOTIFYICONDATAW tray{};
UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
bool addTray() {
  if (!tray.hIcon) {
    DWORD pixels[32 * 32]{};
    BYTE mask[128]{};
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++) {
        int dx = max(0, abs(x - 16) - 8), dy = max(0, abs(y - 16) - 8);
        if (dx * dx + dy * dy < 50) {
          bool line = x >= 8 && x <= (y > 19 ? 18 : 24) &&
                      ((y >= 8 && y <= 10) || (y >= 15 && y <= 17) || (y >= 22 && y <= 24));
          pixels[y * 32 + x] = line ? 0xffffffff : 0xff2469c7;
        }
      }
    tray.cbSize = sizeof(tray);
    tray.hWnd = win;
    tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    tray.uCallbackMessage = WM_APP + 6;
    tray.hIcon = CreateIcon(GetModuleHandleW(nullptr), 32, 32, 1, 32, mask, (BYTE *)pixels);
    wcscpy_s(tray.szTip, hot ? L"CoShell  ·  Ctrl + Alt + 空格" : L"CoShell");
  }
  return Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
}
