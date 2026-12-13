#pragma once
#include <commdlg.h>
namespace appearance {
struct Options {
  COLORREF tint = RGB(235, 230, 252);
  int opacity = 80;
  bool acrylic = true;
  bool settings = true, files = true, pinyin = true, boost = true, primary = false;
  bool winKey = false, startButton = false;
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
Options read(const fs::path &file) {
  Options data;
  ifstream in(file);
  if (!(in >> data.tint >> data.opacity >> data.acrylic) || data.tint > 0xffffff ||
      data.opacity < 60 || data.opacity > 100)
    return {};
  Options extra = data;
  if (in >> extra.settings >> extra.files >> extra.pinyin >> extra.boost >> extra.primary) {
    bool key = false, button = false;
    if (in >> key >> button) {
      extra.winKey = key;
      extra.startButton = button;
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
      << data.winKey << " " << data.startButton << "\n";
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
  MARGINS glass{-1, -1, -1, -1}, solid{};
  DWM_SYSTEMBACKDROP_TYPE material = DWMSBT_TRANSIENTWINDOW;
  active = current.acrylic && current.opacity < 100 && effects &&
           !(hc.dwFlags & HCF_HIGHCONTRASTON) &&
           SUCCEEDED(DwmSetWindowAttribute(win, DWMWA_SYSTEMBACKDROP_TYPE, &material,
                                           sizeof(material))) &&
           SUCCEEDED(DwmExtendFrameIntoClientArea(win, &glass));
  if (!active) {
    material = DWMSBT_NONE;
    DwmExtendFrameIntoClientArea(win, &solid);
    DwmSetWindowAttribute(win, DWMWA_SYSTEMBACKDROP_TYPE, &material, sizeof(material));
  }
  InvalidateRect(win, nullptr, FALSE);
}
// GDI clears alpha when drawing. Give only the surrounding tint partial coverage.
// The search pane, icons and type remain opaque even with a white custom color.
void composite(DWORD *bits, int w, int h, bool home) {
  auto c = surface();
  DWORD rgb = RGB(GetBValue(c), GetGValue(c), GetRValue(c));
  DWORD alpha = (current.opacity * 255 + 50) / 100;
  DWORD tint = (alpha << 24) | RGB(GetBValue(c) * alpha / 255, GetGValue(c) * alpha / 255,
                                   GetRValue(c) * alpha / 255);
  RECT pane = home ? box(6, 6, 253, 403) : box(6, 7, 400, 381), input = box(11, 428, 238, 24);
  for (int y = 0; y < h; ++y) {
    bool panelY = y >= pane.top && y < pane.bottom;
    bool inputY = y >= input.top && y < input.bottom;
    for (int x = 0; x < w; ++x) {
      DWORD &pixel = bits[y * w + x];
      if ((pixel & 0xffffff) == rgb && !(panelY && x >= pane.left && x < pane.right) &&
          !(inputY && x >= input.left && x < input.right))
        pixel = tint;
      else
        pixel |= 0xff000000;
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
  option(1, L"浅紫", current.tint == Options{}.tint);
  option(2, L"雾灰", current.tint == base);
  option(3, L"冰蓝", current.tint == RGB(218, 237, 253));
  option(4, L"自定义底色…");
  sep();
  option(5, L"亚克力效果", current.acrylic);
  for (int i : {60, 70, 80, 90, 100})
    option(i, (L"底色不透明度  " + to_wstring(i) + L"%").c_str(), current.opacity == i);
  sep();
  option(6, L"恢复默认外观");
  RECT r;
  GetWindowRect(win, &r);
  int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_BOTTOMALIGN | TPM_RIGHTALIGN, r.right - px(10),
                          r.bottom - px(42), 0, win, nullptr);
  DestroyMenu(m);
  auto next = current;
  if (id == 1)
    next.tint = Options{}.tint;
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
    if (next.acrylic && next.opacity == 100)
      next.opacity = 80;
  }
  if (id >= 60) {
    next.opacity = id;
    next.acrylic = id < 100;
  }
  if (id == 6) {
    next.tint = Options{}.tint;
    next.opacity = 80;
    next.acrylic = true;
  }
  if (next != current) {
    current = next;
    apply();
    if (!save(path, current))
      MessageBoxW(win, L"外观仅在本次运行生效，无法写入本地配置。", L"CoShell", MB_ICONWARNING);
  }
  modal = false;
  if (GetForegroundWindow() != win)
    ShowWindow(win, SW_HIDE);
  else
    SetFocus(edit);
}
} // namespace appearance
