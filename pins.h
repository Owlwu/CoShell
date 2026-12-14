#pragma once
// Only paths found in the current Start Menu index may become launch targets.
namespace pins {
constexpr int minRows = 5, maxRows = 20, defaultRows = 10;
int limit();
vector<Item> entries;
fs::path file;

int findPath(const wstring &path) {
  for (int i = 0; i < int(entries.size()); ++i)
    if (_wcsicmp(entries[i].path.c_str(), path.c_str()) == 0)
      return i;
  return -1;
}
void load() {
  entries.clear();
  ifstream stream(file, ios::binary);
  if (!stream) {
    entries.assign(apps.begin(), apps.begin() + min(defaultRows, int(apps.size())));
    return;
  }
  string text;
  while (entries.size() < maxRows && getline(stream, text)) {
    if (text.ends_with('\r'))
      text.pop_back();
    if (text.empty() || text.size() > 131072)
      continue;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()),
                                nullptr, 0);
    if (!n)
      continue;
    wstring path(n, L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), int(text.size()), path.data(),
                        n);
    if (path.find(L'\0') != wstring::npos || findPath(path) >= 0)
      continue;
    auto it = find_if(apps.begin(), apps.end(),
                      [&](const Item &a) { return !_wcsicmp(a.path.c_str(), path.c_str()); });
    if (it != apps.end())
      entries.push_back(*it);
  }
}
bool save(const vector<Item> &next) {
  if (file.empty() || next.size() > maxRows)
    return false;
  error_code ec;
  fs::create_directories(file.parent_path(), ec);
  if (ec)
    return false;
  auto tmp = file;
  tmp += L".tmp";
  ofstream out(tmp, ios::binary | ios::trunc);
  if (!out)
    return false;
  for (auto &a : next) {
    int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, a.path.data(), int(a.path.size()),
                                nullptr, 0, nullptr, nullptr);
    if (!n)
      return false;
    string line(n, '\0');
    WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, a.path.data(), int(a.path.size()),
                        line.data(), n, nullptr, nullptr);
    out << line << '\n';
  }
  out.close();
  if (!out ||
      !MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    return false;
  entries = next;
  return true;
}
bool moveItem(int from, int to) {
  auto next = entries;
  if (from < 0 || to < 0 || from >= int(next.size()) || to >= int(next.size()))
    return false;
  auto item = next[from];
  next.erase(next.begin() + from);
  next.insert(next.begin() + to, item);
  return save(next);
}
} // namespace pins
