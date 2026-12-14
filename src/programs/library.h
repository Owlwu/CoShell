#pragma once
#include <iomanip>
#include <sstream>
namespace library {
// Persist references and display names only. Never change the source shortcut.
struct Entry {
  wstring label;
  bool external = false;
};
map<wstring, Entry> records;
fs::path file;
wstring decode(const string &s) {
  if (s.empty())
    return {};
  int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
  wstring out(n, 0);
  if (n)
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), out.data(), n);
  return out;
}
string encode(const wstring &s) {
  if (s.empty())
    return {};
  int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0,
                              nullptr, nullptr);
  string out(n, 0);
  if (n)
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, s.data(), int(s.size()), out.data(), n,
                        nullptr, nullptr);
  return out;
}
bool acceptable(const fs::path &p) {
  auto ext = lower(p.extension().wstring());
  if ((ext != L".lnk" && ext != L".exe") || !p.is_absolute() || p.native().starts_with(L"\\\\"))
    return false;
  error_code ec;
  return fs::is_regular_file(p, ec);
}
bool write(const wstring &path, Entry e) {
  if (file.empty())
    return false;
  auto next = records;
  if (e.external || !e.label.empty())
    next[path] = e;
  else
    next.erase(path);
  error_code ec;
  fs::create_directories(file.parent_path(), ec);
  if (ec)
    return false;
  auto tmp = file;
  tmp += L".tmp";
  ofstream out(tmp, ios::binary | ios::trunc);
  if (!out)
    return false;
  for (auto &[p, v] : next)
    out << v.external << " " << quoted(encode(p)) << " " << quoted(encode(v.label)) << "\n";
  out.close();
  if (!out ||
      !MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    return false;
  records = move(next);
  return true;
}
void apply(Item &a) {
  auto it = records.find(a.path);
  if (it == records.end() || it->second.label.empty() || a.name == it->second.label)
    return;
  a.original = a.name;
  a.name = it->second.label;
  search::prepare(a);
}
void read() {
  records.clear();
  ifstream in(file, ios::binary);
  string line;
  while (getline(in, line)) {
    if (line.size() > 150000)
      continue;
    istringstream row(line);
    string p, label;
    bool external;
    if (!(row >> external >> quoted(p) >> quoted(label)))
      continue;
    auto path = decode(p), name = decode(label);
    if (path.empty() || path.find(L'\0') != wstring::npos || name.size() > 64)
      continue;
    records[path] = {name, external};
    if (external && acceptable(path) && none_of(apps.begin(), apps.end(), [&](auto &a) {
          return !_wcsicmp(a.path.c_str(), path.c_str());
        })) {
      auto stem = fs::path(path).stem().wstring();
      apps.push_back({stem, path, lower(stem)});
    }
  }
}
bool renameApp(const wstring &path, const wstring &name) {
  auto pos = find_if(apps.begin(), apps.end(), [&](auto &a) { return a.path == path; });
  if (pos == apps.end() || name.size() > 64 || name.find_first_of(L"\r\n\t") != wstring::npos)
    return false;
  auto orig = pos->original.empty() ? pos->name : pos->original;
  auto label = name == orig ? L"" : name;
  bool external = records.contains(path) && records.at(path).external;
  if (!write(path, {label, external}))
    return false;
  pos->original = orig;
  pos->name = label.empty() ? orig : label;
  search::prepare(*pos);
  int n = pins::findPath(path);
  if (n >= 0)
    pins::entries[n] = *pos;
  return true;
}
bool importPath(const wstring &path, Item &result) {
  if (!acceptable(path))
    return false;
  for (auto &a : apps)
    if (!_wcsicmp(a.path.c_str(), path.c_str())) {
      result = a;
      return true;
    }
  if (!write(path, {L"", true}))
    return false;
  auto name = fs::path(path).stem().wstring();
  result = {name, path, lower(name)};
  search::prepare(result);
  apps.push_back(result);
  return true;
}
bool external(const Item &a) {
  auto it = records.find(a.path);
  return it != records.end() && it->second.external;
}
bool forget(const Item &a) {
  if (!external(a))
    return false;
  auto previous = pins::entries;
  int slot = pins::findPath(a.path);
  if (slot >= 0) {
    auto next = previous;
    next.erase(next.begin() + slot);
    if (!pins::save(next))
      return false;
  }
  if (!write(a.path, {})) {
    if (slot >= 0)
      pins::save(previous);
    return false;
  }
  wstring path = a.path;
  erase_if(apps, [&](auto &app) { return app.path == path; });
  return true;
}
} // namespace library
