#pragma once
LRESULT CALLBACK editProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
  // The EDIT control receives Shift+F10 as a system key on some layouts.
  if ((msg == WM_CONTEXTMENU && l == -1) ||
      ((msg == WM_SYSKEYDOWN || msg == WM_KEYDOWN) &&
       (w == VK_APPS || (w == VK_F10 && GetKeyState(VK_SHIFT) < 0)))) {
    if (!dragging && pressed < 0 && sel >= 0 && sel < int(rows.size())) {
      POINT p{rows[sel].r.left + px(40), rows[sel].r.bottom};
      ClientToScreen(win, &p);
      contextMenu(sel, p);
    }
    return 0;
  }
  if (msg == WM_KEYDOWN) {
    if (dragging || pressed >= 0) {
      cancelDrag();
      return 0;
    }
    if (bench && (w == VK_UP || w == VK_DOWN) && GetKeyState(VK_CONTROL) < 0)
      return 0;
    if (w == VK_OEM_COMMA && GetKeyState(VK_CONTROL) < 0) {
      appearance::show();
      return 0;
    }
    if (panel::key(w))
      return 0;
    if (programs::visible() && !panel::active() && !keyboardSelection &&
        (w == VK_DOWN || w == VK_UP || w == VK_TAB || w == VK_RETURN || w == VK_RIGHT)) {
      keyboardSelection = true;
      hover = -1;
      sel = w == VK_UP
                ? max(0, min(programs::count, int(programs::entries.size()) - programs::first) - 1)
                : 0;
      repaint();
      return 0;
    }
    if (programs::key(w))
      return 0;
    if (!keyboardSelection && !all && !panel::active() &&
        (w == VK_RETURN || w == VK_RIGHT || w == VK_F2 ||
         ((w == VK_UP || w == VK_DOWN) && GetKeyState(VK_CONTROL) < 0))) {
      hover = -1;
      keyboardSelection = true;
      repaint();
      return 0;
    }
    if (w == VK_RIGHT && query.empty() &&
        (rows[sel].action == Power || rows[sel].action == PowerMenu)) {
      power::show(true);
      return 0;
    }
    if (w == VK_RIGHT && places::hasMenu(sel)) {
      places::go(sel);
      return 0;
    }
    if (w == VK_F2 && rows[sel].action == Launch && rows[sel].item.type == 0) {
      shortcuts::rename(rows[sel].item);
      return 0;
    }
    if ((w == VK_UP || w == VK_DOWN) && GetKeyState(VK_CONTROL) < 0 && homeSlot(sel)) {
      int to = sel + (w == VK_UP ? -1 : 1);
      if (homeSlot(to))
        applyPins(pins::moveItem(sel, to), to);
      return 0;
    }
    if (w == VK_ESCAPE) {
      if (all) {
        programs::reset();
        places::resetView();
        all = keyboardSelection = false;
        page = 0;
        refresh();
        return 0;
      }
      hide();
      return 0;
    }
    if (w == VK_RETURN) {
      if (!(waiting && rows[sel].action == More))
        activate(sel);
      return 0;
    }
    if (w == VK_UP || w == VK_DOWN || w == VK_TAB) {
      int step = w == VK_UP || (w == VK_TAB && GetKeyState(VK_SHIFT) < 0) ? -1 : 1;
      int n = int(rows.size());
      if (!query.empty() && w != VK_TAB) {
        // Keep search arrows within results and "More", away from power controls.
        auto end = find_if(rows.begin(), rows.end(), [](auto &row) { return row.action == More; });
        n = int(end - rows.begin()) + 1;
        if (sel >= n)
          sel = step > 0 ? n - 1 : 0;
      }
      if (!keyboardSelection && !all && !panel::active())
        sel = step > 0 ? n - 1 : 0;
      keyboardSelection = true;
      do {
        sel = (sel + step + n) % n;
      } while (rows[sel].action < 0 || rows[sel].action == Clear);
      hover = -1;
      repaint();
      return 0;
    }
  }
  if (msg == WM_CHAR && (w == 13 || w == 27 || w == 9 || (panel::active() && w == 16)))
    return 0;
  return DefSubclassProc(h, msg, w, l);
}
