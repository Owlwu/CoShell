#pragma once
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == taskbarCreated && tray.hIcon) {
    integration::releaseBar();
    addTray();
    return 0;
  }

  if (m == WM_APP + 7) {
    preferences::show();
    return 0;
  }
  if (m == WM_CLOSE && preferences::dialog)
    DestroyWindow(preferences::dialog);
  switch (m) {
  case WM_SETTINGCHANGE:
    if (w == SPI_SETWORKAREA && edit && IsWindowVisible(h))
      position();
    [[fallthrough]];
  case WM_DWMCOMPOSITIONCHANGED:
    if (win && normal)
      appearance::apply();
    return 0;
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC out = BeginPaint(h, &ps);
    if (edit && normal) {
      int width = px(panel::width), height = px(menuHeight());
      if (surface.prepare(out, width, height)) {
        if (appearance::active && inkMask.prepare(out, width, height)) {
          PatBlt(inkMask.dc, 0, 0, width, height, BLACKNESS);
          SetBkMode(inkMask.dc, TRANSPARENT);
        } else {
          inkMask.release();
        }
        draw(surface.dc);
        if (appearance::active) {
          GdiFlush();
          appearance::composite(surface.bits, width, height, query.empty(), inkMask.bits);
        }
        portrait::menuPainted = BitBlt(out, 0, 0, width, height, surface.dc, 0, 0, SRCCOPY) != 0;
      } else {
        draw(out);
        portrait::menuPainted = true;
      }
    }
    EndPaint(h, &ps);
    if (normal)
      portrait::sync();
    return 0;
  }
  case WM_MOVE:
    if (normal && IsWindowVisible(h))
      portrait::sync();
    break;
  case WM_DPICHANGED:
  case WM_DISPLAYCHANGE:
    if (edit && !positioning && IsWindowVisible(h))
      position();
    return 0;
  case WM_APP + 6:
    if (l == WM_LBUTTONUP)
      openMenu();
    if (l == WM_RBUTTONUP) {
      POINT p{};
      GetCursorPos(&p);
      SetForegroundWindow(h);
      HMENU menu = CreatePopupMenu();
      AppendMenuW(menu, MF_STRING, 1, L"打开菜单");
      AppendMenuW(menu, MF_STRING, 3, L"CoShell 设置");
      AppendMenuW(menu, MF_STRING, 2, L"退出 CoShell");
      int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, h, nullptr);
      DestroyMenu(menu);
      PostMessageW(h, WM_NULL, 0, 0);
      if (id == 3)
        preferences::show();
      if (id == 1)
        openMenu();
      if (id == 2)
        PostMessageW(h, WM_CLOSE, 0, 0);
    }
    return 0;
  case WM_HOTKEY:
    if (modal)
      return 0;
    if (IsWindowVisible(h))
      hide();
    else
      openMenu(w == integration::winSource || w == integration::buttonSource);
    integration::stats.record(w);
    return 0;
  case WM_APP + 5:
    if (!modal)
      openMenu();
    return 0;
  case WM_ACTIVATE:
    if ((!bench || testFullscreen) && !modal && LOWORD(w) == WA_INACTIVE) {
      portrait::hide();
      if (!menuActivation.defer(HWND(l)))
        hide();
    }
    return 0;
  case WM_COMMAND:
    if (edit && HWND(l) == edit && HIWORD(w) == EN_CHANGE)
      change();
    return 0;
  case WM_COPYDATA:
    return receive(reinterpret_cast<COPYDATASTRUCT *>(l));
  case WM_INITMENUPOPUP:
    if (places::active)
      places::active->populate(HMENU(w));
    return 0;
  case WM_APP + 8:
    if (IsWindowVisible(h) && pressed < 0 && places::underPointer() == int(w))
      places::go(int(w));
    return 0;
  case integration::inputReport:
    if (integration::trial)
      integration::stats.report();
    return 0;
  case WM_TIMER:
    if (w == MenuActivation::timer) {
      menuActivation.check();
      return 0;
    }
    if (w == integration::barTimer) {
      integration::checkBar();
      return 0;
    }
    if (w == integration::StartFallback::timer) {
      if (integration::fallback.poll())
        SendMessageW(h, WM_HOTKEY, integration::winSource, 0);
      return 0;
    }
    if (w == 11 && integration::trial) {
      integration::stats.verifyLater();
      return 0;
    }
    if (w == 10) {
      documents::collectArrows();
      return 0;
    }
    if (w == 9 && integration::trial) {
      integration::stats.verify();
      return 0;
    }
    if (w == 7) {
      if (places::active)
        places::active->trackSwitch();
      return 0;
    }
    if (w == 6) {
      KillTimer(h, 6);
      int i = places::hoverTarget;
      places::hoverTarget = -1;
      POINT p{};
      GetCursorPos(&p);
      ScreenToClient(h, &p);
      if (!modal && i >= 0 && i == hit(MAKELPARAM(p.x, p.y)) && places::arrowAt(i, p.x) &&
          IsWindowVisible(h) && pressed < 0)
        places::go(i);
      return 0;
    }
    if (w == 3) {
      if (!catalog::job.valid()) {
        KillTimer(h, 3);
        return 0;
      }
      if (!modal && !panel::active() && pressed < 0 &&
          catalog::job.wait_for(chrono::seconds(0)) == future_status::ready) {
        KillTimer(h, 3);
        catalog::merge();
        documents::requestArrows();
        refresh();
        if (preferences::dialog)
          InvalidateRect(GetDlgItem(preferences::dialog, 110), nullptr, TRUE);
      }
      return 0;
    }
    if (w == 1)
      ask();
    else if (w == 2) {
      KillTimer(h, 2);
      waiting = online = false;
      layout();
      repaint();
    }
    return 0;
  case WM_MOUSEMOVE: {
    if (programs::grip >= 0) {
      programs::drag(GET_Y_LPARAM(l));
      return 0;
    }
    trackDrag(l);
    int i = hit(l);
    places::watch(i, GET_X_LPARAM(l));
    if (i != hover) {
      hover = i;
      repaint();
    }
    TRACKMOUSEEVENT t{sizeof(t), TME_LEAVE, h, 0};
    TrackMouseEvent(&t);
    return 0;
  }
  case WM_MOUSELEAVE:
    places::watch(-1, 0);
    if (places::active)
      return 0;
    hover = -1;
    repaint();
    return 0;
  case WM_DROPFILES:
    shortcuts::dropped(HDROP(w));
    return 0;
  case WM_LBUTTONDOWN:
    if (programs::beginScroll(l))
      return 0;
    if (!bench || smoke)
      beginClick(l);
    return 0;
  case WM_LBUTTONUP:
    if (programs::grip >= 0) {
      programs::grip = -1;
      ReleaseCapture();
      repaint();
      return 0;
    }
    if (pressed >= 0 && panel::isDoc(pressed) && pressed == hit(l) &&
        (panel::pinAt(pressed, pointerStart.x) || panel::pinAt(pressed, GET_X_LPARAM(l)))) {
      int i = pressed;
      bool pin = panel::pinAt(i, pointerStart.x) && panel::pinAt(i, GET_X_LPARAM(l)) &&
                 pressedPath == rows[i].item.path;
      cancelDrag();
      if (pin)
        panel::toggle(i);
      return 0;
    }
    if (pressed >= 0 && !dragging && pressed == hit(l) &&
        (places::arrowAt(pressed, pointerStart.x) || places::arrowAt(pressed, GET_X_LPARAM(l)))) {
      int i = pressed;
      bool open = places::arrowAt(i, pointerStart.x) && places::arrowAt(i, GET_X_LPARAM(l)) &&
                  pressedAction == rows[i].action && pressedPath == rows[i].item.path;
      cancelDrag();
      if (open)
        places::go(i);
    } else
      finishClick(l);
    return 0;
  case WM_CANCELMODE:
    places::stopHover();
    if (modal)
      EndMenu();
    [[fallthrough]];
  case WM_CAPTURECHANGED:
    programs::grip = -1;
    cancelDrag();
    return 0;
  case WM_RBUTTONUP: {
    POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    ClientToScreen(win, &p);
    contextMenu(hit(l), p);
    return 0;
  }
  case WM_MOUSEWHEEL: {
    POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    ScreenToClient(h, &p);
    if (panel::active() && p.x >= px(260)) {
      if (pressed < 0) {
        auto &v = panel::view;
        v.wheel += GET_WHEEL_DELTA_WPARAM(w) * 3;
        panel::scroll(v.start - v.wheel / WHEEL_DELTA);
        v.wheel %= WHEEL_DELTA;
      }
    } else if (programs::visible() && p.x < px(260)) {
      if (programs::grip < 0 && pressed < 0)
        programs::roll(GET_WHEEL_DELTA_WPARAM(w));
    } else if (places::expanded && p.x < px(260)) {
      int n = page + (GET_WHEEL_DELTA_WPARAM(w) < 0 ? 1 : -1);
      if (n >= 0 && n * pins::limit() < int(places::listing().size())) {
        page = n;
        refresh();
      }
    }
    return 0;
  }
  case WM_CLOSE:
    integration::releaseBar();
    break;
  case WM_SHOWWINDOW:
    if (!w) {
      menuActivation.stop();
      portrait::menuPainted = false;
      places::stopHover();
      surface.release();
      inkMask.release();
      portrait::hide();
      integration::releaseBar();
    }
    break;
  case WM_DESTROY:
    surface.release();
    inkMask.release();
    integration::releaseBar();
    integration::stop();
    if (tray.hIcon) {
      Shell_NotifyIconW(NIM_DELETE, &tray);
      DestroyIcon(tray.hIcon);
    }
    if (hot)
      UnregisterHotKey(h, 1);
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(h, m, w, l);
}
