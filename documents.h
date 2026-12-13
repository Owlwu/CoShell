#pragma once
#include <objectarray.h>
namespace documents {
using Microsoft::WRL::ComPtr;
wstring appId(const Item &a) {
  if (catalog::packaged(a))
    return a.path.substr(catalog::prefix.size());
  if (!catalog::job.valid()) {
    auto it = catalog::desktopIds.find(lower(a.path));
    if (it != catalog::desktopIds.end())
      return it->second;
  }
  ComPtr<IShellItem2> item;
  PWSTR p = nullptr;
  if (FAILED(SHCreateItemFromParsingName(a.path.c_str(), nullptr, IID_PPV_ARGS(&item))) ||
      FAILED(item->GetString(PKEY_AppUserModel_ID, &p)) || !p)
    return {};
  wstring id(p);
  CoTaskMemFree(p);
  return id;
}
vector<Item> jumps(const Item &a, APPDOCLISTTYPE mode) {
  vector<Item> hits;
  auto id = appId(a);
  if (id.empty())
    return hits;
  ComPtr<IApplicationDocumentLists> lists;
  ComPtr<IObjectArray> items;
  if (FAILED(CoCreateInstance(CLSID_ApplicationDocumentLists, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&lists))) ||
      FAILED(lists->SetAppID(id.c_str())) || FAILED(lists->GetList(mode, 13, IID_PPV_ARGS(&items))))
    return hits;
  UINT count = 0;
  items->GetCount(&count);
  for (UINT i = 0; i < count && hits.size() < 13; ++i) {
    ComPtr<IShellItem> entry;
    wstring path;
    if (SUCCEEDED(items->GetAt(i, IID_PPV_ARGS(&entry)))) {
      PWSTR p = nullptr;
      if (SUCCEEDED(entry->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
        path = p;
        CoTaskMemFree(p);
      }
    } else {
      ComPtr<IShellLinkW> link;
      wchar_t buf[MAX_PATH]{};
      if (SUCCEEDED(items->GetAt(i, IID_PPV_ARGS(&link))) &&
          link->GetPath(buf, MAX_PATH, nullptr, SLGP_RAWPATH) == S_OK)
        path = buf;
    }
    auto ext = lower(fs::path(path).extension().wstring());
    if (!path.empty() && ext != L".exe" && ext != L".lnk" && fs::path(path).is_absolute())
      hits.push_back({fs::path(path).filename().wstring(), path, L"", 3});
  }
  return hits;
}
vector<Item> recent() {
  vector<Item> hits;
  auto root = folder(FOLDERID_Recent);
  if (root.empty())
    return hits;
  vector<pair<fs::file_time_type, fs::path>> links;
  error_code ec;
  for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
    auto p = it->path();
    if (lower(p.extension().wstring()) != L".lnk")
      continue;
    error_code err;
    auto when = it->last_write_time(err);
    if (!err)
      links.emplace_back(when, p);
  }
  sort(links.rbegin(), links.rend());
  for (auto &entry : links) {
    if (hits.size() >= 13)
      break;
    auto &p = entry.second;
    hits.push_back({p.stem().wstring(), p.wstring(), L"", 3});
  }
  return hits;
}
wstring escaped(wstring text) {
  for (size_t i = 0; (i = text.find(L'&', i)) != wstring::npos; i += 2)
    text.insert(i, 1, L'&');
  return text;
}
HMENU menu(const vector<Item> &list, int first) {
  HMENU m = CreatePopupMenu();
  if (list.empty())
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"没有可用项目");
  int i = 0;
  for (auto &item : list) {
    auto title = escaped(item.name);
    AppendMenuW(m, MF_STRING, first + i++, title.c_str());
  }
  return m;
}
void openRecent() {
  auto hits = recent();
  auto m = menu(hits, 1);
  RECT r;
  GetWindowRect(win, &r);
  modal = true;
  int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, r.left + px(270), r.top + px(185), 0,
                          win, nullptr);
  DestroyMenu(m);
  modal = false;
  if (id > 0 && id <= int(hits.size()))
    run(hits[id - 1].path);
}
bool copyPath(const wstring &text) {
  auto bytes = (text.size() + 1) * sizeof(wchar_t);
  auto handle = GlobalAlloc(GMEM_MOVEABLE, bytes);
  if (!handle)
    return false;
  auto dest = GlobalLock(handle);
  if (!dest) {
    GlobalFree(handle);
    return false;
  }
  memcpy(dest, text.c_str(), bytes);
  GlobalUnlock(handle);
  bool ok = false;
  if (OpenClipboard(win)) {
    if (EmptyClipboard())
      ok = SetClipboardData(CF_UNICODETEXT, handle) != nullptr;
    CloseClipboard();
  }
  if (!ok)
    GlobalFree(handle);
  return ok;
}
} // namespace documents
