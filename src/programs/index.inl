#pragma once
void indexApps() {
  downloads = folder(FOLDERID_Downloads);
  map<wstring, Item> unique;
  for (auto root : {folder(FOLDERID_CommonPrograms), folder(FOLDERID_Programs)}) {
    if (root.empty())
      continue;
    error_code ec;
    for (fs::recursive_directory_iterator
             it(root, fs::directory_options::skip_permission_denied, ec),
         end;
         it != end && !ec; it.increment(ec)) {
      auto p = it->path();
      if (lower(p.extension()) != L".lnk")
        continue;
      auto n = p.stem().wstring(), k = lower(n);
      if (k.find(L"uninstall") != wstring::npos || k.find(L"卸载") != wstring::npos)
        continue;
      // User shortcuts override common shortcuts only in the same relative folder.
      auto relative = lower(p.lexically_relative(root).native());
      auto &entry = unique[relative];
      entry = {n, p.wstring(), k};
      if (it.depth() > 0)
        entry.programFolder = p.parent_path().lexically_relative(root).native();
    }
  }
  for (auto &[k, v] : unique)
    apps.push_back(v);
  // Prefer installed desktop applications for the initial ten slots.
  int slot = 0;
  for (auto n : {L"google chrome", L"file explorer", L"visual studio 2026", L"android studio",
                 L"typora", L"lx music", L"wps office", L"pixpin", L"7-zip file manager",
                 L"microsoft edge", L"thunderbird"}) {
    auto pos =
        find_if(apps.begin() + slot, apps.end(), [&](auto &a) { return a.key.starts_with(n); });
    if (pos != apps.end()) {
      rotate(apps.begin() + slot, pos, pos + 1);
      ++slot;
    }
  }
}
