#pragma once
// Keep top-down DIBs while the menu is open. Release them on hide so
// the resident process does not hold high-DPI pixel buffers between sessions.
struct PaintSurface {
  HDC dc{};
  HBITMAP bitmap{};
  HGDIOBJ old{};
  DWORD *bits{};
  int width{}, height{};
  void release() {
    if (old)
      SelectObject(dc, old);
    if (bitmap)
      DeleteObject(bitmap);
    if (dc)
      DeleteDC(dc);
    *this = {};
  }
  bool prepare(HDC target, int w, int h) {
    if (dc && width == w && height == h)
      return true;
    release();
    dc = CreateCompatibleDC(target);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
    void *data{};
    bitmap = CreateDIBSection(target, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    if (!dc || !bitmap || !(old = SelectObject(dc, bitmap))) {
      release();
      return false;
    }
    bits = static_cast<DWORD *>(data);
    width = w;
    height = h;
    return true;
  }
} surface, inkMask;
