#pragma once
int pressed = -1, drop = -1;
bool dragging = false;
POINT pointerStart{};
wstring pressedPath;
int pressedAction = -1;
bool homeSlot(int i) {
  return query.empty() && !all && i >= 0 && i < pins::limit() && i < int(pins::entries.size());
}
void cancelDrag() {
  pressed = drop = -1;
  dragging = false;
  pressedPath.clear();
  pressedAction = -1;
  if (GetCapture() == win)
    ReleaseCapture();
  repaint();
}
void applyPins(bool success, int focus) {
  if (!success) {
    modal = true;
    MessageBoxW(win, L"无法保存固定列表。请检查本地应用数据目录的写入权限。", L"CoShell",
                MB_ICONWARNING);
    modal = false;
    return;
  }
  refresh();
  documents::requestArrows(true);
  keyboardSelection = true;
  if (homeSlot(focus))
    sel = focus;
  SetFocus(edit);
}
void beginClick(LPARAM l) {
  SetFocus(edit);
  pressed = hit(l);
  if (pressed < 0)
    return;
  hover = pressed;
  pointerStart = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
  pressedPath = rows[pressed].item.path;
  pressedAction = rows[pressed].action;
  SetCapture(win);
  repaint();
}
void trackDrag(LPARAM l) {
  if (!homeSlot(pressed) || GetCapture() != win)
    return;
  if (!dragging && abs(GET_X_LPARAM(l) - pointerStart.x) < px(5) &&
      abs(GET_Y_LPARAM(l) - pointerStart.y) < px(5))
    return;
  dragging = true;
  int i = hit(l);
  drop = homeSlot(i) ? i : -1;
  SetCursor(LoadCursorW(nullptr, drop < 0 ? IDC_NO : IDC_SIZEALL));
  repaint();
}
void finishClick(LPARAM l) {
  int from = pressed, to = hit(l);
  bool moved = dragging;
  bool valid = from >= 0 && from < int(rows.size()) && pressedAction == rows[from].action &&
               pressedPath == rows[from].item.path;
  cancelDrag();
  if (!valid)
    return;
  if (moved) {
    if (homeSlot(from) && homeSlot(to) && from != to)
      applyPins(pins::moveItem(from, to), to);
  } else if (from == to)
    activate(from);
}
void pinCommand(int id, const Item &item) {
  auto next = pins::entries;
  int index = pins::findPath(item.path);
  if (id == 2 && index >= 0)
    next.erase(next.begin() + index);
  else if (id == 3 || id == 4) {
    int target = index + (id == 3 ? -1 : 1);
    applyPins(pins::moveItem(index, target), target);
    return;
  } else if (id == 5 && index < 0 && int(next.size()) < pins::limit())
    next.push_back(item);
  else if (index < 0 && id >= 100 && id < 100 + min(pins::limit(), int(next.size())))
    next[id - 100] = item;
  else
    return;
  applyPins(pins::save(next), min(index, int(next.size()) - 1));
}

