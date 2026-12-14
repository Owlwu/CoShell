#pragma once

HFONT font(int h, const wchar_t *face = L"Microsoft YaHei UI") {
  return CreateFontW(-px(h), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY,
                     0, face);
}
void fill(HDC dc, RECT r, COLORREF c) {
  SetDCBrushColor(dc, c);
  FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
void roundBox(HDC dc, RECT r, COLORREF c, COLORREF edge, int radius = 6) {
  auto b = SelectObject(dc, GetStockObject(DC_BRUSH)), p = SelectObject(dc, GetStockObject(DC_PEN));
  SetDCBrushColor(dc, c);
  SetDCPenColor(dc, edge);
  RoundRect(dc, r.left, r.top, r.right, r.bottom, px(radius * 2), px(radius * 2));
  SelectObject(dc, b);
  SelectObject(dc, p);
}
void label(HDC dc, RECT r, const wstring &s, COLORREF c, HFONT f, bool center) {
  // Search results use clipped, overlapping runs on an opaque pane.
  if (dc == surface.dc && inkMask.dc && c == ink &&
      (query.empty() || r.top >= px(menuHeight() - 47))) {
    dc = inkMask.dc;
    c = paper;
  }
  auto old = SelectObject(dc, f);
  SetTextColor(dc, c);
  DrawTextW(dc, s.c_str(), -1, &r,
            DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | (center ? DT_CENTER : 0));
  SelectObject(dc, old);
}
