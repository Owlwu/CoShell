#pragma once
#include <functional>
namespace places {
using Action = function<void()>;
void go(int index, bool asLink = false);
void refreshCurrent() {
  refresh();
  SetFocus(edit);
}
void pinDoc(wstring app, wstring path) {
  if (!toggle(app, path))
    MessageBoxW(win, L"无法保存固定项目。", L"CoShell", MB_ICONWARNING);
  if (panel::active())
    panel::changed(path);
  else
    refreshCurrent();
}
void pickDoc(wstring owner) {
  wchar_t p[32768]{};
  OPENFILENAMEW f{sizeof(f)};
  f.hwndOwner = win;
  f.lpstrFile = p;
  f.nMaxFile = ARRAYSIZE(p);
  f.Flags = OFN_FILEMUSTEXIST | OFN_DONTADDTORECENT | OFN_NOCHANGEDIR;
  modal = true;
  bool ok = GetOpenFileNameW(&f);
  modal = false;
  if (ok) {
    auto keys = owners(p);
    if (find(keys.begin(), keys.end(), owner) == keys.end())
      pinDoc(owner, p);
  }
  SetFocus(edit);
}
void openShell(wstring target) {
  if (!target.starts_with(L"shell:")) {
    run(target);
    return;
  }
  PIDLIST_ABSOLUTE pid = nullptr;
  if (FAILED(SHParseDisplayName(target.c_str(), nullptr, &pid, 0, nullptr))) {
    run(target);
    return;
  }
  SHELLEXECUTEINFOW info{sizeof(info)};
  info.fMask = SEE_MASK_IDLIST;
  info.lpIDList = pid;
  info.nShow = SW_SHOWNORMAL;
  hide();
  ShellExecuteExW(&info);
  CoTaskMemFree(pid);
}
struct Popup {
  HMENU top = CreatePopupMenu();
  vector<Action> actions;
  vector<HBITMAP> images;
  map<HMENU, wstring> pending;
  ~Popup() {
    DestroyMenu(top);
    for (auto b : images)
      DeleteObject(b);
  }
  void heading(HMENU m, const wstring &title) {
    if (GetMenuItemCount(m))
      AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, title.c_str());
  }
  void image(HMENU m, HICON ic) {
    if (!ic)
      return;
    int side = px(16);
    BITMAPINFO b{};
    auto &hdr = b.bmiHeader;
    hdr.biSize = sizeof(hdr);
    hdr.biWidth = side;
    hdr.biHeight = -side;
    hdr.biPlanes = 1;
    hdr.biBitCount = 32;
    void *data = nullptr;
    auto dc = CreateCompatibleDC(nullptr);
    auto bmp = CreateDIBSection(dc, &b, DIB_RGB_COLORS, &data, nullptr, 0);
    if (bmp) {
      auto old = SelectObject(dc, bmp);
      memset(data, 0, side * side * 4);
      DrawIconEx(dc, 0, 0, ic, side, side, 0, nullptr, DI_NORMAL);
      SelectObject(dc, old);
      MENUITEMINFOW info{sizeof(info)};
      info.fMask = MIIM_BITMAP;
      info.hbmpItem = bmp;
      SetMenuItemInfoW(m, GetMenuItemCount(m) - 1, TRUE, &info);
      images.push_back(bmp);
    }
    DeleteDC(dc);
  }
  void add(HMENU m, const wstring &text, Action action) {
    actions.push_back(move(action));
    auto t = documents::menuTitle(text);
    AppendMenuW(m, MF_STRING, actions.size(), t.c_str());
  }
  void branch(HMENU m, const wstring &name, const wstring &path) {
    HMENU sub = CreatePopupMenu();
    pending[sub] = path;
    AppendMenuW(m, MF_POPUP, UINT_PTR(sub), documents::menuTitle(name).c_str());
  }
  void populate(HMENU m) {
    auto it = pending.find(m);
    if (it == pending.end())
      return;
    auto target = it->second;
    pending.erase(it);
    add(m, L"打开此位置", [target] { openShell(target); });
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    catalog::ComPtr<IShellItem> parent;
    catalog::ComPtr<IEnumShellItems> iter;
    if (FAILED(SHCreateItemFromParsingName(target.c_str(), nullptr, IID_PPV_ARGS(&parent))) ||
        FAILED(parent->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&iter)))) {
      heading(m, L"无法读取此位置");
      return;
    }
    struct Child {
      wstring name, path;
      bool folder;
      catalog::ComPtr<IShellItem> shell;
    };
    vector<Child> children;
    catalog::ComPtr<IShellItem> child;
    while (children.size() < 256 &&
           iter->Next(1, child.ReleaseAndGetAddressOf(), nullptr) == S_OK) {
      SFGAOF flags = 0;
      child->GetAttributes(SFGAO_FOLDER | SFGAO_HIDDEN | SFGAO_STREAM | SFGAO_LINK, &flags);
      if (flags & SFGAO_HIDDEN)
        continue;
      PWSTR title = nullptr, p = nullptr;
      if (FAILED(child->GetDisplayName(SIGDN_NORMALDISPLAY, &title)))
        continue;
      if (SUCCEEDED(child->GetDisplayName(SIGDN_DESKTOPABSOLUTEPARSING, &p))) {
        bool folder = (flags & SFGAO_FOLDER) && !(flags & (SFGAO_STREAM | SFGAO_LINK));
        children.push_back({title, p, folder, child});
        CoTaskMemFree(p);
      }
      CoTaskMemFree(title);
    }
    stable_sort(children.begin(), children.end(), [](auto &a, auto &b) {
      return a.folder != b.folder ? a.folder > b.folder
                                  : (_wcsicmp(a.name.c_str(), b.name.c_str()) < 0);
    });
    for (auto &c : children) {
      if (c.folder)
        branch(m, c.name, c.path);
      else
        add(m, c.name, [p = c.path] { openShell(p); });
      PIDLIST_ABSOLUTE pid = nullptr;
      if (SUCCEEDED(SHGetIDListFromObject(c.shell.Get(), &pid))) {
        SHFILEINFOW info{};
        SHGetFileInfoW(reinterpret_cast<PCWSTR>(pid), 0, &info, sizeof(info),
                       SHGFI_PIDL | SHGFI_ICON | SHGFI_SMALLICON);
        image(m, info.hIcon);
        if (info.hIcon)
          DestroyIcon(info.hIcon);
        CoTaskMemFree(pid);
      }
    }
    if (children.empty())
      AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"空文件夹");
    if (children.size() == 256)
      add(m, L"在资源管理器中查看全部…", [target] { openShell(target); });
  }
  void group(HMENU m, const wstring &title, const vector<Item> &list) {
    if (list.empty())
      return;
    if (!title.empty())
      heading(m, title);
    for (auto &a : list) {
      add(m, a.name, [a] { launchItem(a); });
      image(m, icon(a, false));
    }
  }
  void manage(HMENU m, const wstring &owner, const vector<Item> &pinsList, vector<Item> options,
              bool aggregate = false) {
    if (!pinsList.empty()) {
      auto remove = CreatePopupMenu();
      for (auto &a : pinsList) {
        if (aggregate) {
          for (auto &key : owners(a.path))
            add(remove, a.name + L" — " + ownerLabel(key), [key, p = a.path] { pinDoc(key, p); });
        } else
          add(remove, a.name, [owner, p = a.path] { pinDoc(owner, p); });
      }
      AppendMenuW(m, MF_POPUP, UINT_PTR(remove), L"取消固定");
    }
    auto pin = CreatePopupMenu();
    add(pin, L"选择文件…", [owner] { pickDoc(owner); });
    for (auto &a : options) {
      auto keys = owners(a.path);
      if (find(keys.begin(), keys.end(), owner) != keys.end())
        continue;
      add(pin, a.name, [owner, p = a.path] { pinDoc(owner, p); });
    }
    AppendMenuW(m, MF_POPUP, UINT_PTR(pin), L"固定文档");
  }
  void place(HMENU m, const Entry &entry) {
    if (entry.kind == PinnedList) {
      group(m, L"固定程序", pins::entries);
      auto files = docsFor();
      group(m, L"固定文档", files);
      manage(m, L"", files, documents::recent(folder(FOLDERID_Recent), true), true);
    } else if (entry.kind == Settings) {
      for (auto &a : settings)
        if (a.path.starts_with(L"ms-settings:"))
          add(m, a.name, [a] { launchItem(a); });
    } else {
      pending[m] = entry.path;
      populate(m);
    }
  }
  int candidate = -1;
  ULONGLONG since = 0;
  bool switching = false;
  POINT initial{};
  void trackSwitch();
  void show(int row);
};
Popup *active = nullptr;
int hoverTarget = -1;
POINT dismissedAt{LONG_MIN, LONG_MIN};
bool arrowAt(int i, int x);
int underPointer() {
  POINT p{};
  if (!GetCursorPos(&p) || WindowFromPoint(p) != win)
    return -1;
  ScreenToClient(win, &p);
  int i = hit(MAKELPARAM(p.x, p.y));
  return arrowAt(i, p.x) ? i : -1;
}
// TrackPopupMenu captures mouse moves. Only switch after a dwell on another arrow.
void Popup::trackSwitch() {
  POINT p{};
  GetCursorPos(&p);
  if (initial.x == p.x && initial.y == p.y) {
    candidate = -1;
    return;
  }
  int next = underPointer();
  if (next != candidate) {
    candidate = next;
    since = GetTickCount64();
  } else if (next >= 0 && next != hover && GetTickCount64() - since >= 420) {
    switching = true;
    EndMenu();
  }
}
void Popup::show(int i) {
  if (bench || modal || active || i < 0 || i >= int(rows.size()))
    return;
  auto r = rows[i].r;
  POINT p{r.right, r.top};
  ClientToScreen(win, &p);
  KillTimer(win, 6);
  hoverTarget = -1;
  active = this;
  modal = true;
  hover = i;
  repaint();
  GetCursorPos(&initial);
  if (current.hoverOpen)
    SetTimer(win, 7, 60, nullptr);
  TPMPARAMS bounds{sizeof(bounds)};
  GetWindowRect(win, &bounds.rcExclude);
  integration::popupShortcut.active = true;
  int id = TrackPopupMenuEx(top, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN, p.x, p.y, win,
                            &bounds);
  integration::popupShortcut = {};
  KillTimer(win, 7);
  active = nullptr;
  GetCursorPos(&dismissedAt);
  modal = false;
  hover = -1;
  repaint();
  if (id > 0 && id <= int(actions.size()))
    actions[id - 1]();
  else if (GetForegroundWindow() != win)
    hide();
  else if (switching && underPointer() == candidate) {
    // Return from the native menu loop before opening the next popup.
    PostMessageW(win, WM_APP + 8, candidate, 0);
  } else
    SetFocus(edit);
}
void stopHover() {
  KillTimer(win, 6);
  hoverTarget = -1;
  GetCursorPos(&dismissedAt);
}
void go(int i, bool asLink) {
  if (bench || modal || i < 0 || i >= int(rows.size()))
    return;
  auto item = rows[i].item;
  if (appRow(i) || (placeRow(i) && item.key == L"recent" && item.type == Menu && !asLink)) {
    if (panel::active() && panel::view.app.path == item.path)
      panel::close();
    else
      panel::show(item, i, placeRow(i));
    return;
  }
  if (!placeRow(i))
    return;
  Popup pop;
  if (item.key == L"more") {
    auto v = visible();
    for (size_t n = rightSlots() - 1; n < v.size(); ++n) {
      auto entry = current.items[v[n]];
      if (entry.mode == Menu && entry.kind == RecentList)
        pop.add(pop.top, entry.name, [entry, i] { panel::show({entry.name}, i, true); });
      else if (entry.mode == Menu) {
        auto sub = CreatePopupMenu();
        AppendMenuW(pop.top, MF_POPUP, UINT_PTR(sub), documents::menuTitle(entry.name).c_str());
        if (entry.kind == Folder || entry.kind == Custom)
          pop.pending[sub] = entry.path;
        else
          pop.place(sub, entry);
      } else
        pop.add(pop.top, entry.name, [entry] {
          if (entry.kind == PinnedList) {
            expanded = all = true;
            page = 0;
            refresh();
          } else
            openShell(entry.path);
        });
    }
    pop.show(i);
    return;
  }
  auto it = find_if(current.items.begin(), current.items.end(),
                    [&](auto &e) { return e.path == item.path; });
  if (it == current.items.end())
    return;
  if (it->mode == Menu && !asLink) {
    pop.place(pop.top, *it);
    pop.show(i);
    return;
  }
  if (it->kind == PinnedList) {
    expanded = all = true;
    page = 0;
    refresh();
  } else
    openShell(it->path);
}
bool arrowAt(int i, int x) {
  if (!showArrow(i) && !(placeRow(i) && rows[i].item.type == Menu))
    return false;
  if (placeRow(i))
    return true;
  int right = arrowRight(rows[i]);
  return x >= right - px(24) && x < right;
}
void watch(int i, int x) {
  int next = (!modal && !bench && current.hoverOpen && pressed < 0 && arrowAt(i, x)) ? i : -1;
  if (panel::active() && next == panel::view.anchor)
    next = -1;
  POINT p{};
  if (GetCursorPos(&p) && p.x == dismissedAt.x && p.y == dismissedAt.y)
    next = -1;
  else
    dismissedAt = {LONG_MIN, LONG_MIN};
  if (next == hoverTarget)
    return;
  KillTimer(win, 6);
  hoverTarget = next;
  if (next >= 0)
    SetTimer(win, 6, 420, nullptr);
}
} // namespace places
