#pragma once
#include <commdlg.h>
namespace appearance {
constexpr int maxTransparency = 60;
struct Options {
  COLORREF tint = base;
  int opacity = 80;
  bool acrylic = false;
  bool settings = true, files = true, pinyin = true, boost = true, primary = false;
  bool winKey = false, startButton = false;
  bool avatar = true, placeIcons = true, largePrograms = false, largeSearch = false;
  bool modernFolder = true;
  int homeRows = pins::defaultRows;
  bool operator==(const Options &) const = default;
};
Options current;
fs::path path;
bool active = false;
// Retain readable dark text when the chosen tint is very dark.
COLORREF surface(COLORREF c = current.tint) {
  int darkest = min({GetRValue(c), GetGValue(c), GetBValue(c)});
  if (darkest >= 190)
    return c;
  int add = 190 - darkest;
  auto lighten = [&](int x) { return x + (255 - x) * add / (255 - darkest); };
  return RGB(lighten(GetRValue(c)), lighten(GetGValue(c)), lighten(GetBValue(c)));
}
COLORREF footer(COLORREF c) { return RGB(GetRValue(c) - 7, GetGValue(c) - 7, GetBValue(c) - 7); }
Options read(const fs::path &file) {
  Options data;
  ifstream in(file);
  if (!(in >> data.tint >> data.opacity >> data.acrylic) || data.tint > 0xffffff ||
      data.opacity < 100 - maxTransparency || data.opacity > 100)
    return {};
  Options extra = data;
  if (in >> extra.settings >> extra.files >> extra.pinyin >> extra.boost >> extra.primary) {
    bool key = false, button = false;
    if (in >> key >> button) {
      extra.winKey = key;
      extra.startButton = button;
      Options display = extra;
      if (in >> display.avatar >> display.placeIcons >> display.largePrograms >>
          display.largeSearch)
        extra = display;
      bool group;
      if (in >> group)
        extra.modernFolder = group;
      int count;
      if (in >> count && count >= pins::minRows && count <= pins::maxRows)
        extra.homeRows = count;
    }
    return extra;
  }
  return data;
}
bool save(const fs::path &file, const Options &data) {
  if (file.empty())
    return false;
  error_code ec;
  fs::create_directories(file.parent_path(), ec);
  if (ec)
    return false;
  auto temp = file;
  temp += L".tmp";
  ofstream out(temp);
  out << data.tint << " " << data.opacity << " " << data.acrylic << " " << data.settings << " "
      << data.files << " " << data.pinyin << " " << data.boost << " " << data.primary << " "
      << data.winKey << " " << data.startButton << " " << data.avatar << " " << data.placeIcons
      << " " << data.largePrograms << " " << data.largeSearch << " " << data.modernFolder << " "
      << data.homeRows << "\n";
  out.close();
  return out && MoveFileExW(temp.c_str(), file.c_str(),
                            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
void apply() {
  HIGHCONTRASTW hc{sizeof(hc)};
  SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0);
  DWORD effects = 1, size = sizeof(effects);
  RegGetValueW(HKEY_CURRENT_USER,
               L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
               L"EnableTransparency", RRF_RT_REG_DWORD, nullptr, &effects, &size);
  bool enabled = current.opacity < 100 && effects && !(hc.dwFlags & HCF_HIGHCONTRASTON);
  bool clear = enabled && !current.acrylic;
  MARGINS glass{-1, -1, -1, -1}, solid{};
  DWM_SYSTEMBACKDROP_TYPE material =
      enabled && current.acrylic ? DWMSBT_TRANSIENTWINDOW : DWMSBT_NONE;
  DWM_BLURBEHIND blur{};
  blur.dwFlags = DWM_BB_ENABLE;
  blur.fEnable = clear;
  if (clear) {
    // Enable per-pixel alpha without requesting a blurred backdrop.
    blur.hRgnBlur = CreateRectRgn(0, 0, -1, -1);
    blur.dwFlags |= DWM_BB_BLURREGION;
  }
  auto status = DwmEnableBlurBehindWindow(win, &blur);
  if (blur.hRgnBlur)
    DeleteObject(blur.hRgnBlur);
  auto backdrop =
      DwmSetWindowAttribute(win, DWMWA_SYSTEMBACKDROP_TYPE, &material, sizeof(material));
  active = enabled && (clear ? SUCCEEDED(status) : SUCCEEDED(backdrop)) &&
           SUCCEEDED(DwmExtendFrameIntoClientArea(win, &glass));
  if (!active) {
    material = DWMSBT_NONE;
    if (clear) {
      blur.dwFlags = DWM_BB_ENABLE;
      blur.fEnable = FALSE;
      DwmEnableBlurBehindWindow(win, &blur);
    }
    DwmExtendFrameIntoClientArea(win, &solid);
    DwmSetWindowAttribute(win, DWMWA_SYSTEMBACKDROP_TYPE, &material, sizeof(material));
  }
  InvalidateRect(win, nullptr, FALSE);
}
// Both columns use the same tint on the home screen.
// The search pane, icons and type remain opaque even with a white custom color.
void composite(DWORD *bits, int w, int h, bool home, const DWORD *mask) {
  auto c = surface();
  auto premultiply = [](DWORD rgb, DWORD alpha) {
    return (alpha << 24) | RGB(GetRValue(rgb) * alpha / 255, GetGValue(rgb) * alpha / 255,
                               GetBValue(rgb) * alpha / 255);
  };
  auto bgr = [](COLORREF color) {
    return RGB(GetBValue(color), GetGValue(color), GetRValue(color));
  };
  DWORD alpha = (current.opacity * 255 + 50) / 100;
  DWORD body = bgr(c), bottom = bgr(footer(c));
  DWORD bodyTint = premultiply(body, alpha), bottomTint = premultiply(bottom, alpha);
  int split = px(menuHeight() - 47);
  RECT pane = box(6, 7, 400, contentBottom() - 7), input = box(12, menuHeight() - 36, 237, 24);
  for (int y = 0; y < h; ++y) {
    DWORD rgb = y < split ? body : bottom, tint = y < split ? bodyTint : bottomTint;
    bool panelY = !home && y >= pane.top && y < pane.bottom;
    bool inputY = y >= input.top && y < input.bottom;
    for (int x = 0; x < w; ++x) {
      DWORD &pixel = bits[y * w + x];
      if (pixel == rgb && !(panelY && x >= pane.left && x < pane.right) &&
          !(inputY && x >= input.left && x < input.right))
        pixel = tint;
      else
        pixel |= 0xff000000;
      if (mask && mask[y * w + x]) {
        // DWM needs one coverage value for all channels over an unknown backdrop.
        DWORD m = mask[y * w + x];
        DWORD coverage = (GetRValue(m) + 2 * GetGValue(m) + GetBValue(m) + 2) / 4;
        auto over = [coverage](DWORD fg, DWORD bg) {
          return (fg * coverage + bg * (255 - coverage) + 127) / 255;
        };
        DWORD fg = bgr(ink);
        pixel = (over(255, pixel >> 24) << 24) |
                RGB(over(fg & 255, pixel & 255), over((fg >> 8) & 255, (pixel >> 8) & 255),
                    over(fg >> 16, (pixel >> 16) & 255));
      }
    }
  }
}
void show() {
  if (bench || modal)
    return;
  modal = true;
  HMENU m = CreatePopupMenu();
  auto option = [&](UINT id, const wchar_t *label, bool checked = false) {
    AppendMenuW(m, MF_STRING | (checked ? MF_CHECKED : 0), id, label);
  };
  auto sep = [&] { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); };
  option(1, L"浅紫", current.tint == RGB(235, 230, 252));
  option(2, L"雾灰", current.tint == base);
  option(3, L"冰蓝", current.tint == RGB(218, 237, 253));
  option(4, L"自定义底色…");
  sep();
  option(5, L"亚克力效果", current.acrylic);
  for (int i = 0; i <= maxTransparency; i += 10)
    option(100 - i, (L"菜单透明度  " + to_wstring(i) + L"%").c_str(), current.opacity == 100 - i);
  sep();
  option(6, L"恢复默认外观");
  RECT r;
  GetWindowRect(win, &r);
  int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_BOTTOMALIGN | TPM_RIGHTALIGN, r.right - px(10),
                          r.bottom - px(42), 0, win, nullptr);
  DestroyMenu(m);
  auto next = current;
  if (id == 1)
    next.tint = RGB(235, 230, 252);
  if (id == 2)
    next.tint = base;
  if (id == 3)
    next.tint = RGB(218, 237, 253);
  if (id == 4) {
    static COLORREF custom[16]{};
    CHOOSECOLORW pick{sizeof(pick)};
    pick.hwndOwner = win;
    pick.rgbResult = current.tint;
    pick.lpCustColors = custom;
    pick.Flags = CC_RGBINIT | CC_FULLOPEN;
    if (ChooseColorW(&pick))
      next.tint = pick.rgbResult;
  }
  if (id == 5) {
    next.acrylic = !next.acrylic;
  }
  if (id >= 100 - maxTransparency && id <= 100)
    next.opacity = id;
  if (id == 6) {
    next.tint = Options{}.tint;
    next.opacity = Options{}.opacity;
    next.acrylic = Options{}.acrylic;
  }
  if (next != current) {
    current = next;
    apply();
    if (!save(path, current))
      MessageBoxW(win, L"外观仅在本次运行生效，无法写入本地配置。", L"CoShell", MB_ICONWARNING);
  }
  modal = false;
  if (GetForegroundWindow() != win)
    hide();
  else
    SetFocus(edit);
}
} // namespace appearance
