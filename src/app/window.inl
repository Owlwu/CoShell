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
void focusMenu(HWND previous) {
  SetForegroundWindow(win);
  // A hook notification does not itself deliver input to our window.
  // Retry only for an explicit shell activation with unchanged foreground.
  if (previous && previous != win && GetForegroundWindow() == previous &&
      !IsHungAppWindow(previous)) {
    DWORD source = GetCurrentThreadId(), target = GetWindowThreadProcessId(previous, nullptr);
    if (target && source != target && AttachThreadInput(source, target, TRUE)) {
      SetForegroundWindow(win);
      AttachThreadInput(source, target, FALSE);
    }
  }
  if (GetForegroundWindow() == win)
    SetFocus(edit);
}
// A login-started popup can retain an application cloak. Only clear that
// flag on our own launcher, leaving shell/virtual desktop cloaks alone.
bool uncloakMenu() {
  DWORD flags{};
  if (FAILED(DwmGetWindowAttribute(win, DWMWA_CLOAKED, &flags, sizeof(flags))) ||
      !(flags & DWM_CLOAKED_APP))
    return false;
  BOOL cloak = FALSE;
  DwmSetWindowAttribute(win, DWMWA_CLOAK, &cloak, sizeof(cloak));
  return true;
}
struct MenuActivation {
  static constexpr UINT_PTR timer = 14;
  HWND origin{};
  ULONGLONG until{};
  unsigned generation{};
  int retries{};
  void stop() {
    if (origin)
      KillTimer(win, timer);
    origin = nullptr;
  }
  void begin(HWND previous, bool recovering) {
    stop();
    if (!previous || previous == win)
      return;
    if (!recovering && !fullscreen(previous))
      return;
    if (SetTimer(win, timer, 40, nullptr)) {
      origin = previous;
      generation = integration::inputGeneration;
      retries = 2;
      until = GetTickCount64() + 400;
    }
  }
  static bool fullscreen(HWND previous) {
    RECT r{};
    MONITORINFO mi{sizeof(mi)};
    if (previous == GetShellWindow() || !GetWindowRect(previous, &r) ||
        !GetMonitorInfoW(MonitorFromWindow(previous, MONITOR_DEFAULTTONULL), &mi) ||
        r.left > mi.rcMonitor.left || r.top > mi.rcMonitor.top ||
        r.right < mi.rcMonitor.right || r.bottom < mi.rcMonitor.bottom ||
        (GetWindowLongW(previous, GWL_STYLE) & WS_CAPTION) == WS_CAPTION)
      return false;
    return true;
  }
  bool pending() const {
    return origin && !modal && generation == integration::inputGeneration &&
           GetTickCount64() < until;
  }
  bool defer(HWND next) const {
    return pending() && retries && (!next || next == origin);
  }
  void check() {
    if (!origin)
      return;
    HWND front = GetForegroundWindow();
    if (!pending() || !IsWindowVisible(win) || (front && front != win && front != origin)) {
      stop();
      if (!modal && front != win && IsWindowVisible(win))
        hide();
      return;
    }
    if (!front)
      return;
    RECT r{};
    GetWindowRect(win, &r);
    POINT center{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
    bool covered = GetAncestor(WindowFromPoint(center), GA_ROOT) == origin;
    if (front == win && !covered && !integration::cloaked(win)) {
      if (GetFocus() != edit)
        SetFocus(edit);
      if (!IsWindowVisible(portrait::overlay))
        portrait::sync();
      return;
    }
    if (!retries) {
      hide();
      return;
    }
    --retries;
    integration::releaseBar();
    uncloakMenu();
    SetWindowPos(win, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (front == origin)
      focusMenu(origin);
    if (GetForegroundWindow() == win) {
      RedrawWindow(win, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
      integration::reveal();
    }
  }
} menuActivation;
void openMenu(bool fromShellInput = false) {
  auto previous = GetForegroundWindow();
  bool recovering = uncloakMenu();
  position();
  // WM_SETTEXT sends EN_CHANGE synchronously. Avoid rebuilding the layout twice.
  if (GetWindowTextLengthW(edit))
    SetWindowTextW(edit, L"");
  else
    change();
  menuActivation.begin(fromShellInput ? previous : nullptr, recovering);
  ShowWindow(win, SW_SHOW);
  focusMenu(fromShellInput ? previous : nullptr);
  UpdateWindow(win);
  portrait::sync();
  integration::reveal();
  documents::requestArrows();
}
void hide() {
  menuActivation.stop();
  portrait::menuPainted = false;
  portrait::hide();
  integration::releaseBar();
  ShowWindow(win, SW_HIDE);
}
