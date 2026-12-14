#pragma once
// Document rows share the launcher's hit testing, context menu and search focus.
namespace panel {
constexpr int top = 44, lineHeight = 22;
int capacity() { return (contentBottom() - top) / lineHeight; }
struct Line {
  Item item;
  bool heading, pinned;
};
struct View {
  Item app;
  vector<Item> recent, frequent;
  vector<Line> lines;
  int anchor = -1, start = 0, base = 0, wheel = 0;
  bool global = false;
};
View view;
bool active() { return view.anchor >= 0; }
int width = W;
bool canPin() { return view.global || places::current.pinned; }
int limit() { return max(0, int(view.lines.size()) - capacity()); }
bool isDoc(int i) {
  return active() && i >= view.base && i < int(rows.size()) && rows[i].action == Launch;
}
bool pinAt(int i, int x) { return isDoc(i) && canPin() && x >= rows[i].r.right - px(24); }
void resize() {
  RECT r{};
  GetWindowRect(win, &r);
  MONITORINFO mi{sizeof(mi)};
  width = W;
  if (active() && GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi))
    width = clamp(int(mi.rcWork.right - r.left) * 96 / dpi, W, 492);
  if (r.right - r.left != px(width))
    SetWindowPos(win, nullptr, 0, 0, px(width), px(menuHeight()),
                 SWP_NOMOVE | SWP_NOACTIVATE | SWP_NOZORDER);
}
void reset() {
  if (active()) {
    places::stopHover();
    view = {};
    resize();
  }
}
void close() {
  int anchor = view.anchor;
  reset();
  hover = -1;
  keyboardSelection = true;
  sel = max(0, anchor);
  layout();
  repaint();
}
void rebuild() {
  view.lines.clear();
  auto group = [](const wchar_t *name, const vector<Item> &files, bool pinned) {
    bool first = true;
    for (auto &file : files) {
      if (any_of(view.lines.begin(), view.lines.end(), [&](auto &line) {
            return !line.heading && places::samePath(line.item.path, file.path);
          }))
        continue;
      if (first)
        view.lines.push_back({{name}, true, false});
      first = false;
      view.lines.push_back({file, false, pinned});
    }
  };
  if (canPin())
    group(L"已固定", places::docsFor(&view.app.path), true);
  group(L"最近", view.recent, false);
  group(L"常用", view.frequent, false);
  view.start = min(view.start, limit());
}
void appendRows() {
  view.base = int(rows.size());
  int right = width - 8;
  for (int j = 0; j < capacity() && view.start + j < int(view.lines.size()); ++j) {
    auto &line = view.lines[view.start + j];
    rows.push_back({box(264, top + j * lineHeight, right - 264, lineHeight), line.item,
                    line.heading ? -1 : Launch});
  }
  if (view.global || canPin())
    rows.push_back({box(334, contentBottom() + 1, right - 334, 25),
                    {right >= 444 ? (view.global ? L"打开最近项目文件夹" : L"固定其他文档…")
                                  : (view.global ? L"最近文件夹" : L"固定文档…")},
                    PanelMore});
  rows.push_back({box(right - 23, 6, 23, 24), {L"\uE711"}, PanelClose});
}
void show(Item app, int anchor, bool global = false) {
  places::stopHover();
  View next;
  next.anchor = anchor;
  next.global = global;
  next.app = move(app);
  if (global) {
    next.app.path.clear();
    next.recent = documents::recent(folder(FOLDERID_Recent), true);
  } else {
    if (places::current.recent)
      next.recent = documents::jumps(next.app, ADLT_RECENT);
    if (places::current.frequent)
      next.frequent = documents::jumps(next.app, ADLT_FREQUENT);
  }
  if (!global)
    places::available[next.app.path] =
        (!next.recent.empty() ? 1 : 0) | (!next.frequent.empty() ? 2 : 0);
  view = move(next);
  rebuild();
  hover = -1;
  resize();
  layout();
  sel = view.base + (view.lines.empty() ? 0 : 1);
  repaint();
}
void changed(const wstring &path) {
  places::syncView();
  rebuild();
  auto found = find_if(view.lines.begin(), view.lines.end(), [&](auto &line) {
    return !line.heading && places::samePath(line.item.path, path);
  });
  int n = found == view.lines.end() ? -1 : int(found - view.lines.begin());
  if (n >= 0 && (n < view.start || n >= view.start + capacity()))
    view.start = min(limit(), max(0, n - 1));
  hover = -1;
  layout();
  if (n < 0 && !view.lines.empty()) {
    n = clamp(view.start + sel - view.base, 1, int(view.lines.size()) - 1);
    if (view.lines[n].heading)
      ++n;
  }
  if (n >= 0) {
    if (n >= view.start + capacity()) {
      view.start = n - capacity() + 1;
      layout();
    }
    sel = view.base + n - view.start;
  } else
    sel = view.base;
  repaint();
}
void toggle(int i) {
  if (isDoc(i) && canPin())
    places::pinDoc(view.app.path, rows[i].item.path);
}
void scroll(int n) {
  view.start = clamp(n, 0, limit());
  hover = -1;
  layout();
  repaint();
}
bool key(WPARAM k) {
  if (!active())
    return false;
  if (k == VK_ESCAPE || k == VK_LEFT) {
    close();
    return true;
  }
  if (!isDoc(sel))
    return false;
  if (k == 'P' && GetKeyState(VK_CONTROL) < 0 && canPin()) {
    toggle(sel);
    return true;
  }
  int n = view.start + sel - view.base;
  int last = int(view.lines.size()) - 1;
  if (k == VK_HOME || k == VK_END)
    n = k == VK_HOME ? 1 : last;
  else if (k == VK_UP || k == VK_DOWN || k == VK_PRIOR || k == VK_NEXT) {
    int step = k == VK_UP || k == VK_PRIOR ? -1 : 1;
    n = clamp(n + step * ((k == VK_PRIOR || k == VK_NEXT) ? capacity() : 1), 0, last);
    if (view.lines[n].heading)
      n = max(1, n + step);
  } else
    return false;
  scroll(clamp(view.start, n - capacity() + 1, view.lines[n - 1].heading ? n - 1 : n));
  sel = view.base + n - view.start;
  return true;
}
void draw(HDC dc) {
  if (view.lines.empty())
    label(dc, box(265, contentBottom() / 2 - 30, width - 273, 28), L"暂无文档", ink, normal, true);
  if (limit()) {
    int span = capacity() * lineHeight;
    int len = max(18, span * capacity() / int(view.lines.size()));
    int y = top + MulDiv(view.start, span - len, limit());
    fill(dc, box(width - 6, y, 2, len), RGB(138, 138, 150));
  }
}
void drawDoc(HDC dc, int i, bool highlighted) {
  auto r = rows[i].r;
  auto &line = view.lines[view.start + i - view.base];
  if (auto h = icon(line.item, false))
    DrawIconEx(dc, r.left + px(4), r.top + px(3), h, px(16), px(16), 0, nullptr, DI_NORMAL);
  r.left += px(22);
  if (canPin()) {
    if (line.pinned || highlighted)
      label(dc, {r.right - px(24), r.top, r.right, r.bottom}, line.pinned ? L"\uE77A" : L"\uE718",
            line.pinned ? blue : ink, glyph, true);
    if (line.pinned || highlighted)
      r.right -= px(24);
  }
  label(dc, r, documents::shorten(line.item.name, r.right - r.left), ink, menuFont);
}
} // namespace panel
