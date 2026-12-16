// In-process diagnostic mode. No launch actions or global input synthesis.
void pump() {
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
}
// Opt-in live Explorer test. Do not move the pointer or change auto-hide.
bool checkTaskbar() {
  ofstream trace(fs::path(startup::executable()).parent_path() / "taskbar-test.txt");
  ShowWindow(win, SW_HIDE);
  if (!integration::autoHide())
    return false;
  for (bool fullscreen : {false, true}) {
    MONITORINFO mi{sizeof(mi)};
    POINT pt{};
    GetCursorPos(&pt);
    if (!GetMonitorInfoW(MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY), &mi))
      return false;
    auto r = mi.rcMonitor;
    auto app = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_LAYERED, L"STATIC", L"CoShell test",
                               WS_POPUP | SS_GRAYRECT, r.left, r.top,
                               fullscreen ? r.right - r.left : 80, fullscreen ? r.bottom - r.top : 80,
                               nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!app)
      return false;
    SetLayeredWindowAttributes(app, 0, 1, LWA_ALPHA);
    ShowWindow(app, SW_SHOW);
    SetForegroundWindow(app);
    bool ok = GetForegroundWindow() == app;
    if (ok) {
      // A login-started launcher can still be app-cloaked on its first show.
      BOOL cloak = TRUE;
      ok &= SUCCEEDED(DwmSetWindowAttribute(win, DWMWA_CLOAK, &cloak, sizeof(cloak))) &&
            integration::cloaked(win);
      SendMessageW(win, WM_HOTKEY, integration::winSource, 0);
      trace << "open " << ok << " armed " << (menuActivation.origin == app)
            << " visible " << IsWindowVisible(win) << " cloak " << integration::cloaked(win) << endl;
      if (!fullscreen) {
        // Reproduce a transient return to the ordinary app on remote login.
        Sleep(18);
        SetForegroundWindow(app);
        ok &= GetForegroundWindow() == app && IsWindowVisible(win);
        Sleep(50);
        pump();
        ok &= GetForegroundWindow() == win && menuActivation.retries < 2;
        trace << "recovered " << ok << " retries_left " << menuActivation.retries
              << " foreground " << (GetForegroundWindow() == win) << endl;
      }
      integration::revealAutoHideBar();
      auto bar = integration::revealed;
      auto shown = [&]() {
        RECT bounds{};
        return bar && IsWindowVisible(bar) && !integration::cloaked(bar) &&
               GetWindowRect(bar, &bounds) && integration::barVisible(r, bounds);
      };
      auto start = GetTickCount64();
      while (ok && GetTickCount64() - start < 3000) {
        pump();
        if (GetTickCount64() - start > 500)
          ok = integration::revealed == bar && IsWindowVisible(win) && !integration::cloaked(win) &&
               GetForegroundWindow() == win && GetFocus() == edit && portrait::menuPainted && shown();
        Sleep(15);
      }
      hide();
      ok &= !integration::revealed && !GetWindow(win, GW_OWNER);
      SetForegroundWindow(app);
      start = GetTickCount64();
      while (ok && shown() && GetTickCount64() - start < 3000) {
        pump();
        Sleep(15);
      }
      ok &= !shown();
    }
    DestroyWindow(app);
    if (!ok)
      return false;
  }
  return true;
}
// Opt-in foreground test. Use a near-transparent fullscreen window instead
// of controlling a game or generating any keyboard/mouse input.
bool checkFullscreen() {
  MONITORINFO mi{sizeof(mi)};
  POINT cursor{};
  GetCursorPos(&cursor);
  if (!GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &mi))
    return false;
  RECT r = mi.rcMonitor;
  HWND game = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_LAYERED, L"STATIC", L"CoShell test",
                              WS_POPUP | SS_GRAYRECT, r.left, r.top, r.right - r.left,
                              r.bottom - r.top, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!game)
    return false;
  auto wait = [](DWORD ms) {
    auto start = GetTickCount64();
    while (GetTickCount64() - start < ms) {
      pump();
      Sleep(4);
    }
  };
  ShowWindow(win, SW_HIDE);
  SetLayeredWindowAttributes(game, 0, 1, LWA_ALPHA);
  ShowWindow(game, SW_SHOW);
  SetForegroundWindow(game);
  wait(60);
  bool ok = GetForegroundWindow() == game;
  if (ok) {
    SendMessageW(win, WM_HOTKEY, integration::winSource, 0);
    ok &= menuActivation.defer(game) && !menuActivation.defer(GetShellWindow());
    SetForegroundWindow(game);
    ok &= GetForegroundWindow() == game && !IsWindowVisible(portrait::overlay);
    wait(150);
    GetWindowRect(win, &r);
    POINT center{(r.left + r.right) / 2, (r.top + r.bottom) / 2};
    ok &= GetForegroundWindow() == win && GetFocus() == edit && portrait::menuPainted &&
          GetAncestor(WindowFromPoint(center), GA_ROOT) == win && menuActivation.retries < 2;
    SetWindowPos(game, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    wait(110);
    ok &= GetAncestor(WindowFromPoint(center), GA_ROOT) == win;
    ++integration::inputGeneration;
    ok &= !menuActivation.defer(game);
    SetForegroundWindow(game);
    wait(100);
    ok &= !IsWindowVisible(win) && !IsWindowVisible(portrait::overlay) && !menuActivation.origin;
  }
  hide();
  DestroyWindow(game);
  return ok;
}
// Opt-in desktop test. Exercise the real Start UI without sending global keys.
bool checkStartFallback() {
  auto owner = CreateWindowW(L"STATIC", L"CoShell test", WS_POPUP, 10, 10, 12, 12, nullptr,
                             nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!owner)
    return false;
  ShowWindow(owner, SW_SHOW);
  SetForegroundWindow(owner);
  pump();
  auto &pending = integration::fallback;
  pending.begin();
  bool ok = pending.deadline && !pending.poll();
  pending.cancel();
  ok &= !pending.poll() && !pending.deadline && !pending.closing;
  pending.begin();
  pending.deadline = GetTickCount64();
  ok &= !pending.poll() && !pending.deadline;
  pending.begin();
  if (ok && pending.deadline && !integration::nativeStart(GetForegroundWindow())) {
    DefWindowProcW(owner, WM_SYSCOMMAND, SC_TASKLIST, 0);
    auto start = GetTickCount64();
    while (GetTickCount64() - start < 1500) {
      pump();
      Sleep(5);
    }
    ok = !pending.deadline && IsWindowVisible(win) && GetForegroundWindow() == win &&
         GetFocus() == edit;
  } else
    ok = false;
  pending.cancel();
  DestroyWindow(owner);
  return ok;
}
double ticks(FILETIME f) {
  return (double(f.dwHighDateTime) * 4294967296. + f.dwLowDateTime) / 10000.;
}
double timesMs(bool age = false) {
  FILETIME c, e, k, u, n;
  GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
  GetSystemTimePreciseAsFileTime(&n);
  return age ? ticks(n) - ticks(c) : ticks(k) + ticks(u);
}
void snapshot(fs::path path) {
  int w = px(panel::width), h = px(menuHeight());
  HDC out = GetDC(win), dc = CreateCompatibleDC(out);
  BITMAPINFO bi{};
  auto &b = bi.bmiHeader;
  b.biSize = sizeof(b);
  b.biWidth = w;
  b.biHeight = -h;
  b.biPlanes = 1;
  b.biBitCount = 32;
  b.biSizeImage = w * h * 4;
  void *bits = nullptr;
  auto bmp = CreateDIBSection(out, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
  auto old = SelectObject(dc, bmp);
  draw(dc);
  RECT field{};
  GetWindowRect(edit, &field);
  MapWindowPoints(nullptr, win, reinterpret_cast<POINT *>(&field), 2);
  auto origin = SetViewportOrgEx(dc, field.left, field.top, nullptr);
  if (origin)
    SendMessageW(edit, WM_PRINTCLIENT, WPARAM(dc), PRF_CLIENT);
  GdiFlush();
  BITMAPFILEHEADER hdr{};
  hdr.bfType = 0x4D42;
  hdr.bfOffBits = sizeof(hdr) + sizeof(b);
  hdr.bfSize = hdr.bfOffBits + b.biSizeImage;
  ofstream f(path, ios::binary);
  f.write((char *)&hdr, sizeof(hdr));
  f.write((char *)&b, sizeof(b));
  f.write((char *)bits, b.biSizeImage);
  SelectObject(dc, old);
  DeleteObject(bmp);
  DeleteDC(dc);
  ReleaseDC(win, out);
}
// Check antialiased strokes in the right column and both margins over black and white.
bool checkTransparency(ostream &log) {
  if (!appearance::active)
    return true;
  UpdateWindow(win);
  int edges = 0;
  DWORD backgroundAlpha = (appearance::current.opacity * 255 + 50) / 100;
  for (int y = px(52); y < px(contentBottom()) && y < inkMask.height; ++y)
    for (int x = px(293); x < inkMask.width; ++x) {
      int i = y * inkMask.width + x;
      DWORD alpha = surface.bits[i] >> 24;
      if (inkMask.bits[i] && alpha > backgroundAlpha && alpha < 255)
        ++edges;
    }
  log << "right_column_antialiased_pixels " << edges << endl;
  if (!edges)
    return false;
  RECT r{};
  GetWindowRect(win, &r);
  int samples[2][2]{};
  for (int i = 0; i < 2; ++i) {
    auto backing = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST, L"STATIC",
                                   L"", WS_POPUP | (i ? SS_WHITERECT : SS_BLACKRECT), r.left, r.top,
                                   r.right - r.left, r.bottom - r.top, nullptr, nullptr,
                                   GetModuleHandleW(nullptr), nullptr);
    if (!backing)
      return false;
    SetWindowPos(backing, win, 0, 0, 0, 0,
                 SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    UpdateWindow(backing);
    UpdateWindow(win);
    DwmFlush();
    Sleep(300);
    DwmFlush();
    auto dc = GetDC(nullptr);
    for (int j = 0; j < 2; ++j) {
      auto color = GetPixel(dc, r.left + px(j ? 263 : 4), r.top + px(373));
      samples[i][j] = GetRValue(color);
    }
    ReleaseDC(nullptr, dc);
    DestroyWindow(backing);
  }
  log << "clear_background left " << samples[0][0] << " " << samples[1][0] << " right "
      << samples[0][1] << " " << samples[1][1] << endl;
  return samples[1][0] > samples[0][0] + 25 && samples[1][1] > samples[0][1] + 25;
}
// Exercise settings in a private temporary file and render every mode on the same popup.
bool checkProfileOwnership() {
  wchar_t dir[MAX_PATH]{}, name[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"csp", 0, name))
    return false;
  bool ok = !installed::writeFile(name, "foreign", true) && DeleteFileW(name) &&
            installed::writeFile(name, "abc", true);
  string hash;
  ifstream(installed::stamp(name)) >> hash;
  ok &= hash == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" &&
        installed::writeFile(name, "", true) && installed::writeFile(name, "new", true);
  ofstream(name, ios::binary) << "edited";
  ok &= !installed::writeFile(name, "replacement", true);
  DeleteFileW(name);
  return ok;
}
bool checkStartup() {
  wchar_t dir[MAX_PATH]{}, tmp[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"csl", 0, tmp))
    return false;
  fs::path path = wstring(tmp) + L".lnk";
  if (!MoveFileW(tmp, path.c_str())) {
    DeleteFileW(tmp);
    return false;
  }
  using namespace startup;
  bool ok = inspect(path) == State::conflict && !save(path, false) && DeleteFileW(path.c_str()) &&
            inspect(path) == State::off && save(path, true) && inspect(path) == State::current &&
            save(path, true) && save(path, false) && inspect(path) == State::off;
  DeleteFileW(path.c_str());
  return ok;
}
bool checkAppearance(ostream &log) {
  using appearance::Options;
  wchar_t dir[MAX_PATH]{}, tmp[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"cst", 0, tmp))
    return false;
  auto old = appearance::current;
  bool ok = appearance::read(tmp) == Options{};
  SetWindowTextW(edit, L"kzmb");
  for (auto opt : {Options{base, 100, false}, Options{paper, 60, true},
                   Options{RGB(218, 237, 253), 70, true}, Options{RGB(20, 15, 30), 90, true},
                   Options{base, 43, false}, Options{base, 40, false}, Options{}}) {
    ok &= appearance::save(tmp, opt) && appearance::read(tmp) == opt;
    appearance::current = opt;
    appearance::apply();
    UpdateWindow(win);
    DwmFlush();
    HDC dc = GetDC(win);
    auto pane = GetPixel(dc, px(170), px(150));
    auto outer = GetPixel(dc, px(254), px(438));
    ReleaseDC(win, dc);
    bool pass = pane == paper && outer != CLR_INVALID;
    if (opt.opacity == 100)
      pass &= !appearance::active && outer == appearance::footer(opt.tint);
    if (appearance::active) {
      auto buffer = vector<DWORD>(px(W) * px(menuHeight()), 0xffffff);
      appearance::composite(buffer.data(), px(W), px(menuHeight()), false, nullptr);
      pass &= buffer[px(150) * px(W) + px(170)] == 0xffffffff;
      auto tint = appearance::surface();
      buffer.assign(buffer.size(), RGB(GetBValue(tint), GetGValue(tint), GetRValue(tint)));
      auto foot = appearance::footer(tint);
      fill(buffer.begin() + px(417) * px(W), buffer.end(),
           RGB(GetBValue(foot), GetGValue(foot), GetRValue(foot)));
      vector<DWORD> mask(buffer.size());
      mask[1] = RGB(0, 128, 255);
      mask[2] = 0xffffff;
      appearance::composite(buffer.data(), px(W), px(menuHeight()), true, mask.data());
      auto alpha = [&](int x, int y) { return int(buffer[px(y) * px(W) + px(x)] >> 24); };
      int expected = (opt.opacity * 255 + 50) / 100;
      pass &= (buffer[1] >> 24) == DWORD((255 * 128 + expected * 127 + 127) / 255) &&
              buffer[2] == (0xff000000 | RGB(GetBValue(ink), (ink >> 8) & 255, ink & 255));
      pass &= alpha(100, 150) == expected && alpha(320, 150) == expected && alpha(55, 440) == 255 &&
              alpha(260, 440) == expected;
    }
    log << "theme opacity " << opt.opacity << " active " << appearance::active << " outer_bgr "
        << hex << outer << " pane_bgr " << pane << dec << " pass " << pass << endl;
    ok &= pass;
  }
  SetWindowTextW(edit, L"");
  appearance::current = Options{base, 60, false};
  appearance::apply();
  ok &= checkTransparency(log);
  DeleteFileW(tmp);
  appearance::current = old;
  appearance::apply();
  SetWindowTextW(edit, L"");
  UpdateWindow(win);
  return ok;
}
bool checkSearch() {
  vector<Item> test = {{L"重庆银行", L""},           {L"网易云音乐", L""}, {L"网易云音乐助手", L""},
                       {L"Visual Studio Code", L""}, {L"QQ音乐", L""},     {L"绿茶", L""}};
  for (auto &a : test)
    search::prepare(a);
  auto first = [&](wstring q, int expected) {
    auto r = search::top(test, search::compact(q), 4);
    return !r.empty() && r[0].item == &test[expected];
  };
  return first(L"CQYH", 0) && first(L"chong qing yin hang", 0) && first(L"wyyyy", 1) &&
         first(L"wangyiyunyinyue", 1) && first(L"网易云音乐", 1) && first(L"VSC", 3) &&
         first(L"qqyy", 4) && first(L"lvcha", 5) && first(L"lücha", 5);
}
// Sample only our own edit control after desktop composition. GDI snapshots
// of the parent cannot detect an invisible cue or invisible typed text.
bool visibleInput() {
  UpdateWindow(win);
  UpdateWindow(edit);
  DwmFlush();
  RECT r{};
  GetWindowRect(edit, &r);
  int w = min(px(100), int(r.right - r.left)), h = r.bottom - r.top;
  HDC screen = GetDC(nullptr), dc = CreateCompatibleDC(screen);
  auto image = CreateCompatibleBitmap(screen, w, h);
  auto old = SelectObject(dc, image);
  int dark = 0;
  if (BitBlt(dc, 0, 0, w, h, screen, r.left, r.top, SRCCOPY | CAPTUREBLT))
    for (int y = 0; y < h; ++y)
      for (int x = px(4); x < w; ++x)
        dark += GetGValue(GetPixel(dc, x, y)) < 190;
  SelectObject(dc, old);
  DeleteObject(image);
  DeleteDC(dc);
  ReleaseDC(nullptr, screen);
  return dark > px(12);
}
bool checkToolsRow() {
  int i = hit(MAKELPARAM(px(276), px(401)));
  if (i < 0 || rows[i].action != Tools || hit(MAKELPARAM(px(308), px(401))) != i ||
      hit(MAKELPARAM(px(388), px(440))) >= 0)
    return false;
  RECT overlap{};
  for (const auto &row : rows)
    if (&row != &rows[i] && IntersectRect(&overlap, &row.r, &rows[i].r))
      return false;
  return true;
}
bool checkHome(ostream &log) {
  bool geometry = !keyboardSelection && checkToolsRow();
  SendMessageW(edit, WM_KEYDOWN, VK_UP, 0);
  geometry &= rows[sel].action == Tools;
  keyboardSelection = false;
  sel = 0;
  places::Popup powerItems;
  power::menu(powerItems);
  geometry &= GetMenuItemCount(powerItems.top) == 7 &&
              GetMenuItemID(powerItems.top, 0) == power::Switch &&
              GetMenuItemID(powerItems.top, 6) == power::SleepPC;
  for (auto [x, action] : {pair{288, Power}, pair{329, PowerMenu}}) {
    int i = hit(MAKELPARAM(px(x), px(440)));
    geometry &= i >= 0 && rows[i].action == action;
  }
  for (int i = 0; i < int(pins::entries.size()); ++i) {
    auto r = rows[i].r;
    geometry &= r.top == px(7 + 38 * i) && r.bottom <= px(388) &&
                hit(MAKELPARAM(px(26), px(26 + 38 * i))) == i;
  }
  for (auto &row : rows)
    if (row.action == Place)
      geometry &= row.r.top >= px(52) && row.r.bottom < px(416);
  bool cue = visibleInput();
  bool portraitShown = IsWindowVisible(portrait::overlay);
  SendMessageW(edit, WM_KEYDOWN, VK_DOWN, 0);
  bool first = keyboardSelection && sel == 0;
  SetWindowTextW(edit, L"kzmb");
  bool text = checkToolsRow() && visibleInput() && !IsWindowVisible(portrait::overlay);
  SetWindowTextW(edit, L"");
  bool reset = visibleInput() && !keyboardSelection &&
               bool(IsWindowVisible(portrait::overlay)) == portraitShown;
  log << "home_geometry " << geometry << " first_down " << first << " portrait " << portraitShown
      << " cue_visible " << cue << " text_visible " << text << " clear_restored " << reset << endl;
  return geometry && first && cue && text && reset;
}
// Use the supplied reference order in memory only, never write the user's pins.
void referenceHome(const fs::path &dir, ostream &log) {
  auto original = move(pins::entries);
  pins::entries.clear();
  auto available = places::available;
  for (auto name :
       {L"Armoury Crate", L"VMware Workstation Pro", L"WebStorm", L"IntelliJ IDEA", L"PyCharm",
        L"VLC media player", L"DeepSeek Harness", L"ChatGPT", L"LX Music"}) {
    auto found = find_if(apps.begin(), apps.end(),
                         [name](auto &a) { return !_wcsicmp(a.name.c_str(), name); });
    if (found != apps.end())
      pins::entries.push_back(*found);
  }
  documents::requestArrows(true);
  if (documents::probe.valid()) {
    documents::probe.wait();
    documents::collectArrows();
  }
  refresh();
  UpdateWindow(win);
  DwmFlush();
  snapshot(dir / "reference.bmp");
  log << "reference_slots " << pins::entries.size() << " arrows "
      << count_if(places::available.begin(), places::available.end(),
                  [](auto &entry) { return entry.second != 0; })
      << endl;
  pins::entries = move(original);
  places::available = move(available);
  refresh();
}
bool checkPlacement(ostream &log) {
  RECT areas[] = {{0, 0, 2560, 1392},
                  {-1920, 0, 0, 1040},
                  {1920, -400, 3000, 1480},
                  {0, -768, 1366, -48},
                  {-460, -640, 0, 0}};
  for (RECT area : areas)
    for (int target : {96, 120, 144, 168, 192, 240}) {
      for (int x : {int(area.left), int(area.right) - 1, int(area.left + area.right) / 2}) {
        auto aligned = placement(area, target, true, x);
        if (aligned.left < area.left || aligned.right > area.right ||
            aligned.bottom > area.bottom || aligned.top < area.top)
          return false;
      }
      auto r = placement(area, target);
      if (r.left < area.left || r.top < area.top || r.right > area.right ||
          r.bottom > area.bottom || r.bottom <= r.top || r.right <= r.left ||
          abs((r.left - area.left) - (area.right - r.right)) > 1)
        return false;
    }
  RECT actual{};
  GetWindowRect(win, &actual);
  MONITORINFO info{sizeof(info)};
  if (!GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &info))
    return false;
  auto anchor = integration::anchor(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), info);
  auto expected = placement(anchor.area, GetDpiForWindow(win), anchor.detected, anchor.startX);
  log << "taskbar_anchor " << anchor.detected << " start_x " << anchor.startX << " menu_left "
      << actual.left << " menu_bottom " << actual.bottom << " work_bottom " << anchor.area.bottom
      << " gap_px " << anchor.area.bottom - actual.bottom << endl;
  return EqualRect(&actual, &expected) != FALSE;
}
bool rapidSearch() {
  SetWindowTextW(edit, L"abc");
  EVERYTHING_IPC_LISTW empty{};
  COPYDATASTRUCT reply{serial, sizeof(empty), &empty};
  SetWindowTextW(edit, L"kzmb");
  waiting = true;
  bool ok = !receive(&reply) && waiting && query == L"kzmb" && rows[sel].item.name == L"控制面板";
  SendMessageW(edit, WM_KEYDOWN, VK_UP, 0);
  ok &= rows[sel].action == More;
  SendMessageW(edit, WM_KEYDOWN, VK_DOWN, 0);
  ok &= rows[sel].item.name == L"控制面板";
  reply.dwData = serial;
  ok &= receive(&reply) && !waiting && rows[sel].item.name == L"控制面板";
  SetWindowTextW(edit, L"");
  return ok && !receive(&reply) && query.empty();
}
// Exercise the same modeless window as the menu with a private options file.
bool checkPreferences() {
  wchar_t dir[MAX_PATH]{}, file[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"csp", 0, file))
    return false;
  auto original = appearance::current;
  auto saved = appearance::path;
  appearance::path = file;
  auto test = [](int button) {
    if (!preferences::present())
      return false;
    HWND h = preferences::dialog;
    auto click = [h](int id) { SendDlgItemMessageW(h, id, BM_CLICK, 0, 0); };
    auto selectRows = [h](int n) {
      SendDlgItemMessageW(h, 131, CB_SETCURSEL, n - pins::minRows, 0);
      SendMessageW(h, WM_COMMAND, MAKEWPARAM(131, CBN_SELCHANGE), LPARAM(GetDlgItem(h, 131)));
    };
    selectRows(5);
    click(126);
    click(128);
    click(134);
    bool adminChecked = preferences::pending.admin;
    click(120);
    bool ok = adminChecked && preferences::pending == appearance::Options{} && startup::shortcut().empty() &&
              !IsWindowEnabled(GetDlgItem(h, 132));
    click(134);
    for (int i = 126; i <= 130; ++i)
      click(i);
    ok &= SendDlgItemMessageW(h, 131, CB_GETCURSEL, 0, 0) == 10 - pins::minRows;
    selectRows(14);
    ok &= preferences::pending.homeRows == 14;
    auto draft = preferences::pending;
    ok &= !draft.avatar && !draft.placeIcons && draft.largePrograms && draft.largeSearch &&
          !draft.modernFolder && !draft.winKey && !draft.startButton;
    ShowWindow(h, SW_MINIMIZE);
    ok &= preferences::present() && preferences::dialog == h && !IsIconic(h) &&
          preferences::pending == draft;
    click(button);
    return ok && !preferences::dialog && !IsWindow(h);
  };
  bool ok = test(IDCANCEL) && appearance::current == original && fs::file_size(file) == 0;
  ok &= test(IDOK) && appearance::read(file) == appearance::current &&
        appearance::current.homeRows == 14 && appearance::current.largePrograms &&
        !appearance::current.modernFolder && appearance::current.admin;
  appearance::current = original;
  appearance::path = saved;
  DeleteFileW(file);
  return ok;
}
bool checkHomeRows(const fs::path &dir) {
  if (apps.size() < pins::maxRows)
    return false;
  auto saved = appearance::current;
  auto original = move(pins::entries);
  auto oldFile = pins::file;
  wchar_t temp[MAX_PATH]{}, file[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, temp) || !GetTempFileNameW(temp, L"csr", 0, file)) {
    pins::entries = move(original);
    return false;
  }
  pins::file = file;
  bool ok = pins::save(vector<Item>(apps.begin(), apps.begin() + pins::maxRows));
  for (int n = pins::minRows; n <= pins::maxRows; ++n) {
    appearance::current.homeRows = n;
    pins::load();
    openMenu();
    RECT client{}, field{};
    GetClientRect(win, &client);
    GetWindowRect(edit, &field);
    MapWindowPoints(nullptr, win, reinterpret_cast<POINT *>(&field), 2);
    ok &= client.bottom == px(84 + 38 * n) && pins::entries.size() == pins::maxRows &&
          homeSlot(n - 1) && !homeSlot(n) && rows[n - 1].item.path == apps[n - 1].path &&
          field.top >= px(menuHeight() - 47) && field.bottom < client.bottom;
    if (n == pins::minRows) {
      ok &= pins::moveItem(0, 1) && pins::moveItem(1, 0);
      pins::load();
      ok &= pins::entries.size() == pins::maxRows &&
            pins::entries.back().path == apps[pins::maxRows - 1].path;
    }
    auto valid = [] {
      int tool = hit(MAKELPARAM(px(276), px(contentBottom() + 13)));
      if (tool < 0 || rows[tool].action != Tools)
        return false;
      for (auto &r : rows)
        if ((r.action == Place || r.action == Launch || r.action == ProgramFolder ||
             r.action < 0) &&
            r.r.bottom > px(contentBottom()))
          return false;
      return true;
    };
    ok &= valid();
    if (n == 5 || n == 14)
      snapshot(dir / (L"home-" + to_wstring(n) + L".bmp"));
    places::expanded = all = true;
    page = (pins::maxRows - 1) / n;
    refresh();
    ok &= valid() && rows.front().item.path == apps[page * n].path;
    places::resetView();
    page = 0;
    all = true;
    refresh();
    ok &= valid() && programs::count == (contentBottom() - 14) / 22;
    appearance::current.largeSearch = true;
    SetWindowTextW(edit, L"a");
    ok &= valid();
    SetWindowTextW(edit, L"");
    RECT area{0, 0, 1280, 720};
    auto r = placement(area, 192);
    ok &= r.top >= 0 && r.bottom <= area.bottom;
  }
  ofstream(file) << "255 70 0 1 1 1 1 0 0 0 1 1 0 0 1";
  auto legacy = appearance::read(file);
  ok &= legacy.opacity == 70 && legacy.homeRows == pins::defaultRows;
  ofstream(file, ios::app) << " 999";
  ok &= appearance::read(file) == legacy;
  pins::file = oldFile;
  DeleteFileW(file);
  pins::entries = move(original);
  appearance::current = saved;
  openMenu();
  return ok;
}
bool checkOptions() {
  auto old = appearance::current;
  appearance::current.files = false;
  SetWindowTextW(edit, L"kzmb");
  bool offline = !online && !waiting && rows[sel].item.name == L"控制面板";
  SetWindowTextW(edit, L"jsq");
  offline &= !online && !waiting && rows[sel].item.name == L"计算器";
  appearance::current.settings = false;
  appearance::current.pinyin = false;
  appearance::current.boost = false;
  appearance::current.primary = true;
  appearance::current.modernFolder = false;
  appearance::current.avatar = appearance::current.placeIcons = false;
  appearance::current.largeSearch = appearance::current.largePrograms = true;
  appearance::current.winKey = true;
  appearance::current.startButton = true;
  SetWindowTextW(edit, L"kzmb");
  bool ok = offline && !online && !waiting &&
            none_of(rows.begin(), rows.end(), [](const Row &r) { return r.item.type == 1; });
  SetWindowTextW(edit, L"");
  UpdateWindow(win);
  ok &= !IsWindowVisible(portrait::overlay);
  all = true;
  refresh();
  ok &= programs::count == 11 && programs::height == 34;
  ok &= none_of(programs::entries.begin(), programs::entries.end(),
                [](auto &e) { return e.item.path == L":modern"; });
  if (programs::entries.size() >= 11)
    ok &= rows[10].r.bottom == px(383);
  SetWindowTextW(edit, L"a");
  for (auto &r : rows)
    if (r.action == Launch)
      ok &= r.r.bottom <= px(388) && r.r.bottom - r.r.top >= px(34) - 1;
  auto hits = search::top(settings, L"kzmb", 2);
  ok &= hits.empty();
  wchar_t dir[MAX_PATH]{}, file[MAX_PATH]{};
  if (GetTempPathW(MAX_PATH, dir) && GetTempFileNameW(dir, L"cfg", 0, file)) {
    ok &= appearance::save(file, appearance::current) &&
          appearance::read(file) == appearance::current;
    {
      ofstream legacy(file);
      legacy << "123 80 1\n";
    }
    auto data = appearance::read(file);
    ok &= data.tint == 123 && data.files && data.settings && data.pinyin && !data.primary;
    DeleteFileW(file);
  } else
    ok = false;
  appearance::current = old;
  SetWindowTextW(edit, L"");
  return ok;
}
bool checkLibrary() {
  wchar_t dir[MAX_PATH]{}, tmp[MAX_PATH]{}, fixture[MAX_PATH]{}, exe[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"csl", 0, tmp))
    return false;
  if (!GetTempFileNameW(dir, L"csf", 0, fixture)) {
    DeleteFileW(tmp);
    return false;
  }
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  auto oldFile = library::file, oldPins = pins::file;
  auto oldRecords = move(library::records);
  auto entries = move(pins::entries);
  auto previous = move(apps);
  library::file = tmp;
  pins::file = fixture;
  library::records.clear();
  pins::entries.clear();
  apps.clear();
  Item item{};
  bool ok = library::importPath(exe, item) && library::importPath(exe, item) && apps.size() == 1 &&
            !library::acceptable(fixture);
  ok = ok && pins::save({item}) && library::renameApp(item.path, L"测试启动器");
  apps.clear();
  library::read();
  for (auto &a : apps) {
    search::prepare(a);
    library::apply(a);
  }
  pins::load();
  ok = ok && apps.size() == 1 && pins::entries.size() == 1 &&
       pins::entries[0].name == L"测试启动器" && !search::top(apps, L"csqdq", 1).empty() &&
       library::renameApp(item.path, L"") && apps[0].name == item.name;
  ok = ok && library::forget(item) && apps.empty() && pins::entries.empty() && fs::exists(exe);
  library::file = oldFile;
  pins::file = oldPins;
  library::records = move(oldRecords);
  pins::entries = move(entries);
  apps = move(previous);
  DeleteFileW(tmp);
  DeleteFileW(fixture);
  return ok;
}
// Exercise the real dialog procedure, including both EndDialog paths.
INT_PTR CALLBACK editorTestProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
  if (msg != WM_INITDIALOG)
    return places::editProc(h, msg, w, l);
  using namespace places;
  auto &e = *reinterpret_cast<Editor *>(l);
  places::editProc(h, msg, w, l);
  auto count = e.data.items.size();
  auto dir = root;
  auto click = [h](int id) { SendDlgItemMessageW(h, id, BM_CLICK, 0, 0); };
  click(412);
  bool ok = e.selected == 10;
  click(410);
  click(302);
  ok &= e.selected == 0 && e.data.items[0].mode == Menu;
  click(300);
  click(414);
  ok &= e.selected == 1 && e.data.items[1].mode == Hidden;
  click(413);
  click(301);
  e.setFolder(dir.native(), true);
  e.update(h);
  e.setFolder(dir.native(), true);
  ok &= e.data.items.size() == count + 1 && e.selected == 1;
  e.setFolder((dir / L"child").native(), false);
  ok &= e.data.items[1].name == L"child";
  click(416);
  ok &= e.data.items.size() == count;
  click(420);
  click(421);
  click(422);
  click(423);
  ok &= !e.data.pinned && !e.data.recent && e.data.frequent && !e.data.hoverOpen;
  if (!ok)
    EndDialog(h, -2);
  else
    click(e.data.items.front().name == L"保存测试" ? IDOK : IDCANCEL);
  return TRUE;
}
bool checkEditor() {
  using namespace places;
  Editor e{defaults()};
  auto runDialog = [&] {
    return DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(103), win, editorTestProc,
                           LPARAM(&e));
  };
  if (runDialog() != IDCANCEL)
    return false;
  load();
  if (current.items.back().name != L"目录 测试" || current.items.front().mode != Hidden)
    return false;
  e.data = defaults();
  e.data.items.front().name = L"保存测试";
  e.selected = 0;
  if (runDialog() != IDOK)
    return false;
  load();
  return current.items.front().name == L"保存测试" && current.items.front().mode == Link &&
         !current.pinned && !current.recent && current.frequent && !current.hoverOpen;
}
bool checkDocPins(const fs::path &dir, const fs::path &file) {
  using namespace places;
  auto shortcut = dir / L"临时文档.lnk";
  {
    catalog::ComPtr<IShellLinkW> link;
    catalog::ComPtr<IPersistFile> persist;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&link))) ||
        FAILED(link->SetPath(file.c_str())) || FAILED(link.As(&persist)) ||
        FAILED(persist->Save(shortcut.c_str(), TRUE)))
      return false;
  }
  auto recent = documents::recent(dir.native(), true);
  DeleteFileW(shortcut.c_str());
  if (recent.size() != 1 || !samePath(recent.front().path, file.native()))
    return false;
  auto path = recent.front().path;
  if (!toggle(L"", path) || !toggle(L"A", path) || !toggle(L"B", lower(path)))
    return false;
  load();
  if (docsFor().size() != 1 || owners(path).size() != 3 || !fs::exists(docsFor()[0].path))
    return false;
  Popup popup;
  popup.manage(popup.top, L"", docsFor(), {}, true);
  if (GetMenuItemCount(GetSubMenu(popup.top, 0)) != 3)
    return false;
  popup.actions[1]();
  load();
  return owners(path) == vector<wstring>{L"", L"B"} && toggle(L"", path) && docsFor().size() == 1 &&
         toggle(L"B", path) && docsFor().empty();
}
bool checkDocPanel(const fs::path &dir, const fs::path &file) {
  using namespace panel;
  auto old = places::current;
  places::current.pinned = true;
  places::current.recent = places::current.frequent = false;
  auto sample = pins::entries.empty() ? Item{L"示例程序", L"test"} : pins::entries.front();
  auto owner = sample.path;
  RECT before{}, after{};
  GetWindowRect(win, &before);
  show(sample, 0);
  bool ok = checkToolsRow() && active() && !places::active && view.lines.empty() &&
            rows[sel].action == PanelMore;
  UpdateWindow(win);
  if (!pins::entries.empty())
    ok &= portrait::renderedApp == owner;
  ok &= rows[sel].r.bottom < px(416);
  auto path = file.native();
  view.recent = {{L"项目计划.txt", path, L"", 3}};
  for (int i = 1; i <= 12; ++i) {
    wstring name = L"会议记录 " + to_wstring(i) + L".txt";
    view.recent.push_back({name, (file.parent_path() / name).native(), L"", 3});
  }
  view.frequent = {view.recent.front()};
  rebuild();
  layout();
  sel = view.base + 1;
  ok &= view.lines.size() == 14 && isDoc(sel) && !pinAt(sel, rows[sel].r.left + px(5));
  auto clickPin = [](int i) {
    auto r = rows[i].r;
    auto p = MAKELPARAM(r.right - px(12), (r.top + r.bottom) / 2);
    beginClick(p);
    SendMessageW(win, WM_LBUTTONUP, 0, p);
  };
  clickPin(sel);
  ok &= active() && view.lines.size() == 15 && view.lines[1].pinned &&
        places::owners(path) == vector<wstring>{owner};
  sel = view.base + 3;
  snapshot(dir / "documents.bmp");
  clickPin(view.base + 1);
  ok &= active() && places::owners(path).empty() && !view.lines[1].pinned;
  for (int i = 20; i < 34; ++i) {
    auto name = to_wstring(i) + L".txt";
    view.frequent.push_back({name, (file.parent_path() / name).native(), L"", 3});
  }
  rebuild();
  layout();
  sel = view.base + 1;
  SendMessageW(edit, WM_KEYDOWN, VK_NEXT, 0);
  ok &= isDoc(sel) && view.start > 0;
  SendMessageW(edit, WM_KEYDOWN, VK_PRIOR, 0);
  ok &= isDoc(sel);
  SendMessageW(edit, WM_KEYDOWN, VK_END, 0);
  ok &= view.start == limit() && rows[sel].item.path == view.frequent.back().path;
  SendMessageW(edit, WM_KEYDOWN, VK_ESCAPE, 0);
  GetWindowRect(win, &after);
  ok &= !active() && EqualRect(&before, &after) && sel == 0;
  UpdateWindow(win);
  ok &= portrait::renderedApp.empty();
  show(sample, 0);
  places::hoverTarget = 1;
  show({L"最近项目"}, 0, true);
  ok &= places::hoverTarget == -1 && view.app.name == L"最近项目";
  ok &= active() && view.global && view.app.path.empty();
  SetWindowTextW(edit, L"abc");
  ok &= !active() && width == W;
  SetWindowTextW(edit, L"");
  places::current = move(old);
  refresh();
  return ok;
}
bool placesCheck(ostream &log, const fs::path &dir) {
  using namespace places;
  wchar_t temp[MAX_PATH]{}, unique[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, temp) || !GetTempFileNameW(temp, L"csp", 0, unique))
    return false;
  auto oldRoot = root;
  auto old = current;
  auto original = move(favorites);
  root = wstring(unique) + L".dir";
  DeleteFileW(unique);
  if (!CreateDirectoryW(root.c_str(), nullptr)) {
    root = oldRoot;
    favorites = move(original);
    return false;
  }
  auto test = defaults();
  test.items.push_back({L"目录 测试", root.wstring(), Menu, Custom});
  test.items.front().mode = Hidden;
  test.items[1].mode = Link;
  test.frequent = true;
  test.hoverOpen = false;
  bool ok = save(test) && toggle(L"程序", L"C:\\示例文件.txt");
  load();
  ok = ok && current.items.size() == test.items.size() && current.items.front().mode == Hidden &&
       current.items[1].mode == Link && current.items.back().name == L"目录 测试" &&
       current.items.back().mode == Menu && !current.hoverOpen && current.frequent &&
       docsFor().size() == 1;
  ok = ok && toggle(L"程序", L"C:\\示例文件.txt") && docsFor().empty();
  auto child = root / L"child";
  fs::create_directory(child);
  auto file = child / L"test.txt";
  bool editorOk = checkEditor();
  {
    Popup pop;
    pop.pending[pop.top] = child.native();
    pop.populate(pop.top);
    ok &= GetMenuItemCount(pop.top) == 3 && (GetMenuState(pop.top, 2, MF_BYPOSITION) & MF_GRAYED);
  }
  ofstream(file) << "test";
  bool docOk = checkDocPins(root, file);
  SetWindowTextW(edit, L"");
  bool panelOk = checkDocPanel(dir, file);
  log << "inline_documents " << panelOk << endl;
  ok &= panelOk;
  for (auto &entry : current.items)
    entry.mode = Menu;
  refresh();
  bool more = checkToolsRow() &&
              count_if(rows.begin(), rows.end(), [](auto &r) { return r.action == Place; }) == 11 &&
              any_of(rows.begin(), rows.end(), [](auto &r) { return r.item.key == L"more"; });
  auto known = available;
  bool arrowsOk = true;
  if (homeSlot(0)) {
    auto &path = rows[0].item.path;
    available[path] = 0;
    arrowsOk &= !showArrow(0);
    available[path] = 3;
  }
  for (int bits = 0; bits < 8; ++bits) {
    current.pinned = bits & 1;
    current.recent = bits & 2;
    current.frequent = bits & 4;
    arrowsOk &= arrows() == (bits != 0);
    if (homeSlot(0))
      arrowsOk &=
          !arrowAt(0, rows[0].r.left) && arrowAt(0, rows[0].r.right - 1) == ((bits & 6) != 0);
  }
  available = move(known);
  expanded = all = true;
  refresh();
  if (!pins::entries.empty()) {
    int right = rows[0].r.right;
    arrowsOk &= arrowAt(0, right - px(34)) && !arrowAt(0, right - px(11));
  }
  resetView();
  all = false;
  refresh();
  log << "places_editor " << editorOk << " doc_owners_recent " << docOk << " overflow " << more
      << " arrow_modes " << arrowsOk << endl;
  ok &= editorOk && docOk && more && arrowsOk;
  {
    Popup pop;
    pop.pending[pop.top] = root.native();
    pop.populate(pop.top);
    auto sub = GetSubMenu(pop.top, 2);
    ok &= sub != nullptr;
    if (sub) {
      pop.populate(sub);
      ok &= GetMenuItemCount(sub) == 3;
    }
  }
  for (int i = 1; i <= 256; ++i)
    ofstream(child / (to_wstring(i) + L".txt")) << "test";
  {
    Popup pop;
    auto start = Clock::now();
    pop.pending[pop.top] = child.native();
    pop.populate(pop.top);
    bool capped = GetMenuItemCount(pop.top) == 259;
    log << "folder_limit " << capped << " folder_257_ms " << elapsed(start) << endl;
    ok &= capped;
  }
  for (int i = 1; i <= 256; ++i)
    DeleteFileW((child / (to_wstring(i) + L".txt")).c_str());
  int tools = -1, icons = -1;
  for (auto &entry : test.items)
    if (entry.name == L"工具") {
      Popup pop;
      pop.place(pop.top, entry);
      tools = GetMenuItemCount(pop.top) - 2;
      icons = int(pop.images.size());
    }
  log << "places_roundtrip_nested " << ok << " tools_entries " << tools << " tools_icons " << icons
      << endl;
  DeleteFileW(file.c_str());
  RemoveDirectoryW(child.c_str());
  DeleteFileW((root / L"places.txt").c_str());
  DeleteFileW((root / L"favorites.txt").c_str());
  RemoveDirectoryW(root.c_str());
  root = oldRoot;
  current = move(old);
  favorites = move(original);
  refresh();
  return ok;
}
bool checkMenuTitles(ostream &log) {
  wstring prefix = L"2026-10-09 " + wstring(100, L'文');
  vector<Item> files = {{prefix + L"223631.md"}, {prefix + L"223341.md"}};
  auto menu = documents::menu(files, 1);
  places::Popup pop;
  pop.group(pop.top, L"", files);
  pop.manage(pop.top, L"", {}, files);
  auto pin = GetSubMenu(pop.top, 2);
  auto title = [](HMENU m, UINT index) {
    wchar_t buf[512]{};
    GetMenuStringW(m, index, buf, ARRAYSIZE(buf), MF_BYPOSITION);
    return wstring(buf);
  };
  HDC dc = GetDC(win);
  auto old = SelectObject(dc, menuFont ? menuFont : normal);
  bool ok = documents::menuTitle(L"A&B.txt") == L"A&&B.txt";
  int widest = 0;
  for (int i = 0; i < 2; ++i) {
    auto t = title(menu, i);
    SIZE sz{};
    ok &= GetTextExtentPoint32W(dc, t.c_str(), int(t.size()), &sz) &&
          sz.cx <= documents::menuTextWidth() && t.starts_with(L"2026-10-09") &&
          t.ends_with(i ? L"223341.md" : L"223631.md") && t.find(L'…') != wstring::npos &&
          t == title(pop.top, i) && t == title(pin, i + 1);
    widest = max(widest, int(sz.cx));
  }
  SelectObject(dc, old);
  ReleaseDC(win, dc);
  DestroyMenu(menu);
  log << "menu_width " << ok << " text_px " << widest << " limit_px " << documents::menuTextWidth()
      << endl;
  return ok;
}
bool checkPrograms(const fs::path &dir, ostream &log) {
  all = true;
  programs::reset();
  refresh();
  bool ok = programs::visible() && checkToolsRow();
  if (programs::limit()) {
    keyboardSelection = false;
    SendMessageW(edit, WM_KEYDOWN, VK_DOWN, 0);
    ok &= keyboardSelection && sel == 0;
    auto fixedBack = [] {
      for (auto &r : rows)
        if (r.action == Programs)
          return r.r.top == px(388) && r.r.right == px(256);
      return false;
    };
    ok &= fixedBack() && (rows[16].action == Launch || rows[16].action == ProgramFolder) &&
          rows[16].r.bottom == px(383);
    auto t = programs::thumb();
    auto point = [](int y) { return MAKELPARAM(px(250), y); };
    SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, point(t.bottom + 1));
    SendMessageW(win, WM_LBUTTONUP, 0, point(t.bottom + 1));
    ok &= programs::first == min(programs::limit(), programs::count);
    programs::scrollTo(0, 0);
    UINT lines = 3;
    SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
    programs::roll(-WHEEL_DELTA);
    ok &= programs::first == min(programs::limit(), int(min(lines, UINT(programs::count))));
    programs::roll(WHEEL_DELTA);
    ok &= programs::first == 0;
    SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, point(t.top + 1));
    SendMessageW(win, WM_MOUSEMOVE, MK_LBUTTON, point(px(383)));
    SendMessageW(win, WM_LBUTTONUP, 0, point(px(383)));
    ok &= programs::first == programs::limit() &&
          rows[16].item.path == programs::entries.back().item.path && programs::grip < 0 &&
          GetCapture() != win && fixedBack();
    auto key = [](WPARAM k) { SendMessageW(edit, WM_KEYDOWN, k, 0); };
    key(VK_HOME);
    ok &= programs::first == 0 && sel == 0;
    sel = 16;
    key(VK_DOWN);
    ok &= programs::first == 1 && sel == 16;
    key(VK_UP);
    ok &= rows[sel].item.path == programs::entries[16].item.path;
    key(VK_END);
    ok &= rows[sel].item.path == programs::entries.back().item.path;
    key(VK_PRIOR);
    key(VK_NEXT);
    ok &= rows[sel].item.path == programs::entries.back().item.path;
    programs::scrollTo(programs::limit() / 2, programs::limit() / 2);
  }
  auto &entries = programs::entries;
  const auto rootSize = entries.size();
  int groups = 0;
  for (auto &e : entries)
    groups += e.item.type == 2;
  log << "program_root " << rootSize << " folders " << groups << " catalog " << apps.size() << endl;
  auto folderIndex = [&](const wstring &name) {
    for (int i = 0; i < int(entries.size()); ++i)
      if (entries[i].item.type == 2 && entries[i].item.path == name)
        return i;
    return -1;
  };
  int firstFolder = folderIndex(L"7-zip");
  if (firstFolder < 0)
    firstFolder = int(rootSize) - groups;
  if (groups) {
    auto folderPath = entries[firstFolder].item.path;
    programs::scrollTo(max(0, firstFolder - 3), firstFolder);
    auto key = [](WPARAM k) { SendMessageW(edit, WM_KEYDOWN, k, 0); };
    key(VK_RIGHT);
    ok &= entries.size() > rootSize && rows[sel].item.path == folderPath;
    key(VK_RIGHT);
    ok &= programs::first + sel == firstFolder + 1;
    key(VK_LEFT);
    ok &= rows[sel].item.path == folderPath;
    key(VK_LEFT);
    ok &= entries.size() == rootSize && programs::expanded.empty();
    programs::toggle(firstFolder);
    int git = folderIndex(L"git");
    if (git >= 0 && git != firstFolder && git - firstFolder < 12)
      programs::toggle(git);
    bool both = programs::expanded.contains(folderPath) &&
                (git < 0 || git - firstFolder >= 12 || programs::expanded.contains(L"git"));
    log << "multi_expand " << both << " git_present " << (git >= 0) << endl;
    ok &= both;
    snapshot(dir / "programs.bmp");
    programs::expanded.clear();
    if (appearance::current.modernFolder && catalog::count) {
      ok &= folderIndex(L":modern") >= 0;
      programs::expanded.insert(L":modern");
    }
    // Walk every level and check that no launcher was lost or duplicated.
    for (auto &a : apps) {
      fs::path path;
      for (auto &part : fs::path(a.programFolder)) {
        path /= part;
        programs::expanded.insert(lower(path.native()));
      }
    }
    programs::rebuild();
    multiset<wstring> expected, actual;
    for (auto &a : apps)
      expected.insert(a.path);
    for (auto &e : entries)
      if (e.item.type == 0)
        actual.insert(e.item.path);
    ok &= expected == actual;
  } else
    snapshot(dir / "programs.bmp");
  SendMessageW(edit, WM_KEYDOWN, VK_ESCAPE, 0);
  ok &= !all && programs::expanded.empty() && IsWindowVisible(win);
  return ok;
}
int benchmark(double indexMs) {
  double first = timesMs(true);
  DwmFlush();
  double present = timesMs(true);
  catalog::merge();
  double catalogTime = timesMs(true);
  wchar_t exe[MAX_PATH];
  GetModuleFileNameW(nullptr, exe, MAX_PATH);
  auto dir = fs::path(exe).parent_path();
  ofstream log(dir / "bench.txt");
  log << fixed;
  log.precision(3);
  log << "first_paint_ms " << first << " first_flush_ms " << present << " index_ms " << indexMs
      << " catalog_ready_ms " << catalogTime << " transparent " << appearance::active << " acrylic "
      << appearance::current.acrylic << " opacity " << appearance::current.opacity << " apps "
      << apps.size() << " packages " << catalog::count << " settings " << settings.size() << " dpi "
      << dpi << " hotkey " << hot << " mtool_loaded "
      << (GetModuleHandleW(L"MToolExtend.dll") != nullptr) << " sab_loaded "
      << (GetModuleHandleW(L"StartAllBackX64.dll") != nullptr) << endl;
  snapshot(dir / "home.bmp");
  auto stats = [&](const char *name, vector<double> s) {
    sort(s.begin(), s.end());
    log << name << " n " << s.size();
    if (!s.empty())
      log << " median " << s[s.size() / 2] << " p95 " << s[(s.size() * 95 - 1) / 100] << " max "
          << s.back();
    log << endl;
  };
  vector<double> reopen, flush, local, files, withDelay;
  documents::requestArrows();
  if (documents::probe.valid()) {
    documents::probe.wait();
    documents::collectArrows();
  }
  log << "home_probed " << places::available.size() << " arrows "
      << count_if(places::available.begin(), places::available.end(),
                  [](auto &p) { return p.second != 0; })
      << endl;
  bool homeOk = checkHome(log);
  referenceHome(dir, log);
  bool compactOk = checkPrograms(dir, log);
  log << "compact_programs_scroll " << compactOk << endl;
  int errors = compactOk && homeOk ? 0 : 1;
  if (!checkMenuTitles(log))
    ++errors;
  int minLight = 100;
  for (int i = 0; i < 20; i++) {
    hide();
    pump();
    DwmFlush();
    auto t = Clock::now();
    openMenu();
    pump();
    reopen.push_back(elapsed(t));
    DwmFlush();
    flush.push_back(elapsed(t));
  }
  stats("reopen_paint_ms", reopen);
  stats("reopen_flush_ms", flush);
  for (int j = 0; j < 6; ++j)
    for (auto q : {L"a", L"aa", L"设置", L"sz", L"she zhi", L"kzmb", L"jsq", L"jtb", L"CoShell.exe",
                   L"zzz_u93xNoMatch71xq"}) {
      auto t = Clock::now();
      SetWindowTextW(edit, q);
      UpdateWindow(win);
      local.push_back(elapsed(t));
      while (waiting && elapsed(t) < 2000) {
        pump();
        if (waiting)
          MsgWaitForMultipleObjects(0, nullptr, FALSE, 5, QS_ALLINPUT);
      }
      UpdateWindow(win);
      GdiFlush();
      if (online && !waiting) {
        files.push_back(elapsed(sentAt));
        withDelay.push_back(elapsed(t));
      }
      HDC dc = GetDC(win);
      COLORREF bg = GetPixel(dc, px(399), px(170));
      bool white = true;
      for (int x : {9, 399, 403})
        for (int y : {20, 110, 170, 250, 355, 382})
          white &= GetPixel(dc, px(x), px(y)) == paper;
      // Allow for icons, type, and selection while rejecting a dark results pane.
      int light = 0;
      for (int x = 0; x < 10; ++x)
        for (int y = 0; y < 10; ++y) {
          auto color = GetPixel(dc, px(27 + 39 * x), px(27 + 36 * y));
          if (color != CLR_INVALID && GetRValue(color) >= 185 && GetGValue(color) >= 185 &&
              GetBValue(color) >= 185)
            ++light;
        }
      minLight = min(minLight, light);
      ReleaseDC(win, dc);
      int matches = 0, fileCount = 0;
      for (auto &a : rows)
        if (a.action == Launch) {
          ++matches;
          if (a.item.type == 3)
            ++fileCount;
        }
      bool ok = white && light >= 70 && ((query.size() > 15) ? matches == 0 : matches > 0);
      if (query == L"sz" || query == L"she zhi" || query == L"设置")
        ok &= rows[sel].item.name == L"设置";
      if (query == L"kzmb")
        ok &= rows[sel].item.name == L"控制面板";
      if (query == L"jsq")
        ok &= catalog::packaged(rows[sel].item) && rows[sel].item.name == L"计算器";
      if (query == L"jtb")
        ok &= rows[sel].item.name == L"剪贴板";
      if (!ok)
        ++errors;
      if (j == 0) {
        log << "query " << (query == L"设置" ? "settings" : fs::path(q).string()) << " hits "
            << matches << " files " << fileCount << " connected " << online << " bg " << hex << bg
            << dec << " pass " << ok << endl;
        if (query == L"jsq")
          snapshot(dir / "package.bmp");
        if (query == L"kzmb")
          snapshot(dir / "pinyin.bmp");
        if (query == L"a" || query.size() > 15)
          snapshot(dir / (query == L"a" ? "search.bmp" : "empty.bmp"));
      }
    }
  log << "minimum_light_samples_per_100 " << minLight << endl;
  stats("local_paint_ms", local);
  stats("everything_request_to_paint_ms", files);
  stats("including_debounce_ms", withDelay);
  RECT screen{-1920, -1080, 0, 0}, hidden{-1920, -2, 0, 58}, shown{-1920, -60, 0, 0};
  bool barOk = integration::barTop(screen, hidden, true) == -60 &&
               integration::barTop(screen, hidden, false) == -2 &&
               !integration::barVisible(screen, hidden) && integration::barVisible(screen, shown);
  log << "auto_hide_geometry " << barOk << " auto_hide_enabled " << integration::autoHide() << endl;
  // Use our own hidden popup as a stand-in. Do not change Explorer's state.
  auto testBar = CreateWindowW(L"STATIC", L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr,
                               GetModuleHandleW(nullptr), nullptr);
  if (testBar && !GetWindow(win, GW_OWNER)) {
    SetWindowLongPtrW(win, GWLP_HWNDPARENT, LONG_PTR(testBar));
    barOk &= GetWindow(win, GW_OWNER) == testBar;
    integration::revealed = testBar;
    integration::updateBar(true);
    barOk &= integration::revealed == testBar && !GetWindow(win, GW_OWNER);
    integration::updateBar(false);
    barOk &= GetWindow(win, GW_OWNER) == testBar;
    integration::checkBar();
    barOk &= !integration::revealed && !GetWindow(win, GW_OWNER);
  } else {
    barOk = false;
  }
  if (testBar)
    DestroyWindow(testBar);
  log << "taskbar_detach " << barOk << endl;
  if (!barOk)
    ++errors;
  // Test routing without synthesizing any system keyboard or mouse input.
  KBDLLHOOKSTRUCT event{};
  bool routes = integration::acceptKey(event) && integration::acceptClick(0);
  event.vkCode = VK_LWIN;
  event.flags = LLKHF_INJECTED;
  routes &= integration::acceptKey(event);
  event.flags |= LLKHF_UP;
  routes &= integration::acceptKey(event);
  event.dwExtraInfo = integration::releaseTag;
  routes &= !integration::acceptKey(event);
  event.dwExtraInfo = 0;
  event.flags |= LLKHF_LOWER_IL_INJECTED;
  routes &= !integration::acceptKey(event);
  routes &= integration::acceptClick(LLMHF_INJECTED) &&
            !integration::acceptClick(LLMHF_INJECTED | LLMHF_LOWER_IL_INJECTED);
  log << "remote_input_routing " << routes << endl;
  if (!routes)
    ++errors;
  auto capture = [](DWORD flags, DWORD delay, bool ctrl, bool front, bool active, DWORD first) {
    integration::PopupShortcut popup{active};
    KBDLLHOOKSTRUCT four{first, 0, 0, 100}, escape{VK_ESCAPE, 0, flags, 100 + delay};
    if (popup.cancelMenu(four, true, true))
      return false;
    return popup.cancelMenu(escape, ctrl, front) && !popup.cancelMenu(escape, ctrl, front);
  };
  bool shot = capture(LLKHF_INJECTED, 40, true, true, true, '4') &&
              !capture(0, 40, true, true, true, '4') &&
              !capture(LLKHF_INJECTED, 501, true, true, true, '4') &&
              !capture(LLKHF_INJECTED, 40, false, true, true, '4') &&
              !capture(LLKHF_INJECTED, 40, true, false, true, '4') &&
              !capture(LLKHF_INJECTED, 40, true, true, false, '4') &&
              !capture(LLKHF_INJECTED, 40, true, true, true, '5');
  log << "popup_capture_shortcut " << shot << endl;
  if (!shot)
    ++errors;
  integration::Tap key;
  bool tapOk = key.down(VK_LWIN, false) && key.release(VK_LWIN) && !key.down(VK_RWIN, true);
  key.down(VK_RWIN, false);
  key.cancel();
  tapOk &= !key.release(VK_RWIN);
  tapOk &= key.down(VK_LWIN, false) && !key.down(VK_RWIN, false) && !key.release(VK_LWIN);
  tapOk &= key.down(VK_LWIN, false) && !key.down(VK_LWIN, false) && key.release(VK_LWIN);
  log << "standalone_start_button " << integration::foundButton() << " key_state_machine " << tapOk
      << " hooks_installed " << bool(integration::mouse || integration::keyboard) << endl;
  if (!tapOk || integration::mouse || integration::keyboard)
    ++errors;
  if (!placesCheck(log, dir))
    ++errors;
  bool lib = checkLibrary();
  int available = 0;
  for (const auto &app : apps)
    if (app.key == L"notepad" || app.key == L"file explorer" || app.key == L"typora" ||
        app.key == L"wps office") {
      if (!documents::jumps(app, ADLT_RECENT).empty() ||
          !documents::jumps(app, ADLT_FREQUENT).empty())
        ++available;
    }
  log << "library_roundtrip " << lib << " recent_items " << documents::recent().size()
      << " apps_with_jump_samples " << available << endl;
  if (!lib)
    ++errors;
  // Measure before the settings window triggers a centered taskbar animation.
  bool placementOk = checkPlacement(log);
  bool sizes = checkHomeRows(dir);
  log << "home_rows_5_to_20 " << sizes << endl;
  if (!sizes)
    ++errors;
  bool settingsDialog = checkPreferences();
  log << "settings_reset_cancel_save " << settingsDialog << endl;
  if (!settingsDialog)
    ++errors;
  bool rapid = rapidSearch();
  log << "rapid_search " << rapid << endl;
  bool optionsOk = checkOptions() && rapid;
  log << "placement_30_and_native " << placementOk << " options_roundtrip " << optionsOk << endl;
  if (!placementOk || !optionsOk)
    ++errors;
  bool ranking = checkSearch(), themes = checkAppearance(log);
  log << "ranking_fixtures " << ranking << " theme_roundtrip " << themes << endl;
  bool startupOk = checkStartup();
  bool ownership = checkProfileOwnership();
  log << "profile_ownership " << ownership << endl;
  if (!ownership)
    ++errors;
  bool taskOk = scheduled::Login{}.validate(scheduled::Mode::normal) &&
                scheduled::Login{}.validate(scheduled::Mode::admin);
  log << "login_task_validation " << taskOk << endl;
  if (!taskOk)
    ++errors;
  log << "startup_shortcut " << startupOk << endl;
  if (!ranking || !themes || !startupOk)
    ++errors;
  hide();
  pump();
  auto t = Clock::now();
  double cpu = timesMs();
  while (elapsed(t) < 3000) {
    MsgWaitForMultipleObjects(0, nullptr, FALSE, 100, QS_ALLINPUT);
    pump();
  }
  PROCESS_MEMORY_COUNTERS_EX mem{};
  GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&mem, sizeof(mem));
  log << "hidden_idle_ms " << elapsed(t) << " cpu_ms " << timesMs() - cpu << " working_set_MiB "
      << mem.WorkingSetSize / 1048576. << " private_commit_MiB " << mem.PrivateUsage / 1048576.
      << " errors " << errors << endl;
  return errors ? 3 : 0;
}

