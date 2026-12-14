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
    SFGAOF attributes = 0;
    if (SUCCEEDED(items->GetAt(i, IID_PPV_ARGS(&entry)))) {
      PWSTR p = nullptr;
      if (SUCCEEDED(entry->GetDisplayName(SIGDN_FILESYSPATH, &p)) && p) {
        path = p;
        CoTaskMemFree(p);
        entry->GetAttributes(SFGAO_FOLDER | SFGAO_STREAM, &attributes);
      }
    } else {
      ComPtr<IShellLinkW> link;
      wchar_t buf[MAX_PATH]{};
      if (SUCCEEDED(items->GetAt(i, IID_PPV_ARGS(&link))) &&
          link->GetPath(buf, MAX_PATH, nullptr, SLGP_RAWPATH) == S_OK)
        path = buf;
    }
    auto ext = lower(fs::path(path).extension().wstring());
    if (!path.empty() && ext != L".exe" && ext != L".lnk" && fs::path(path).is_absolute()) {
      hits.push_back({fs::path(path).filename().wstring(), path, L"", 3});
      hits.back().directory = (attributes & SFGAO_FOLDER) && !(attributes & SFGAO_STREAM);
    }
  }
  return hits;
}
// Probe only the ten home slots on a worker after AppsFolder has merged.
// Cache availability, never filenames. Opening a list always reads fresh data.
future<map<wstring, int>> probe;
ULONGLONG lastProbe = 0;
int lastMask = 0;
bool probeAgain = false;
void requestArrows(bool force = false) {
  if (smoke || catalog::job.valid())
    return;
  int requested = (places::current.recent ? 1 : 0) | (places::current.frequent ? 2 : 0);
  if (probe.valid()) {
    probeAgain |= force || requested != lastMask;
    return;
  }
  if (!force && lastMask == requested && GetTickCount64() - lastProbe < 10000)
    return;
  bool recent = places::current.recent, frequent = places::current.frequent;
  if ((!recent && !frequent) || pins::entries.empty())
    return;
  lastProbe = GetTickCount64();
  lastMask = requested;
  probe = async(launch::async, [items = pins::entries, recent, frequent] {
    map<wstring, int> result;
    if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
      for (auto &item : items) {
        int mask = 0;
        if (recent && !jumps(item, ADLT_RECENT).empty())
          mask |= 1;
        if (frequent && !jumps(item, ADLT_FREQUENT).empty())
          mask |= 2;
        result[item.path] = mask;
      }
      CoUninitialize();
    }
    return result;
  });
  SetTimer(win, 10, 50, nullptr);
}
void collectArrows() {
  if (!probe.valid() || probe.wait_for(chrono::seconds(0)) != future_status::ready)
    return;
  KillTimer(win, 10);
  auto result = probe.get();
  if (probeAgain) {
    probeAgain = false;
    requestArrows(true);
    return;
  }
  if (places::available != result) {
    places::available = move(result);
    repaint();
  }
}
// The Recent folder owns these shortcuts. Persist only filesystem targets.
wstring linkTarget(const fs::path &path) {
  ComPtr<IShellLinkW> link;
  ComPtr<IPersistFile> file;
  wchar_t target[32768]{};
  if (FAILED(
          CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) ||
      FAILED(link.As(&file)) || FAILED(file->Load(path.c_str(), STGM_READ)) ||
      link->GetPath(target, ARRAYSIZE(target), nullptr, 0) != S_OK ||
      !fs::path(target).is_absolute())
    return {};
  return target;
}
vector<Item> recent(const wstring &root = folder(FOLDERID_Recent), bool targets = false) {
  vector<Item> hits;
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
    auto path = targets ? linkTarget(p) : p.wstring();
    if (!path.empty() && none_of(hits.begin(), hits.end(),
                                 [&](auto &a) { return !_wcsicmp(a.path.c_str(), path.c_str()); }))
      hits.push_back({p.stem().wstring(), path, L"", 3});
  }
  return hits;
}
wstring escaped(wstring text) {
  for (size_t i = 0; (i = text.find(L'&', i)) != wstring::npos; i += 2)
    text.insert(i, 1, L'&');
  return text;
}
// Reserve room for native checkmarks, icons and submenu arrows. Only shorten
// the displayed caption, never the path or the command's captured Item.
int menuTextWidth() {
  MONITORINFO monitor{sizeof(monitor)};
  int width = px(288);
  if (GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &monitor))
    width = min(width, max(px(80), int(monitor.rcWork.right - monitor.rcWork.left) / 2 - px(96)));
  return width;
}
wstring shorten(wstring text, int limit) {
  for (auto &ch : text)
    if (ch < L' ')
      ch = L' ';
  HDC dc = GetDC(win);
  auto old = SelectObject(dc, menuFont ? menuFont : normal);
  auto fits = [&](const wstring &s) {
    SIZE size{};
    return GetTextExtentPoint32W(dc, s.c_str(), int(s.size()), &size) && size.cx <= limit;
  };
  if (!fits(text)) {
    // Similar document names often differ only by a timestamp at the end.
    size_t low = 0, high = text.size();
    wstring best = L"…";
    while (low + 1 < high) {
      size_t keep = (low + high) / 2;
      size_t tail = text.size() - keep / 3, head = keep - keep / 3;
      if (head && IS_HIGH_SURROGATE(text[head - 1]))
        --head;
      if (tail < text.size() && IS_LOW_SURROGATE(text[tail]))
        ++tail;
      auto candidate = text.substr(0, head) + L"…" + text.substr(tail);
      if (fits(candidate)) {
        low = keep;
        best = move(candidate);
      } else
        high = keep;
    }
    text = move(best);
  }
  SelectObject(dc, old);
  ReleaseDC(win, dc);
  return text;
}
wstring menuTitle(wstring text) { return escaped(shorten(move(text), menuTextWidth())); }
HMENU menu(const vector<Item> &list, int first) {
  HMENU m = CreatePopupMenu();
  if (list.empty())
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"没有可用项目");
  int i = 0;
  for (auto &item : list) {
    auto title = menuTitle(item.name);
    AppendMenuW(m, MF_STRING, first + i++, title.c_str());
  }
  return m;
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
