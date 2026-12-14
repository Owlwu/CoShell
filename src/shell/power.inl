#pragma once
namespace power {
enum Action { Cancel, Shutdown, Switch, SignOut, Lock, Restart, SleepPC };
void menu(places::Popup &popup) {
  auto add = [&](int id, LPCWSTR text, LPCWSTR symbol) {
    AppendMenuW(popup.top, MF_STRING, id, text);
    int side = px(16);
    auto dc = CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), side, -side, 1, 32, BI_RGB};
    void *bits{};
    auto bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap) {
      auto old = SelectObject(dc, bitmap);
      RECT r{0, 0, side, side};
      fill(dc, r, paper);
      SetBkMode(dc, TRANSPARENT);
      label(dc, r, symbol, RGB(0, 0, 0), glyph, true);
      GdiFlush();
      for (int i = 0; i < side * side; ++i) {
        auto &pixel = static_cast<DWORD *>(bits)[i];
        pixel = (255u - GetGValue(pixel)) << 24;
      }
      SelectObject(dc, old);
      MENUITEMINFOW item{sizeof(item)};
      item.fMask = MIIM_BITMAP;
      item.hbmpItem = bitmap;
      SetMenuItemInfoW(popup.top, id, FALSE, &item);
      popup.images.push_back(bitmap);
    }
    DeleteDC(dc);
  };
  add(Switch, L"切换用户(&W)", L"\uE77B");
  add(SignOut, L"退出登录(&I)", L"\uE8D7");
  AppendMenuW(popup.top, MF_SEPARATOR, 0, nullptr);
  add(Lock, L"锁定(&O)", L"\uE72E");
  add(Restart, L"重启(&R)", L"\uE777");
  AppendMenuW(popup.top, MF_SEPARATOR, 0, nullptr);
  add(SleepPC, L"睡眠(&S)", L"\uE708");
}
void show(bool dropdown) {
  if (bench || modal)
    return;
  modal = true;
  int id = Shutdown;
  if (dropdown) {
    places::Popup popup;
    menu(popup);
    POINT at{px(340), px(menuHeight() - 12)};
    ClientToScreen(win, &at);
    id = TrackPopupMenu(popup.top, TPM_RETURNCMD | TPM_BOTTOMALIGN | TPM_LEFTALIGN, at.x, at.y, 0,
                        win, nullptr);
  }
  LPCWSTR prompts[] = {L"",
                       L"确定关机？请先保存工作。",
                       L"确定切换用户？当前会话将断开。",
                       L"确定退出登录？请先保存工作。",
                       L"确定锁定此电脑？",
                       L"确定重新启动计算机？请先保存工作。",
                       L"确定让电脑进入睡眠状态？"};
  if (id >= Shutdown && id <= SleepPC &&
      MessageBoxW(win, prompts[id], L"CoShell", MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) ==
          IDOK) {
    hide();
    bool ok = true;
    switch (id) {
    case Shutdown:
    case Restart: {
      wchar_t sys[MAX_PATH]{};
      if (GetSystemDirectoryW(sys, MAX_PATH))
        run(wstring(sys) + L"\\shutdown.exe", id == Shutdown ? L"/s /t 0" : L"/r /t 0");
      break;
    }
    case Switch:
      ok = WTSDisconnectSession(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, FALSE);
      break;
    case SignOut:
      ok = ExitWindowsEx(EWX_LOGOFF, 0);
      break;
    case Lock:
      ok = LockWorkStation();
      break;
    case SleepPC:
      ok = SetSuspendState(FALSE, FALSE, FALSE);
      break;
    }
    if (!ok)
      MessageBoxW(nullptr, L"系统未能完成此操作。", L"CoShell", MB_ICONWARNING);
  }
  modal = false;
  if (GetForegroundWindow() != win)
    hide();
  else
    SetFocus(edit);
}
} // namespace power
