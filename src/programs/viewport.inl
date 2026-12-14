#pragma once
namespace programs {
constexpr int top = 9;
int count = 17, height = 22;
int first = 0, wheel = 0, grip = -1;
bool visible() { return all && !places::expanded && query.empty(); }
int limit() { return max(0, int(entries.size()) - count); }
RECT track() { return box(244, top, 14, count * height); }
RECT thumb() {
  auto bar = track();
  int span = bar.bottom - bar.top;
  int length = max(px(24), MulDiv(span, count, max(count, int(entries.size()))));
  int y = bar.top + MulDiv(first, span - length, max(1, limit()));
  return {px(249), y, px(252), y + length};
}
void reset() {
  entries.clear();
  expanded.clear();
  first = wheel = 0;
  if (grip >= 0) {
    grip = -1;
    if (GetCapture() == win)
      ReleaseCapture();
  }
}
} // namespace programs
