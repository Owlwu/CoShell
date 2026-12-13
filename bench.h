// In-process diagnostic mode. No launch actions or global input synthesis.
void pump() {
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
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
  int w = px(W), h = px(H);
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
  auto origin = SetViewportOrgEx(dc, px(38), px(431), nullptr);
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
// Exercise settings in a private temporary file and render every mode on the same popup.
bool checkAppearance(ostream &log) {
  using appearance::Options;
  wchar_t dir[MAX_PATH]{}, tmp[MAX_PATH]{};
  if (!GetTempPathW(MAX_PATH, dir) || !GetTempFileNameW(dir, L"cst", 0, tmp))
    return false;
  auto old = appearance::current;
  bool ok = appearance::read(tmp) == Options{};
  SetWindowTextW(edit, L"kzmb");
  for (auto opt :
       {Options{base, 100, false}, Options{paper, 60, true}, Options{RGB(218, 237, 253), 70, true},
        Options{RGB(20, 15, 30), 90, true}, Options{}}) {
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
    if (!opt.acrylic)
      pass &= !appearance::active && outer == opt.tint;
    if (appearance::active) {
      auto buffer = vector<DWORD>(px(W) * px(H), 0xffffff);
      appearance::composite(buffer.data(), px(W), px(H), false);
      pass &= buffer[px(150) * px(W) + px(170)] == 0xffffffff;
      if (opt.tint == paper)
        pass &= (buffer[px(438) * px(W) + px(254)] >> 24) == 153;
    }
    log << "theme opacity " << opt.opacity << " active " << appearance::active << " outer_bgr "
        << hex << outer << " pane_bgr " << pane << dec << " pass " << pass << endl;
    ok &= pass;
  }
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
bool checkPlacement() {
  RECT areas[] = {{0, 0, 2560, 1392},
                  {-1920, 0, 0, 1040},
                  {1920, -400, 3000, 1480},
                  {0, -768, 1366, -48},
                  {-460, -640, 0, 0}};
  for (RECT area : areas)
    for (int target : {96, 120, 144, 168, 192, 240}) {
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
  auto expected = placement(info.rcWork, GetDpiForWindow(win));
  return EqualRect(&actual, &expected) != FALSE;
}
bool checkOptions() {
  auto old = appearance::current;
  appearance::current.files = false;
  appearance::current.settings = false;
  appearance::current.pinyin = false;
  appearance::current.boost = false;
  appearance::current.primary = true;
  appearance::current.winKey = true;
  appearance::current.startButton = true;
  SetWindowTextW(edit, L"kzmb");
  bool ok = !online && !waiting &&
            none_of(rows.begin(), rows.end(), [](const Row &r) { return r.item.type == 1; });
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
bool placesCheck(ostream &log) {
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
  ofstream(file) << "test";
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
      << " catalog_ready_ms " << catalogTime << " acrylic " << appearance::active << " opacity "
      << appearance::current.opacity << " apps " << apps.size() << " packages " << catalog::count
      << " settings " << settings.size() << " dpi " << dpi << " hotkey " << hot << " mtool_loaded "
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
  int errors = 0;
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
  integration::Tap key;
  bool tapOk = key.down(VK_LWIN, false) && key.release(VK_LWIN) && !key.down(VK_RWIN, true);
  key.down(VK_RWIN, false);
  key.cancel();
  tapOk &= !key.release(VK_RWIN);
  log << "standalone_start_button " << integration::foundButton() << " key_state_machine " << tapOk
      << " hooks_installed " << bool(integration::mouse || integration::keyboard) << endl;
  if (!tapOk || integration::mouse || integration::keyboard)
    ++errors;
  if (!placesCheck(log))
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
  bool placementOk = checkPlacement(), optionsOk = checkOptions();
  log << "placement_30_and_native " << placementOk << " options_roundtrip " << optionsOk << endl;
  if (!placementOk || !optionsOk)
    ++errors;
  bool ranking = checkSearch(), themes = checkAppearance(log);
  log << "ranking_fixtures " << ranking << " theme_roundtrip " << themes << endl;
  if (!ranking || !themes)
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
  for (int i = 0; i < 10; i++)
    pinCommand(5, apps[i]);
  pinCommand(102, apps[10]);
  pins::load();
  refresh();
  ok = ok && pins::entries.size() == 10 && pins::findPath(apps[10].path) == 2 &&
       pins::findPath(apps[2].path) < 0;
  if (ok) {
    auto point = [](int i) { return MAKELPARAM(px(90), px(28 + 36 * i)); };
    SendMessageW(win, WM_LBUTTONDOWN, MK_LBUTTON, point(2));
    SendMessageW(win, WM_MOUSEMOVE, MK_LBUTTON, point(6));
    ok = ok && dragging && drop == 6;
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
