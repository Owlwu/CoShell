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
  refreshCurrent();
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
    auto t = documents::escaped(text);
    AppendMenuW(m, MF_STRING, actions.size(), t.c_str());
  }
  void branch(HMENU m, const wstring &name, const wstring &path) {
    HMENU sub = CreatePopupMenu();
    pending[sub] = path;
    AppendMenuW(m, MF_POPUP, UINT_PTR(sub), documents::escaped(name).c_str());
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
  void manage(HMENU m, const wstring &owner, const vector<Item> &pinsList, vector<Item> options) {
    if (!pinsList.empty()) {
      auto remove = CreatePopupMenu();
      for (auto &a : pinsList)
        add(remove, a.name, [owner, p = a.path] { pinDoc(owner, p); });
      AppendMenuW(m, MF_POPUP, UINT_PTR(remove), L"取消固定");
    }
    auto pin = CreatePopupMenu();
    add(pin, L"选择文件…", [owner] {
      wchar_t p[32768]{};
      OPENFILENAMEW f{sizeof(f)};
      f.hwndOwner = win;
      f.lpstrFile = p;
      f.nMaxFile = 32768;
      f.Flags = OFN_FILEMUSTEXIST | OFN_DONTADDTORECENT | OFN_NOCHANGEDIR;
      modal = true;
      bool ok = GetOpenFileNameW(&f);
      modal = false;
      if (ok) {
        auto &list = favorites[owner];
        if (find(list.begin(), list.end(), p) == list.end())
          pinDoc(owner, p);
      }
    });
    for (auto &a : options) {
      if (any_of(pinsList.begin(), pinsList.end(), [&](auto &b) { return b.path == a.path; }))
        continue;
      add(pin, a.name, [owner, p = a.path] { pinDoc(owner, p); });
    }
    AppendMenuW(m, MF_POPUP, UINT_PTR(pin), L"固定文档");
  }
  void jumps(const Item &app) {
    auto pinned = docsFor(&app.path);
    vector<Item> recent, frequent;
    if (current.recent)
      recent = documents::jumps(app, ADLT_RECENT);
    if (current.frequent)
      frequent = documents::jumps(app, ADLT_FREQUENT);
    if (current.pinned) {
      group(top, L"固定项目", pinned);
      auto filtered = [&](const Item &a) {
        return any_of(pinned.begin(), pinned.end(), [&](auto &b) { return a.path == b.path; });
      };
      erase_if(recent, filtered);
      erase_if(frequent, filtered);
    }
    group(top, L"最近打开", recent);
    group(top, L"经常打开", frequent);
    if (!GetMenuItemCount(top))
      heading(top, L"暂无文档");
    AppendMenuW(top, MF_SEPARATOR, 0, nullptr);
    if (current.pinned) {
      for (auto &a : frequent)
        if (none_of(recent.begin(), recent.end(), [&](auto &b) { return b.path == a.path; }))
          recent.push_back(a);
      manage(top, app.path, pinned, recent);
    }
    add(top, L"打开 " + app.name, [app] { launchItem(app); });
  }
  void place(HMENU m, const Entry &entry) {
    if (entry.kind == RecentList) {
      group(m, L"最近打开", documents::recent());
      add(m, L"打开最近项目文件夹", [p = entry.path] { run(p); });
    } else if (entry.kind == PinnedList) {
      group(m, L"固定程序", pins::entries);
      group(m, L"固定文档", docsFor());
      auto own = docsFor(&empty);
      manage(m, L"", own, documents::recent());
    } else if (entry.kind == Settings) {
      for (auto &a : settings)
        if (a.path.starts_with(L"ms-settings:"))
          add(m, a.name, [a] { launchItem(a); });
    } else {
      pending[m] = entry.path;
      populate(m);
    }
  }
  wstring empty;
  void show(int row);
};
Popup *active = nullptr;
int hoverTarget = -1;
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
  int id = TrackPopupMenuEx(top, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_LEFTALIGN, p.x, p.y, win,
                            nullptr);
  active = nullptr;
  modal = false;
  hover = -1;
  repaint();
  if (id > 0 && id <= int(actions.size()))
    actions[id - 1]();
  else if (GetForegroundWindow() != win)
    hide();
}
void go(int i, bool asLink) {
  if (bench || modal || i < 0 || i >= int(rows.size()))
    return;
  auto item = rows[i].item;
  Popup pop;
  if (appRow(i)) {
    pop.jumps(item);
    pop.show(i);
    return;
  }
  if (!placeRow(i))
    return;
  if (item.key == L"more") {
    auto v = visible();
    for (size_t n = 10; n < v.size(); ++n) {
      auto entry = current.items[v[n]];
      if (entry.mode == Menu) {
        auto sub = CreatePopupMenu();
        AppendMenuW(pop.top, MF_POPUP, UINT_PTR(sub), documents::escaped(entry.name).c_str());
        if (entry.kind == Folder || entry.kind == Custom)
          pop.pending[sub] = entry.path;
        else
          pop.place(sub, entry);
      } else
        pop.add(pop.top, entry.name, [entry] {
          if (entry.kind == PinnedList) {
            inlineList = pins::entries;
            auto files = docsFor();
            inlineList.insert(inlineList.end(), files.begin(), files.end());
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
    inlineList = pins::entries;
    auto files = docsFor();
    inlineList.insert(inlineList.end(), files.begin(), files.end());
    expanded = all = true;
    page = 0;
    refresh();
  } else
    openShell(it->path);
}
bool arrowAt(int i, int x) { return hasMenu(i) && (placeRow(i) || x >= rows[i].r.right - px(24)); }
void watch(int i, int x) {
  int next = (!modal && !bench && current.hoverOpen && pressed < 0 && arrowAt(i, x)) ? i : -1;
  if (next == hoverTarget)
    return;
  KillTimer(win, 6);
  hoverTarget = next;
  if (next >= 0)
    SetTimer(win, 6, 420, nullptr);
}
} // namespace places
