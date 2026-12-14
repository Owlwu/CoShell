#pragma once
void change() {
  wchar_t buf[260]{};
  GetWindowTextW(edit, buf, 260);
  query = buf;
  keyboardSelection = !query.empty();
  programs::reset();
  places::resetView();
  KillTimer(win, 1);
  KillTimer(win, 2);
  ++serial;
  docs.clear();
  all = false;
  page = 0;
  ev = FindWindowW(EVERYTHING_IPC_WNDCLASSW, nullptr);
  online = appearance::current.files && ev != nullptr;
  waiting = online && !query.empty();
  if (waiting)
    SetTimer(win, 1, 45, nullptr);
  refresh();
}
// Everything 1.4 IPC. Replies arrive on the window queue; discard superseded
// queries.
Clock::time_point sentAt;
void ask() {
  KillTimer(win, 1);
  if (!waiting)
    return;
  sentAt = Clock::now();
  // Keep the compact preview focused on personal files. Full query stays available in Everything.
  wstring request =
      LR"(file: !"\$Recycle.Bin\" !"\Windows\" !"\AppData\" !"\Program Files\" !"\Program Files (x86)\" !"\ProgramData\" !"\node_modules\" !"\.git\" )";
  if (lower(query).starts_with(L"folder:"))
    request.erase(0, 6);
  else if (query.find(L'.') == wstring::npos)
    request += L"ext:doc;docx;pdf;xls;xlsx;ppt;pptx;txt;md;png;jpg;jpeg;webp;gif;bmp;svg;mp4;mkv;"
               L"avi;mov;webm;mp3;flac;wav;m4a;zip;7z;rar;csv;rtf ";
  request += L"<" + query + L">";
  vector<BYTE> mem(offsetof(EVERYTHING_IPC_QUERYW, search_string) + (request.size() + 1) * 2);
  auto q = reinterpret_cast<EVERYTHING_IPC_QUERYW *>(mem.data());
  q->reply_hwnd = HandleToULong(win);
  q->reply_copydata_message = serial;
  q->max_results = 32;
  memcpy(q->search_string, request.c_str(), (request.size() + 1) * 2);
  COPYDATASTRUCT cd{EVERYTHING_IPC_COPYDATAQUERYW, DWORD(mem.size()), mem.data()};
  DWORD_PTR result = 0;
  SetTimer(win, 2, 1500, nullptr);
  if (!SendMessageTimeoutW(ev, WM_COPYDATA, WPARAM(win), LPARAM(&cd), SMTO_ABORTIFHUNG | SMTO_BLOCK,
                           75, &result) ||
      !result) {
    KillTimer(win, 2);
    waiting = online = false;
    layout();
    repaint();
  }
}
bool receive(COPYDATASTRUCT *cd) {
  if (!waiting || !cd || cd->dwData != serial || !cd->lpData ||
      cd->cbData < offsetof(EVERYTHING_IPC_LISTW, items))
    return false;
  auto list = static_cast<EVERYTHING_IPC_LISTW *>(cd->lpData);
  if (list->numitems > 32 ||
      offsetof(EVERYTHING_IPC_LISTW, items) + sizeof(EVERYTHING_IPC_ITEMW) * list->numitems >
          cd->cbData)
    return false;
  auto read = [&](DWORD off) -> wstring {
    if (off >= cd->cbData || off % 2)
      return {};
    auto s = reinterpret_cast<const WCHAR *>(static_cast<BYTE *>(cd->lpData) + off);
    size_t n = (cd->cbData - off) / 2, len = wcsnlen(s, n);
    return len < n ? wstring(s, len) : L"";
  };
  for (DWORD i = 0; i < list->numitems; i++) {
    auto a = list->items[i];
    auto n = read(a.filename_offset);
    fs::path p = read(a.path_offset);
    if (!n.empty() && n.find_first_of(L"\\/:") == wstring::npos && p.is_absolute() &&
        !p.wstring().starts_with(L"\\\\"))
      docs.push_back({n, (p / n).wstring(), L"", (a.flags & EVERYTHING_IPC_FOLDER) ? 2 : 3});
  }
  waiting = false;
  KillTimer(win, 2);
  // A late file reply can insert several rows before the footer.
  int action = rows[sel].action;
  layout();
  if (action != Launch) {
    auto match =
        find_if(rows.begin(), rows.end(), [action](auto &row) { return row.action == action; });
    sel = action == More || match == rows.end() ? (rows[0].action < 0 ? 1 : 0)
                                                : int(match - rows.begin());
  }
  hover = -1;
  repaint();
  return true;
}
