#pragma once
namespace places {
enum Mode { Hidden, Link, Menu };
enum Kind { Folder, RecentList, PinnedList, Settings, Custom };
struct Entry {
  wstring name, path;
  int mode = Hidden, kind = Folder;
};
struct Config {
  vector<Entry> items;
  bool hoverOpen = true, pinned = true, recent = true, frequent = false;
};
Config current;
fs::path root;
map<wstring, vector<wstring>> favorites;
Config defaults() {
  Config c;
  auto add = [&](wstring name, wstring path, int mode = Hidden, int kind = Folder) {
    if (!path.empty() || kind == PinnedList)
      c.items.push_back({name, path, mode, kind});
  };
  add(L"下载", folder(FOLDERID_Downloads), Link);
  add(L"桌面", folder(FOLDERID_Desktop), Menu);
  add(L"回收站", L"shell:RecycleBinFolder", Link);
  add(L"启动", folder(FOLDERID_Startup), Link);
  for (auto path : {LR"(E:\Tools\工具)", LR"(E:\WorkSpace\script)", LR"(E:\Tools\沙箱)"}) {
    error_code ec;
    if (fs::is_directory(path, ec))
      add(fs::path(path).filename().wstring(), path, Menu, Custom);
  }
  add(L"最近项目", folder(FOLDERID_Recent), Hidden, RecentList);
  add(L"固定项目", L"", Hidden, PinnedList);
  add(L"控制面板", L"shell:ControlPanelFolder", Link);
  add(L"设置", L"ms-settings:", Link, Settings);
  add(L"用户文件夹", folder(FOLDERID_Profile));
  add(L"文档", folder(FOLDERID_Documents));
  add(L"图片", folder(FOLDERID_Pictures));
  add(L"音乐", folder(FOLDERID_Music));
  add(L"视频", folder(FOLDERID_Videos));
  add(L"此电脑", L"shell:MyComputerFolder");
  add(L"网络", L"shell:NetworkPlacesFolder");
  add(L"Windows 工具", folder(FOLDERID_CommonAdminTools));
  return c;
}
bool atomicWrite(const fs::path &file, const string &data) {
  if (root.empty())
    return false;
  error_code ec;
  fs::create_directories(root, ec);
  if (ec)
    return false;
  auto tmp = file;
  tmp += L".tmp";
  ofstream out(tmp, ios::binary | ios::trunc);
  out << data;
  out.close();
  return out &&
         MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
bool save(const Config &c) {
  ostringstream out;
  out << c.hoverOpen << ' ' << c.pinned << ' ' << c.recent << ' ' << c.frequent << '\n';
  for (auto &e : c.items)
    out << e.mode << ' ' << e.kind << ' ' << quoted(library::encode(e.name)) << ' '
        << quoted(library::encode(e.path)) << '\n';
  return atomicWrite(root / L"places.txt", out.str());
}
void load() {
  Config c;
  ifstream in(root / L"places.txt", ios::binary);
  int mode, kind;
  string name, path;
  if (in >> c.hoverOpen >> c.pinned >> c.recent >> c.frequent)
    while (in >> mode >> kind >> quoted(name) >> quoted(path)) {
      if (mode >= Hidden && mode <= Menu && kind >= Folder && kind <= Custom && !name.empty())
        c.items.push_back({library::decode(name), library::decode(path), mode, kind});
    }
  current = c.items.empty() ? defaults() : move(c);
  favorites.clear();
  ifstream docStream(root / L"favorites.txt", ios::binary);
  while (docStream >> quoted(name) >> quoted(path)) {
    auto value = library::decode(path);
    if (!value.empty() && fs::path(value).is_absolute())
      favorites[library::decode(name)].push_back(value);
  }
}
bool samePath(const wstring &a, const wstring &b) { return !_wcsicmp(a.c_str(), b.c_str()); }
vector<wstring> owners(const wstring &path) {
  vector<wstring> result;
  for (auto &[owner, files] : favorites)
    if (any_of(files.begin(), files.end(), [&](auto &p) { return samePath(p, path); }))
      result.push_back(owner);
  return result;
}
wstring ownerLabel(const wstring &owner) {
  if (owner.empty())
    return L"全局";
  for (auto &app : apps)
    if (app.path == owner)
      return app.name + L" （" + owner + L"）";
  return owner;
}
bool toggle(const wstring &key, const wstring &path) {
  auto copy = favorites;
  auto &values = copy[key];
  auto it = find_if(values.begin(), values.end(), [&](auto &p) { return samePath(p, path); });
  if (it == values.end())
    values.push_back(path);
  else
    erase_if(values, [&](auto &p) { return samePath(p, path); });
  if (values.empty())
    copy.erase(key);
  ostringstream out;
  for (auto &[app, files] : copy)
    for (auto &f : files)
      out << quoted(library::encode(app)) << ' ' << quoted(library::encode(f)) << '\n';
  if (!atomicWrite(root / L"favorites.txt", out.str()))
    return false;
  favorites = move(copy);
  return true;
}
vector<Item> docsFor(const wstring *app = nullptr) {
  vector<Item> items;
  for (auto &[k, paths] : favorites)
    if (!app || k == *app)
      for (auto &path : paths) {
        if (none_of(items.begin(), items.end(), [&](auto &a) { return samePath(a.path, path); }))
          items.push_back({fs::path(path).filename().wstring(), path, L"", 3});
      }
  return items;
}
vector<Item> inlineList;
bool expanded = false;
void syncView() {
  if (!expanded)
    return;
  inlineList = pins::entries;
  auto files = docsFor();
  inlineList.insert(inlineList.end(), files.begin(), files.end());
  page = min(page, max(0, (int(inlineList.size()) - 1) / pins::limit()));
}
void resetView() {
  expanded = false;
  inlineList.clear();
}
const vector<Item> &listing() { return expanded ? inlineList : apps; }
vector<int> visible() {
  vector<int> result;
  int i = 0;
  for (auto &e : current.items) {
    if (e.mode != Hidden)
      result.push_back(i);
    ++i;
  }
  return result;
}
bool arrows() { return current.pinned || current.recent || current.frequent; }
bool appRow(int i) {
  return i >= 0 && i < int(rows.size()) && rows[i].action == Launch && rows[i].item.type == 0 &&
         query.empty() && arrows();
}
// Only advertise a flyout when it has content. Explicit keyboard and
// context-menu commands can still open an empty list to pin its first file.
map<wstring, int> available;
bool showArrow(int i) {
  if (!appRow(i))
    return false;
  if (all)
    return expanded;
  auto &path = rows[i].item.path;
  if (current.pinned && favorites.contains(path))
    return true;
  auto found = available.find(path);
  int mask = (current.recent ? 1 : 0) | (current.frequent ? 2 : 0);
  return found != available.end() && (found->second & mask);
}
bool showsPin(const Row &row) {
  return row.action == Launch && row.item.type == 0 && (!query.empty() || expanded) &&
         pins::findPath(row.item.path) >= 0;
}
int arrowRight(const Row &row) { return row.r.right - (showsPin(row) ? px(22) : 0); }
bool placeRow(int i) { return i >= 0 && i < int(rows.size()) && rows[i].action == Place; }
bool hasMenu(int i) { return appRow(i) || (placeRow(i) && rows[i].item.type == Menu); }
void drawRow(HDC dc, const Row &row) {
  auto r = row.r;
  bool arrow = row.item.type == Menu;
  auto text = row.item.name;
  if (row.item.path == downloads || row.item.path == L"shell:ControlPanelFolder") {
    int y = row.item.path == downloads ? r.bottom + px(1) : r.top - px(2);
    fill(dc, {px(267), y, px(400), y + px(1)}, RGB(216, 216, 216));
  }
  auto icon = L"\uE8B7";
  if (row.item.key == L"recent")
    icon = L"\uE81C";
  if (row.item.key == L"pins")
    icon = L"\uE718";
  if (row.item.key == L"settings")
    icon = L"\uE713";
  if (row.item.key == L"more")
    icon = L"\uE8FD";
  if (row.item.path == L"shell:ControlPanelFolder")
    icon = L"\uE9E9";
  if (row.item.path == downloads)
    icon = L"\uE896";
  if (appearance::current.placeIcons)
    label(dc, {r.left + px(2), r.top, r.left + px(23), r.bottom}, icon, ink, symbolFont, true);
  if (arrow)
    label(dc, {r.right - px(13), r.top, r.right, r.bottom}, L"\uE76C", ink, arrowFont, true);
  r.left += px(appearance::current.placeIcons ? 29 : 5);
  r.right -= px(arrow ? 20 : 3);
  label(dc, r, text, ink, menuFont);
}
} // namespace places
