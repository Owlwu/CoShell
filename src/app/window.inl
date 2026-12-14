#pragma once
void scale(int next);
bool positioning = false;
void position() {
  if (positioning)
    return;
  positioning = true;
  if (panel::active())
    panel::close();
  POINT cursor{};
  if (!appearance::current.primary)
    GetCursorPos(&cursor);
  HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
  MONITORINFO info{sizeof(info)};
  GetMonitorInfoW(monitor, &info);
  UINT dx = GetDpiForWindow(win), dy = dx;
  if (FAILED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dx, &dy)))
    dx = GetDpiForWindow(win);
  auto anchor = integration::anchor(monitor, info);
  int next = fitDpi(anchor.area, dx);
  static int lastHeight = 0;
  if (next != dpi || lastHeight != menuHeight()) {
    scale(next);
    lastHeight = menuHeight();
  }
  RECT r = placement(anchor.area, dx, anchor.detected, anchor.startX);
  SetWindowPos(win, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
               SWP_NOACTIVATE);
  positioning = false;
}
void scale(int next) {
  if (dpi != next) {
    for (auto &[key, ico] : cache)
      if (ico)
        DestroyIcon(ico);
    cache.clear();
  }
  dpi = next;
  for (auto f : {normal, captionFont, glyph, symbolFont, arrowFont, menuFont})
    if (f)
      DeleteObject(f);
  NONCLIENTMETRICSW metrics{sizeof(metrics)};
  menuFont = SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi)
                 ? CreateFontIndirectW(&metrics.lfMenuFont)
                 : nullptr;
  if (!menuFont)
    menuFont = font(12);
  normal = font(13);
  symbolFont = font(16, L"Segoe Fluent Icons");
  arrowFont = font(10, L"Segoe Fluent Icons");
  captionFont = font(12);
  glyph = font(13, L"Segoe Fluent Icons");
  SendMessageW(edit, WM_SETFONT, WPARAM(menuFont), TRUE);
  HDC dc = GetDC(edit);
  auto old = SelectObject(dc, menuFont);
  TEXTMETRICW tm{};
  GetTextMetricsW(dc, &tm);
  SelectObject(dc, old);
  ReleaseDC(edit, dc);
  MoveWindow(edit, px(44), px(menuHeight() - 24) - tm.tmHeight / 2, px(199), tm.tmHeight + 1, TRUE);
  layout();
}
void openMenu(bool fromShellInput = false) {
  auto previous = GetForegroundWindow();
  position();
  // WM_SETTEXT sends EN_CHANGE synchronously. Avoid rebuilding the layout twice.
  if (GetWindowTextLengthW(edit))
    SetWindowTextW(edit, L"");
  else
    change();
  ShowWindow(win, SW_SHOW);
  SetForegroundWindow(win);
  // A hook notification does not itself deliver input to our window.
  // Retry only for an explicit shell activation with unchanged foreground.
  if (fromShellInput && previous && previous != win && GetForegroundWindow() == previous &&
      !IsHungAppWindow(previous)) {
    DWORD source = GetCurrentThreadId(), target = GetWindowThreadProcessId(previous, nullptr);
    if (target && source != target && AttachThreadInput(source, target, TRUE)) {
      SetForegroundWindow(win);
      AttachThreadInput(source, target, FALSE);
    }
  }
  SetFocus(edit);
  integration::reveal();
  documents::requestArrows();
  UpdateWindow(win);
}
void hide() {
  integration::releaseBar();
  ShowWindow(win, SW_HIDE);
}
