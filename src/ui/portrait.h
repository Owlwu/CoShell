#pragma once
#include <sddl.h>

// An owned, click-through window lets the portrait extend above the rounded menu
// without changing its client coordinates or intercepting clicks on the desktop.
namespace portrait {
HWND overlay{};
bool menuPainted = false;
int rendered = 0;
wstring renderedApp;
wstring accountImage() {
  alignas(TOKEN_USER) BYTE user[sizeof(TOKEN_USER) + SECURITY_MAX_SID_SIZE];
  DWORD bytes = 0;
  if (!GetTokenInformation(GetCurrentProcessToken(), TokenUser, user, sizeof(user), &bytes))
    return {};
  LPWSTR sid = nullptr;
  if (!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(user)->User.Sid, &sid))
    return {};
  wstring key = LR"(SOFTWARE\Microsoft\Windows\CurrentVersion\AccountPicture\Users\)";
  key += sid;
  LocalFree(sid);
  wchar_t path[MAX_PATH]{};
  bytes = sizeof(path);
  if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"Image192", RRF_RT_REG_SZ, nullptr, path,
                   &bytes) != ERROR_SUCCESS)
    return {};
  return path;
}
bool drawAccount(void *bits, int size) {
  using namespace Gdiplus;
  auto path = accountImage();
  if (path.empty())
    return false;
  GdiplusStartupInput input;
  ULONG_PTR token{};
  if (GdiplusStartup(&token, &input, nullptr) != Ok)
    return false;
  bool ok = false;
  {
    Bitmap photo(path.c_str());
    if (photo.GetLastStatus() == Ok) {
      Bitmap surface(size, size, size * 4, PixelFormat32bppPARGB, static_cast<BYTE *>(bits));
      Graphics g(&surface);
      g.Clear(Color(0, 0, 0, 0));
      g.SetSmoothingMode(SmoothingModeAntiAlias);
      Bitmap scaled(size, size, PixelFormat32bppPARGB);
      {
        Graphics resize(&scaled);
        resize.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        resize.SetPixelOffsetMode(PixelOffsetModeHalf);
        resize.DrawImage(&photo, 0, 0, size, size);
      }
      TextureBrush brush(&scaled, WrapModeTileFlipXY);
      Pen rim(Color(215, 255, 255, 255), REAL(px(1)));
      ok = g.FillEllipse(&brush, 1, 1, size - 2, size - 2) == Ok;
      g.DrawEllipse(&rim, 1, 1, size - 2, size - 2);
    }
  }
  GdiplusShutdown(token);
  return ok;
}
bool drawApp(HDC dc, int size) {
  auto &app = panel::view.app;
  catalog::ComPtr<IShellItemImageFactory> factory;
  HBITMAP image{};
  if (SUCCEEDED(SHCreateItemFromParsingName(app.path.c_str(), nullptr, IID_PPV_ARGS(&factory))) &&
      SUCCEEDED(factory->GetImage({size, size}, SIIGBF_ICONONLY | SIIGBF_SCALEUP, &image))) {
    BITMAP bm{};
    GetObjectW(image, sizeof(bm), &bm);
    auto source = CreateCompatibleDC(dc);
    auto old = SelectObject(source, image);
    bool ok = StretchBlt(dc, 0, 0, size, size, source, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
    SelectObject(source, old);
    DeleteDC(source);
    DeleteObject(image);
    if (ok)
      return true;
  }
  auto h = icon(app, true);
  return h && DrawIconEx(dc, 0, 0, h, size, size, 0, nullptr, DI_NORMAL);
}
bool render(int size, POINT at, bool app) {
  BITMAPINFO info{};
  info.bmiHeader = {sizeof(BITMAPINFOHEADER), size, -size, 1, 32, BI_RGB};
  void *bits = nullptr;
  auto bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
  bool ok = false;
  if (bitmap) {
    HDC dc = CreateCompatibleDC(nullptr);
    auto old = SelectObject(dc, bitmap);
    if (app ? drawApp(dc, size) : drawAccount(bits, size)) {
      BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
      POINT origin{};
      SIZE extent{size, size};
      ok = UpdateLayeredWindow(overlay, nullptr, &at, &extent, dc, &origin, 0, &blend, ULW_ALPHA);
    }
    SelectObject(dc, old);
    DeleteDC(dc);
    DeleteObject(bitmap);
  }
  return ok;
}
void hide() {
  if (overlay && IsWindowVisible(overlay))
    ShowWindow(overlay, SW_HIDE);
}
void sync() {
  if (!menuPainted || !query.empty() || !IsWindowVisible(win) || integration::cloaked(win) ||
      ((!bench || testFullscreen) && GetForegroundWindow() != win)) {
    hide();
    return;
  }
  bool app = panel::active() && !panel::view.global;
  if (!app && !appearance::current.avatar) {
    hide();
    return;
  }
  POINT at{px(304 + (panel::width - W) / 2), -px(25)};
  ClientToScreen(win, &at);
  MONITORINFO mi{sizeof(mi)};
  if (GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi))
    at.y = max(mi.rcWork.top, at.y);
  int size = px(64);
  if (!overlay)
    overlay = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"",
        WS_POPUP, 0, 0, size, size, win, nullptr, GetModuleHandleW(nullptr), nullptr);
  if (!overlay)
    return;
  wstring key = app ? panel::view.app.path : L"";
  if (abs(rendered) != size || key != renderedApp) {
    rendered = render(size, at, app) ? size : -size;
    renderedApp = move(key);
  }
  if (rendered < 0) {
    hide();
    return;
  }
  RECT r{};
  GetWindowRect(overlay, &r);
  if (!IsWindowVisible(overlay) || r.left != at.x || r.top != at.y)
    SetWindowPos(overlay, nullptr, at.x, at.y, size, size,
                 SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOZORDER);
}
} // namespace portrait
