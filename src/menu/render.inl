#pragma once
void draw(HDC dc) {
  SetBkMode(dc, TRANSPARENT);
  fill(dc, box(0, 0, panel::width, menuHeight()), appearance::surface());
  bool home = query.empty();
  if (home) {
    bool compact = programs::visible();
    fill(dc, box(11, contentBottom() - (compact ? 2 : 0), 238, 1), RGB(216, 216, 216));
    if (compact && programs::limit()) {
      auto color = programs::grip < 0 ? RGB(141, 141, 142) : RGB(92, 92, 93);
      roundBox(dc, programs::thumb(), color, color, 2);
    }
    if (panel::active())
      panel::draw(dc);

    if (places::expanded && places::inlineList.empty())
      label(dc, box(10, contentBottom() / 2 - 31, 244, 26), L"暂无固定项目", ink, normal, true);
    if (!all && pins::entries.empty()) {
      label(dc, box(10, contentBottom() / 2 - 30, 245, 24), L"还没有固定程序", ink, normal, true);
      label(dc, box(10, contentBottom() / 2 - 3, 245, 22), L"在“所有程序”中右击即可固定",
            RGB(100, 100, 110), captionFont, true);
    }
    if (places::expanded)
      label(dc, box(96, contentBottom() + 1, 76, 26),
            to_wstring(page + 1) + L" / " +
                to_wstring(
                    max(size_t(1), (places::listing().size() + pins::limit() - 1) / pins::limit())),
            RGB(100, 100, 104), captionFont, true);
  } else {
    fill(dc, box(6, 7, 400, contentBottom() - 7), paper);
    if (rows.front().action == More)
      label(dc, box(12, contentBottom() / 2 - 34, 388, 34),
            waiting ? L"正在搜索…" : L"没有匹配的结果", RGB(102, 102, 110), normal, true);
  }
  fill(dc, box(0, menuHeight() - 48, panel::width, 1), RGB(217, 217, 217));
  fill(dc, box(0, menuHeight() - 47, panel::width, 47), appearance::footer(appearance::surface()));
  roundBox(dc, box(12, menuHeight() - 36, 237, 24), paper, RGB(172, 172, 176), 5);
  if (home)
    label(dc, box(12, menuHeight() - 36, 24, 24), L"\uE721", RGB(105, 105, 105), symbolFont, true);
  int highlight = hover;
  if (hover < 0 && (keyboardSelection || panel::active()))
    highlight = sel;
  for (int i = 0; i < int(rows.size()); ++i) {
    auto &a = rows[i];
    auto r = a.r;
    if (a.action < 0) {
      label(dc, r, a.item.name, home ? ink : blue, home ? menuFont : captionFont);
      continue;
    }
    bool hotRow = highlight == i;
    if (panel::active() && panel::view.anchor == i && !panel::view.global)
      roundBox(dc, r, RGB(236, 241, 249), RGB(210, 221, 236), 4);
    if (hotRow && a.action != Clear) {
      if (pressed == i && !dragging)
        roundBox(dc, r, RGB(225, 229, 235), RGB(211, 215, 221), 4);
      else if (home && hover == i)
        roundBox(dc, r, RGB(249, 249, 249), RGB(231, 231, 231), 4);
      else
        roundBox(dc, r, RGB(222, 236, 252), RGB(207, 226, 249), 4);
    }
    if (panel::isDoc(i)) {
      panel::drawDoc(dc, i, hotRow);
      continue;
    }
    if (a.action == PanelClose || a.action == PanelMore) {
      label(dc, r, a.item.name, hotRow ? blue : RGB(95, 95, 95),
            a.action == PanelClose ? arrowFont : captionFont, true);
      continue;
    }
    int middle = (r.top + r.bottom) / 2;
    if (a.action == Clear) {
      label(dc, r, L"\uE711", blue, glyph, true);
      continue;
    }
    if (a.action == Place) {
      places::drawRow(dc, a);
      continue;
    }
    if (a.action == Tools) {
      label(dc, {r.left + px(2), r.top, r.left + px(23), r.bottom}, L"\uE712", ink, symbolFont,
            true);
      r.left += px(29);
      label(dc, r, a.item.name, ink, menuFont);
      continue;
    }
    if (a.action == Power) {
      label(dc, box(264, menuHeight() - 36, 22, 24), L"\uE7E8", ink, symbolFont, true);
      label(dc, box(288, menuHeight() - 36, 30, 24), L"关机", ink, menuFont);
      continue;
    }
    if (a.action == PowerMenu) {
      label(dc, r, L"\uE76C", ink, arrowFont, true);
      continue;
    }
    if (a.action == Next || a.action == Prev) {
      label(dc, r, a.item.name, ink, normal, true);
      continue;
    }
    if (a.action == Programs) {
      label(dc, {px(10), r.top, px(26), r.bottom}, all ? L"\uE76B" : L"\uE76C", ink, arrowFont,
            true);
      r.left = px(46);
      label(dc, r, a.item.name, ink, menuFont);
      continue;
    }
    bool compactApp = programs::visible() && (a.action == Launch || a.action == ProgramFolder);
    if (compactApp) {
      auto &entry = programs::entries[programs::first + i];
      r.left += px(16 * min(entry.depth, 7));
      if (a.action == ProgramFolder && (hotRow || programs::expanded.contains(a.item.path))) {
        bool open = programs::expanded.contains(a.item.path);
        label(dc, {r.right - px(24), r.top, r.right, r.bottom}, open ? L"\uE70D" : L"\uE76C",
              RGB(95, 99, 108), glyph, true);
        r.right -= px(24);
      }
    }
    bool large = compactApp ? appearance::current.largePrograms
                            : a.action == Launch && (home || appearance::current.largeSearch);
    int size = px(large ? 32 : 16);
    int x = r.left + px(compactApp ? 2 : 4);
    if (a.action == More || a.item.type == 1) {
      const wchar_t *g = a.action == More                ? L"\uE721"
                         : a.item.path == L"control.exe" ? L"\uE9E9"
                                                         : L"\uE713";
      label(dc, {x, r.top, x + size, r.bottom}, g, RGB(48, 106, 161), large ? symbolFont : glyph,
            true);
    } else if (auto h = icon(a.item, large))
      DrawIconEx(dc, x, middle - size / 2, h, size, size, 0, nullptr, DI_NORMAL);
    r.left = x + size + px(large || compactApp ? 4 : 6);
    if (places::showsPin(a)) {
      label(dc, {r.right - px(23), r.top, r.right, r.bottom}, L"\uE718", blue, glyph, true);
      r.right = places::arrowRight(a);
    }
    if (places::showArrow(i)) {
      label(dc, {r.right - px(24), r.top, r.right, r.bottom}, L"\uE76C", ink, arrowFont, true);
      r.right -= px(24);
    }
    if (dragging && drop == i && i != pressed) {
      int y = i < pressed ? r.top : r.bottom - px(2);
      fill(dc, {a.r.left, y, a.r.right, y + px(2)}, blue);
    }
    r.right -= px(4);
    if (!home && a.action == Launch)
      resultLabel(dc, r, a.item);
    else
      label(dc, r, a.item.name, ink, home ? menuFont : normal);
  }
}
