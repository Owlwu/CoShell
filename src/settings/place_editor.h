#pragma once
namespace places {
struct Editor {
  Config data;
  int selected = 0;
  void update(HWND h) {
    int size = int(data.items.size());
    selected = clamp(selected, 0, size - 1);
    int first = selected / 10 * 10;
    for (int i = 0; i < 10; i++) {
      int n = first + i, radio = 300 + 3 * i;
      for (int id : {200 + i, radio, radio + 1, radio + 2})
        ShowWindow(GetDlgItem(h, id), n < size ? SW_SHOW : SW_HIDE);
      if (n >= size)
        continue;
      auto &entry = data.items[n];
      auto title = L"  " + documents::escaped(entry.name);
      SetDlgItemTextW(h, 200 + i, title.c_str());
      CheckRadioButton(h, radio, radio + 2, radio + entry.mode);
    }
    SetDlgItemTextW(h, 411,
                    (to_wstring(1 + first / 10) + L" / " + to_wstring((size + 9) / 10)).c_str());
    EnableWindow(GetDlgItem(h, 410), first > 0);
    EnableWindow(GetDlgItem(h, 412), first + 10 < size);
    EnableWindow(GetDlgItem(h, 413), selected > 0);
    EnableWindow(GetDlgItem(h, 414), selected + 1 < size);
    auto &active = data.items[selected];
    for (int id : {416, 418})
      EnableWindow(GetDlgItem(h, id), active.kind == Custom && (id != 416 || size > 1));
    SetDlgItemTextW(h, 417, active.kind == PinnedList ? L"固定的程序和文档" : active.path.c_str());
    bool flags[] = {data.pinned, data.recent, data.frequent, data.hoverOpen};
    for (int i = 0; i < 4; i++)
      CheckDlgButton(h, 420 + i, flags[i] ? BST_CHECKED : BST_UNCHECKED);
  }
  void pick(HWND h, bool add) {
    catalog::ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dialog))))
      return;
    DWORD flags = 0;
    dialog->GetOptions(&flags);
    dialog->SetOptions(flags | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST |
                       FOS_DONTADDTORECENT);
    if (FAILED(dialog->Show(h)))
      return;
    catalog::ComPtr<IShellItem> item;
    PWSTR p = nullptr;
    if (FAILED(dialog->GetResult(&item)) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &p)))
      return;
    wstring path(p);
    CoTaskMemFree(p);
    setFolder(path, add);
  }
  void setFolder(const wstring &path, bool add) {
    for (int i = 0; i < int(data.items.size()); i++)
      if (!_wcsicmp(path.c_str(), data.items[i].path.c_str())) {
        selected = i;
        if (data.items[i].mode == Hidden)
          data.items[i].mode = Menu;
        return;
      }
    auto label = fs::path(path).filename().wstring();
    if (add) {
      selected++;
      data.items.insert(data.items.begin() + selected, Entry{});
    }
    data.items[selected] = {label.empty() ? path : label, path,
                            add ? Menu : data.items[selected].mode, Custom};
  }
};
INT_PTR CALLBACK editProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  auto e = reinterpret_cast<Editor *>(GetWindowLongPtrW(h, DWLP_USER));
  if (m == WM_INITDIALOG) {
    SetWindowLongPtrW(h, DWLP_USER, l);
    reinterpret_cast<Editor *>(l)->update(h);
    return TRUE;
  }
  if (m == WM_CTLCOLORSTATIC && e && GetDlgCtrlID(HWND(l)) == 200 + e->selected % 10) {
    auto dc = HDC(w);
    HIGHCONTRASTW hc{sizeof(hc)};
    SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0);
    if (hc.dwFlags & HCF_HIGHCONTRASTON) {
      SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
      SetBkColor(dc, GetSysColor(COLOR_HIGHLIGHT));
      return INT_PTR(GetSysColorBrush(COLOR_HIGHLIGHT));
    }
    constexpr auto selection = RGB(204, 232, 255);
    SetTextColor(dc, ink);
    SetBkColor(dc, selection);
    SetDCBrushColor(dc, selection);
    return INT_PTR(GetStockObject(DC_BRUSH));
  }
  if (e && m == WM_MOUSEWHEEL) {
    int next = e->selected + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? -10 : 10);
    if (next >= 0 && next / 10 * 10 < int(e->data.items.size())) {
      e->selected = next;
      e->update(h);
    }
    return TRUE;
  }
  if (m != WM_COMMAND || !e)
    return FALSE;
  int id = LOWORD(w);
  auto &list = e->data.items;
  int &n = e->selected;
  if (id == IDCANCEL) {
    EndDialog(h, IDCANCEL);
    return TRUE;
  }
  if (id == IDOK) {
    if (!save(e->data)) {
      MessageBoxW(h, L"无法保存开始菜单项目。", L"CoShell", MB_ICONERROR);
      return TRUE;
    }
    current = e->data;
    EndDialog(h, IDOK);
    return TRUE;
  }
  if (id >= 200 && id < 210)
    n = n / 10 * 10 + (id - 200);
  else if (id >= 300 && id < 330) {
    int i = n / 10 * 10 + (id - 300) / 3;
    if (i >= int(list.size()))
      return TRUE;
    n = i;
    list[n].mode = (id - 300) % 3;
  } else if (id == 410)
    n -= 10;
  else if (id == 412)
    n += 10;
  else if (id == 413 || id == 414) {
    int other = n + (id == 413 ? -1 : 1);
    if (other >= 0 && other < int(list.size())) {
      swap(list[other], list[n]);
      n = other;
    }
  } else if (id == 415 || id == 418)
    e->pick(h, id == 415);
  else if (id == 416 && list.size() > 1 && list[n].kind == Custom)
    list.erase(list.begin() + n);
  else if (id == 424) {
    e->data = defaults();
    n = 0;
  } else if (id >= 420 && id <= 423) {
    bool *flags[] = {&e->data.pinned, &e->data.recent, &e->data.frequent, &e->data.hoverOpen};
    *flags[id - 420] = IsDlgButtonChecked(h, id) == BST_CHECKED;
  } else
    return FALSE;
  e->update(h);
  return TRUE;
}
void configure(HWND owner) {
  Editor e{current};
  DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(103), owner, editProc, LPARAM(&e));
}
} // namespace places
