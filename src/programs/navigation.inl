#pragma once
namespace programs {
void scrollTo(int pos, int selected = -1) {
  int next = clamp(pos, 0, limit());
  if (next == first && selected < 0)
    return;
  if (selected < 0)
    keyboardSelection = false;
  places::watch(-1, 0);
  if (panel::active())
    panel::close();
  first = next;
  hover = -1;
  layout();
  if (selected >= 0) {
    sel = selected - first;
    keyboardSelection = true;
  }
  repaint();
}
void toggle(int index) {
  if (!visible() || index < 0 || index >= int(entries.size()) || entries[index].item.type != 2)
    return;
  auto path = entries[index].item.path;
  bool opening = expanded.insert(path).second;
  if (!opening)
    expanded.erase(path);
  places::stopHover();
  if (panel::active())
    panel::close();
  rebuild();
  int pos = first;
  if (opening) {
    // Reveal the newly expanded children without scrolling their parent away.
    int last = index;
    while (last + 1 < int(entries.size()) && last + 1 < index + count &&
           entries[last + 1].depth > entries[index].depth)
      ++last;
    pos = max(first, last - count + 1);
  }
  scrollTo(pos, index);
}
bool key(WPARAM k) {
  if (!visible() || entries.empty() || grip >= 0 || panel::isDoc(sel))
    return false;
  if (sel >= count || first + sel >= int(entries.size()))
    return false;
  int current = first + sel, last = int(entries.size()) - 1;
  int target = current;
  if (k == VK_HOME)
    target = 0;
  else if (k == VK_END)
    target = last;
  else if (rows[sel].action != Launch && rows[sel].action != ProgramFolder)
    return false;
  else if (k == VK_LEFT || k == VK_RIGHT) {
    auto &entry = entries[current];
    if (entry.item.type == 2 && expanded.contains(entry.item.path) == (k == VK_LEFT)) {
      toggle(current);
      return true;
    }
    if (k == VK_LEFT && entry.parent >= 0)
      target = entry.parent;
    else if (k == VK_RIGHT && entry.item.type == 2 && current < last)
      target = current + 1;
    else
      return false;
  } else if (k == VK_PRIOR || k == VK_NEXT)
    target = clamp(current + (k == VK_PRIOR ? -count : count), 0, last);
  else if (k == VK_DOWN && current < last)
    ++target;
  else if (k == VK_UP && current > 0)
    --target;
  else
    return false;
  int pos =
      (k == VK_NEXT || k == VK_PRIOR) ? target - sel : clamp(first, target - count + 1, target);
  scrollTo(pos, target);
  return true;
}
bool beginScroll(LPARAM l) {
  POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
  auto bar = track();
  if (!visible() || !limit() || !PtInRect(&bar, p))
    return false;
  SetFocus(edit);
  auto t = thumb();
  if (p.y < t.top || p.y >= t.bottom)
    scrollTo(first + (p.y < t.top ? -count : count));
  else {
    grip = p.y - t.top;
    SetCapture(win);
    repaint();
  }
  return true;
}
void drag(int y) {
  auto bar = track(), t = thumb();
  int travel = (bar.bottom - bar.top) - (t.bottom - t.top);
  if (travel > 0)
    scrollTo(MulDiv(y - grip - bar.top, limit(), travel));
}
void roll(int delta) {
  UINT lines = 3;
  SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
  wheel += delta * int(min(lines, UINT(count)));
  scrollTo(first - wheel / WHEEL_DELTA);
  wheel %= WHEEL_DELTA;
}
} // namespace programs