void contextMenu(int i, POINT pt) {
  if (bench || i < 0 || i >= int(rows.size()) || rows[i].action != Launch)
    return;
  places::stopHover();
  auto item = rows[i].item;
  if (item.type == 1)
    return;
  auto next = pins::entries;
  int index = pins::findPath(item.path);
  HMENU menu = CreatePopupMenu();
  AppendMenuW(menu, MF_STRING, 1, L"打开");
  bool packaged = catalog::packaged(item);
  if (!packaged && (item.type == 0 || lower(fs::path(item.path).extension().wstring()) == L".exe"))
    AppendMenuW(menu, MF_STRING, 7, L"以管理员身份运行");
  vector<Item> recent, frequent;
  if (item.type == 0) {
    AppendMenuW(menu, MF_STRING, 9, L"重命名\tF2");
    if (library::external(item))
      AppendMenuW(menu, MF_STRING, 11, L"从 CoShell 移除（保留文件）");
    if (places::appRow(i))
      AppendMenuW(menu, MF_STRING, 13, L"文档列表\t→");
    if (!query.empty() && places::current.recent)
      recent = documents::jumps(item, ADLT_RECENT);
    if (!query.empty() && places::current.frequent)
      frequent = documents::jumps(item, ADLT_FREQUENT);
    if (!recent.empty())
      AppendMenuW(menu, MF_POPUP, UINT_PTR(documents::menu(recent, 200)), L"最近打开");
    if (!frequent.empty())
      AppendMenuW(menu, MF_POPUP, UINT_PTR(documents::menu(frequent, 300)), L"经常打开");
    if (index >= 0) {
      AppendMenuW(menu, MF_STRING, 2, L"取消固定");
      if (homeSlot(i)) {
        if (index > 0)
          AppendMenuW(menu, MF_STRING, 3, L"上移\tCtrl + ↑");
        if (homeSlot(index + 1))
          AppendMenuW(menu, MF_STRING, 4, L"下移\tCtrl + ↓");
      }
    } else if (int(next.size()) < pins::limit())
      AppendMenuW(menu, MF_STRING, 5, L"固定到首页");
    else {
      auto replaceMenu = CreatePopupMenu();
      for (int j = 0; j < pins::limit(); ++j) {
        auto s = to_wstring(j + 1) + L"   " + next[j].name;
        AppendMenuW(replaceMenu, MF_STRING, 100 + j, documents::menuTitle(s).c_str());
      }
      AppendMenuW(menu, MF_POPUP, UINT_PTR(replaceMenu), L"替换首页固定项");
    }
  }
  vector<wstring> owners;
  constexpr int unpinBase = 400;
  if (item.type == 3) {
    owners = places::owners(item.path);
    if (find(owners.begin(), owners.end(), L"") == owners.end())
      AppendMenuW(menu, MF_STRING, 12, L"全局固定此文档");
    if (!owners.empty()) {
      auto remove = CreatePopupMenu();
      for (int j = 0; j < int(owners.size()); ++j)
        AppendMenuW(remove, MF_STRING, unpinBase + j,
                    documents::menuTitle(places::ownerLabel(owners[j])).c_str());
      AppendMenuW(menu, MF_POPUP, UINT_PTR(remove), L"取消固定此文档");
    }
  }
  if (!packaged) {
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 10, L"复制路径");
    AppendMenuW(menu, MF_STRING, 6, L"打开所在位置");
    AppendMenuW(menu, MF_STRING, 8, L"属性");
  }
  modal = true;
  int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, win, nullptr);
  DestroyMenu(menu);
  modal = false;
  if (!id) {
    places::stopHover();
    if (GetForegroundWindow() != win)
      hide();
    else
      SetFocus(edit);
    return;
  }
  if (id == 13) {
    panel::show(item, i);
    return;
  }
  if (id == 12 || (id >= unpinBase && id - unpinBase < int(owners.size()))) {
    places::pinDoc(id == 12 ? L"" : owners[id - unpinBase], item.path);
    return;
  }
  if (id == 11) {
    if (!library::forget(item))
      MessageBoxW(win, L"无法保存程序目录。", L"CoShell", MB_ICONWARNING);
    page = min(page, max(0, (int(apps.size()) - 1) / pins::limit()));
    refresh();
    return;
  }
  if (id == 9) {
    shortcuts::rename(item);
    return;
  }
  if (id == 10) {
    documents::copyPath(item.path);
    return;
  }
  if (id >= 200 && id < 200 + int(recent.size())) {
    run(recent[id - 200].path);
    return;
  }
  if (id >= 300 && id < 300 + int(frequent.size())) {
    run(frequent[id - 300].path);
    return;
  }
  if (id == 1) {
    launchItem(item);
    return;
  }
  if ((id == 7 || id == 8) && !packaged) {
    hide();
    SHELLEXECUTEINFOW info{sizeof(info)};
    info.fMask = SEE_MASK_INVOKEIDLIST | SEE_MASK_FLAG_NO_UI;
    info.lpVerb = id == 7 ? L"runas" : L"properties";
    info.lpFile = item.path.c_str();
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info) && GetLastError() != ERROR_CANCELLED)
      MessageBoxW(nullptr, L"此项目不支持所选操作。", L"CoShell", MB_ICONINFORMATION);
    return;
  }
  if (id == 6) {
    auto pidl = ILCreateFromPathW(item.path.c_str());
    if (pidl) {
      hide();
      auto hr = SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
      ILFree(pidl);
      if (SUCCEEDED(hr))
        return;
    }
    run(fs::path(item.path).parent_path().wstring());
    return;
  }
  pinCommand(id, item);
}
