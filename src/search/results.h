#pragma once
wstring category(const Item &a) {
  if (a.type == 2)
    return L"文件夹";
  auto e = lower(fs::path(a.name).extension().wstring());
  auto matches = [&](wstring_view types) {
    return !e.empty() && types.find(L"|" + e + L"|") != wstring_view::npos;
  };
  if (matches(L"|.png|.jpg|.jpeg|.bmp|.gif|.webp|.svg|.heic|"))
    return L"图片";
  if (matches(L"|.mp4|.mkv|.avi|.mov|.webm|"))
    return L"视频";
  if (matches(L"|.mp3|.flac|.wav|.m4a|.ogg|"))
    return L"音乐";
  if (matches(L"|.doc|.docx|.xlsx|.xls|.ppt|.pptx|.md|.txt|.pdf|.csv|.rtf|"))
    return L"文档";
  if (matches(L"|.zip|.7z|.tar|.rar|.gz|"))
    return L"压缩包";
  return L"文件";
}
void resultLabel(HDC dc, RECT r, const Item &a) {
  if (a.type == 2 || a.type == 3) {
    auto dir = fs::path(a.path).parent_path().wstring();
    RECT pathRect = r;
    pathRect.top += px(17);
    r.bottom = pathRect.top;
    auto prev = SelectObject(dc, captionFont);
    SetTextColor(dc, RGB(89, 94, 109));
    DrawTextW(dc, dir.c_str(), -1, &pathRect,
              DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, prev);
  }
  label(dc, r, a.name, ink, normal);
  auto k = lower(query);
  auto pos = lower(a.name).find(k);
  if (pos == wstring::npos || k.empty())
    return;
  auto prev = SelectObject(dc, normal);
  SIZE before{}, width{};
  GetTextExtentPoint32W(dc, a.name.c_str(), int(pos), &before);
  GetTextExtentPoint32W(dc, a.name.c_str() + pos, int(k.size()), &width);
  int saved = SaveDC(dc);
  IntersectClipRect(dc, r.left + before.cx, r.top, min(r.right, r.left + before.cx + width.cx),
                    r.bottom);
  label(dc, r, a.name, RGB(0, 91, 183), normal);
  RestoreDC(dc, saved);
  SelectObject(dc, prev);
}
