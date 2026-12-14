#pragma once
HICON icon(const Item &a, bool big) {
  if (a.directory)
    return icon({L"", L"folder", L"", 2}, big);
  wstring key = (big ? L"B" : L"S") + (a.type == 3   ? fs::path(a.path).extension().wstring()
                                       : a.type == 2 ? L"<folder>"
                                                     : a.path);
  if (cache.contains(key))
    return cache[key];
  if (cache.size() > 200) {
    for (auto &[k, h] : cache)
      if (h)
        DestroyIcon(h);
    cache.clear();
  }
  if (catalog::packaged(a)) {
    if (auto h = catalog::packageIcon(a, big))
      return cache[key] = h;
  }
  SHFILEINFOW info{};
  // Retrieve the image itself without Explorer's shortcut overlay.
  if (!a.type) {
    auto images =
        HIMAGELIST(SHGetFileInfoW(a.path.c_str(), 0, &info, sizeof(info),
                                  SHGFI_SYSICONINDEX | (big ? SHGFI_LARGEICON : SHGFI_SMALLICON)));
    if (images)
      if (auto h = ImageList_GetIcon(images, info.iIcon, ILD_TRANSPARENT))
        return cache[key] = h;
  }
  SHGetFileInfoW(a.path.c_str(), a.type == 2 ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL,
                 &info, sizeof(info),
                 SHGFI_ICON | (big ? SHGFI_LARGEICON : SHGFI_SMALLICON) |
                     (a.type ? SHGFI_USEFILEATTRIBUTES : 0));
  return cache[key] = info.hIcon;
}
