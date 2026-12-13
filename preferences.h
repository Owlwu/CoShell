#pragma once
namespace preferences {
HWND dialog = nullptr;
appearance::Options pending;
constexpr COLORREF colors[] = {RGB(235, 230, 252), base, RGB(218, 237, 253)};
void populate(HWND h) {
  int color = 3;
  for (int i = 0; i < 3; i++)
    if (colors[i] == pending.tint)
      color = i;
  SendDlgItemMessageW(h, 111, CB_SETCURSEL, color, 0);
  SendDlgItemMessageW(h, 113, TBM_SETPOS, TRUE, 100 - pending.opacity);
  SetDlgItemTextW(h, 125, (to_wstring(100 - pending.opacity) + L"%").c_str());
  SendDlgItemMessageW(h, 119, CB_SETCURSEL, pending.primary, 0);
  bool flags[] = {pending.acrylic, pending.settings, pending.files, pending.pinyin, pending.boost};
  for (int i = 0; i < 5; ++i)
    CheckDlgButton(h, 114 + i, flags[i] ? BST_CHECKED : BST_UNCHECKED);
  CheckDlgButton(h, 121, pending.winKey ? BST_CHECKED : BST_UNCHECKED);
  CheckDlgButton(h, 122, pending.startButton ? BST_CHECKED : BST_UNCHECKED);
  SetDlgItemTextW(h, 123,
                  integration::foundButton() ? L"实验功能，仅在 CoShell 运行时生效。"
                                             : L"未识别到独立开始按钮，点击将保留原行为。");
  InvalidateRect(GetDlgItem(h, 110), nullptr, TRUE);
}
INT_PTR CALLBACK handler(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == WM_INITDIALOG) {
    dialog = h;
    SetForegroundWindow(h);
    pending = appearance::current;
    auto add = [&](int id, LPCWSTR v) { SendDlgItemMessageW(h, id, CB_ADDSTRING, 0, LPARAM(v)); };
    for (auto v : {L"浅紫", L"雾灰", L"冰蓝", L"自定义"})
      add(111, v);
    SendDlgItemMessageW(h, 113, TBM_SETRANGE, TRUE, MAKELPARAM(0, appearance::maxTransparency));
    SendDlgItemMessageW(h, 113, TBM_SETPAGESIZE, 0, 5);
    add(119, L"跟随鼠标所在显示器");
    add(119, L"始终在主显示器");
    populate(h);
    return TRUE;
  }
  if (m == WM_DRAWITEM && w == 110) {
    auto d = (DRAWITEMSTRUCT *)l;
    auto dc = d->hDC;
    RECT r = d->rcItem;
    fill(dc, r, appearance::surface(pending.tint));
    int unit = GetDpiForWindow(h);
    int offset = MulDiv(20, unit, 96);
    r.left += offset;
    SetBkMode(dc, TRANSPARENT);
    HFONT title = CreateFontW(-MulDiv(19, unit, 96), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                              CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
    label(dc, r, L"CoShell", ink, title);
    DeleteObject(title);
    r.left += offset * 6;
    label(dc, r,
          to_wstring(apps.size()) + L" 个程序  ·  " + to_wstring(settings.size()) + L" 项设置",
          RGB(61, 66, 88), (HFONT)SendMessageW(h, WM_GETFONT, 0, 0));
    return TRUE;
  }
  if (m == WM_HSCROLL && HWND(l) == GetDlgItem(h, 113)) {
    int value = int(SendDlgItemMessageW(h, 113, TBM_GETPOS, 0, 0));
    pending.opacity = 100 - value;
    SetDlgItemTextW(h, 125, (to_wstring(value) + L"%").c_str());
    return TRUE;
  }
  if (m == WM_CLOSE) {
    EndDialog(h, IDCANCEL);
    return TRUE;
  }
  if (m != WM_COMMAND)
    return FALSE;
  int id = LOWORD(w);
  if (id == IDCANCEL) {
    EndDialog(h, IDCANCEL);
    return TRUE;
  }
  if (id == IDOK) {
    if (!(pending == appearance::current) && !appearance::save(appearance::path, pending)) {
      MessageBoxW(h, L"保存失败，请检查本地配置目录的权限。", L"CoShell", MB_ICONERROR);
      return TRUE;
    }
    appearance::current = pending;
    EndDialog(h, IDOK);
    return TRUE;
  }
  if (id == 121 || id == 122) {
    (id == 121 ? pending.winKey : pending.startButton) = IsDlgButtonChecked(h, id) == BST_CHECKED;
    return TRUE;
  }
  if (id == 124) {
    places::configure(h);
    return TRUE;
  }
  if (id == 120) {
    pending = {};
    populate(h);
    return TRUE;
  }
  if (id == 112 || (id == 111 && HIWORD(w) == CBN_SELCHANGE)) {
    int i = id == 112 ? 3 : int(SendDlgItemMessageW(h, 111, CB_GETCURSEL, 0, 0));
    if (i >= 0 && i < 3)
      pending.tint = colors[i];
    else {
      static COLORREF custom[16]{};
      CHOOSECOLORW c{sizeof(c)};
      c.hwndOwner = h;
      c.rgbResult = pending.tint;
      c.lpCustColors = custom;
      c.Flags = CC_FULLOPEN | CC_RGBINIT;
      if (ChooseColorW(&c))
        pending.tint = c.rgbResult;
    }
  } else if (id == 119 && HIWORD(w) == CBN_SELCHANGE) {
    pending.primary = SendDlgItemMessageW(h, 119, CB_GETCURSEL, 0, 0) == 1;
  } else if (id >= 114 && id <= 118 && HIWORD(w) == BN_CLICKED) {
    bool *flags[] = {&pending.acrylic, &pending.settings, &pending.files, &pending.pinyin,
                     &pending.boost};
    *flags[id - 114] = IsDlgButtonChecked(h, id) == BST_CHECKED;
  } else
    return FALSE;
  populate(h);
  return TRUE;
}
void show() {
  if (dialog) {
    SetForegroundWindow(dialog);
    return;
  }
  if (bench || modal)
    return;
  modal = true;
  hide();
  auto ret = DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), nullptr, handler, 0);
  dialog = nullptr;
  modal = false;
  if (ret == IDOK) {
    integration::apply();
    appearance::apply();
    openMenu();
  }
  if (ret == -1)
    MessageBoxW(nullptr, L"配置窗口无法打开。", L"CoShell", MB_ICONWARNING);
}
} // namespace preferences
