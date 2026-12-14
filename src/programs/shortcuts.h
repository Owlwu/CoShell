#pragma once
namespace shortcuts {
wstring labelText;
INT_PTR CALLBACK renameProc(HWND h, UINT msg, WPARAM w, LPARAM) {
  if (msg == WM_INITDIALOG) {
    SendDlgItemMessageW(h, 131, EM_SETLIMITTEXT, 64, 0);
    SetDlgItemTextW(h, 131, labelText.c_str());
    SendDlgItemMessageW(h, 131, EM_SETSEL, 0, -1);
    return TRUE;
  }
  if (msg == WM_COMMAND) {
    if (LOWORD(w) == IDOK) {
      wchar_t buf[65]{};
      GetDlgItemTextW(h, 131, buf, 65);
      labelText = buf;
      auto first = labelText.find_first_not_of(L" ");
      labelText = first == wstring::npos
                      ? L""
                      : labelText.substr(first, labelText.find_last_not_of(L" ") - first + 1);
      EndDialog(h, IDOK);
      return TRUE;
    }
    if (LOWORD(w) == IDCANCEL) {
      EndDialog(h, IDCANCEL);
      return TRUE;
    }
  }
  return FALSE;
}
void rename(const Item &item) {
  if (bench || item.type != 0)
    return;
  Item copy = item;
  labelText = copy.name;
  modal = true;
  if (DialogBoxW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(102), win, renameProc) == IDOK) {
    if (!library::renameApp(copy.path, labelText))
      MessageBoxW(win, L"无法保存显示名称。", L"CoShell", MB_ICONWARNING);
    refresh();
  }
  modal = false;
  SetFocus(edit);
}
void importFiles(vector<wstring> paths) {
  if (bench || modal || paths.empty())
    return;
  modal = true;
  int failed = 0;
  auto next = pins::entries;
  for (auto &p : paths) {
    Item a{};
    if (!library::importPath(p, a)) {
      ++failed;
      continue;
    }
    if (any_of(next.begin(), next.end(), [&](auto &v) { return v.path == a.path; }))
      continue;
    if (int(next.size()) < pins::limit()) {
      next.push_back(a);
      continue;
    }
    if (paths.size() > 1)
      continue;
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"首页已满，选择要替换的程序");
    int i = 0;
    for (; i < pins::limit(); ++i)
      AppendMenuW(m, MF_STRING, i + 1, documents::menuTitle(next[i].name).c_str());
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, 99, L"仅加入所有程序");
    POINT pt{};
    GetCursorPos(&pt);
    int choice = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win, nullptr);
    DestroyMenu(m);
    if (choice >= 1 && choice <= int(next.size()))
      next[choice - 1] = a;
  }
  if (failed)
    MessageBoxW(win, L"部分项目未添加。请选择本地 .lnk 快捷方式或 .exe 程序。", L"CoShell",
                MB_ICONINFORMATION);
  if (failed < int(paths.size()) && !pins::save(next))
    MessageBoxW(win, L"已加入程序目录，但无法保存固定列表。", L"CoShell", MB_ICONWARNING);
  stable_sort(apps.begin(), apps.end(), [](auto &a, auto &b) { return a.key < b.key; });
  modal = false;
  openMenu();
}
void dropped(HDROP data) {
  vector<wstring> paths;
  UINT n = DragQueryFileW(data, 0xffffffff, nullptr, 0);
  for (UINT i = 0; i < n; ++i) {
    UINT len = DragQueryFileW(data, i, nullptr, 0);
    wstring name(len + 1, L'\0');
    if (DragQueryFileW(data, i, name.data(), len + 1)) {
      name.resize(len);
      paths.push_back(move(name));
    }
  }
  DragFinish(data);
  importFiles(move(paths));
}
void browse() {
  if (bench || modal)
    return;
  modal = true;
  wchar_t path[32768]{};
  OPENFILENAMEW form{sizeof(form)};
  form.hwndOwner = win;
  form.lpstrFile = path;
  form.nMaxFile = 32768;
  form.lpstrFilter = L"程序和快捷方式\0*.exe;*.lnk\0\0";
  form.lpstrTitle = L"添加到 CoShell";
  form.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT | OFN_NODEREFERENCELINKS;
  bool ok = GetOpenFileNameW(&form);
  modal = false;
  if (ok)
    importFiles({path});
  else
    SetFocus(edit);
}
} // namespace shortcuts