// Use a private fixture instead of reading or overwriting the user's saved layout.
bool pinSmoke() {
  wchar_t dir[MAX_PATH]{}, tmp[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"csp", 0, tmp))
    return false;
  const auto originalFile = pins::file;
  auto initial = move(pins::entries);
  auto catalog = move(apps);
  pins::file = tmp;
  apps.clear();
  for (int i = 0; i < 11; i++) {
    auto n = L"程序 " + to_wstring(i);
    apps.push_back({n, L"C:\\示例\\" + n + L".lnk", n});
  }
  pins::load();
  refresh();
  bool ok = pins::entries.empty();
  ofstream(pins::file, ios::binary) << library::encode(apps[0].path) << "\r\n";
  pins::load();
  ok &= pins::entries.size() == 1 && pins::findPath(apps[0].path) == 0;
  pins::entries.clear();
  for (int i = 0; i < 10; i++)
    pinCommand(5, apps[i]);
  pinCommand(102, apps[10]);
  pins::load();
  refresh();
  ok = ok && pins::entries.size() == 10 && pins::findPath(apps[10].path) == 2 &&
       pins::findPath(apps[2].path) < 0;
  if (ok) {
    auto point = [](int i) { return MAKELPARAM(px(90), px(26 + 38 * i)); };
    SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, point(2));
    SendMessageW(win, WM_MOUSEMOVE, MK_LBUTTON, point(6));
    ok = ok && dragging && drop == 6;
    SendMessageW(win, WM_CANCELMODE, 0, 0);
    pins::load();
    ok &= !dragging && pressed == -1 && drop == -1 && pins::findPath(apps[10].path) == 2;
    refresh();
    SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, point(2));
    SendMessageW(win, WM_MOUSEMOVE, MK_LBUTTON, point(6));
    ok &= dragging && drop == 6;
    SendMessageW(win, WM_LBUTTONUP, 0, point(6));
    pins::load();
    refresh();
    ok = ok && pins::findPath(apps[10].path) == 6 && pins::findPath(apps[3].path) == 2;
    pinCommand(3, apps[10]);
    ok = ok && pins::findPath(apps[10].path) == 5;
    pinCommand(2, apps[10]);
    apps.erase(apps.begin());
    pins::load();
    ok = ok && pins::entries.size() == 8 && pins::findPath(apps.back().path) < 0;
    ok = ok && pins::save({});
    pins::load();
    ok = ok && pins::entries.empty();
  }
  DeleteFileW(tmp);
  apps = move(catalog);
  pins::file = originalFile;
  pins::entries = move(initial);
  refresh();
  return ok;
}
