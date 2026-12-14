#pragma once
namespace programs {
void toggle(int index);
}
void activate(int i) {
  if (i < 0 || i >= int(rows.size()) || bench)
    return;
  auto row = rows[i];
  switch (row.action) {
  case ProgramFolder:
    programs::toggle(programs::first + i);
    break;
  case PanelClose:
    panel::close();
    break;
  case PanelMore:
    if (panel::view.global)
      run(folder(FOLDERID_Recent));
    else
      places::pickDoc(panel::view.app.path);
    break;
  case Clear:
    SetWindowTextW(edit, L"");
    break;
  case Programs:
    programs::reset();
    places::resetView();
    all = !all;
    keyboardSelection = false;
    page = 0;
    refresh();
    break;
  case Next:
    ++page;
    refresh();
    break;
  case Prev:
    --page;
    refresh();
    break;
  case Place:
    places::go(i);
    break;
  case Tools: {
    modal = true;
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"添加程序…");
    AppendMenuW(menu, MF_STRING, 2, L"CoShell 设置…");
    AppendMenuW(menu, MF_STRING, 3, L"外观…");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 4, L"退出 CoShell");
    POINT at{row.r.left, row.r.top};
    ClientToScreen(win, &at);
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_BOTTOMALIGN | TPM_LEFTALIGN, at.x, at.y, 0,
                            win, nullptr);
    DestroyMenu(menu);
    modal = false;
    if (id == 1)
      shortcuts::browse();
    else if (id == 2)
      preferences::show();
    else if (id == 3)
      appearance::show();
    else if (id == 4)
      PostMessageW(win, WM_CLOSE, 0, 0);
    else if (GetForegroundWindow() != win)
      hide();
    break;
  }
  case Power:
  case PowerMenu:
    power::show(row.action == PowerMenu);
    break;
  case More:
    if (online) {
      wchar_t path[MAX_PATH]{};
      DWORD n = MAX_PATH, pid = 0;
      GetWindowThreadProcessId(ev, &pid);
      HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
      if (h) {
        if (QueryFullProcessImageNameW(h, 0, path, &n) &&
            lower(fs::path(path).filename().wstring()) == L"everything.exe") {
          auto q = query;
          replace(q.begin(), q.end(), L'"', L' ');
          run(path, (L"-search \"" + q + L"\"").c_str());
          CloseHandle(h);
          break;
        }
        CloseHandle(h);
      }
    }
    SetWindowTextW(edit, L"");
    all = true;
    refresh();
    break;
  case Launch:
    launchItem(row.item);
    break;
  }
}
int hit(LPARAM l) {
  POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
  for (int i = 0; i < int(rows.size()); ++i)
    if (rows[i].action >= 0 && PtInRect(&rows[i].r, p))
      return i;
  return -1;
}
