#pragma once
#include <shldisp.h>
#include <exdisp.h>
// Use the desktop shell's token for ordinary launches from an elevated menu.
bool openFromDesktop(const wstring &target, const wchar_t *args) {
  using catalog::ComPtr;
  ComPtr<IShellWindows> windows;
  ComPtr<IDispatch> desktop, background, application;
  ComPtr<IServiceProvider> services;
  ComPtr<IShellBrowser> browser;
  ComPtr<IShellView> view;
  ComPtr<IShellFolderViewDual> folderView;
  ComPtr<IShellDispatch2> shell;
  VARIANT location{}, empty{};
  location.vt = VT_I4;
  location.lVal = CSIDL_DESKTOP;
  long hwnd = 0;
  if (FAILED(CoCreateInstance(CLSID_ShellWindows, nullptr, CLSCTX_LOCAL_SERVER,
                              IID_PPV_ARGS(&windows))) ||
      windows->FindWindowSW(&location, &empty, SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH,
                            &desktop) != S_OK ||
      FAILED(desktop.As(&services)) ||
      FAILED(services->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&browser))) ||
      FAILED(browser->QueryActiveShellView(&view)) ||
      FAILED(view->GetItemObject(SVGIO_BACKGROUND, IID_PPV_ARGS(&background))) ||
      FAILED(background.As(&folderView)) || FAILED(folderView->get_Application(&application)) ||
      FAILED(application.As(&shell)))
    return false;
  BSTR file = SysAllocString(target.c_str());
  VARIANT params{};
  if (args) {
    params.vt = VT_BSTR;
    params.bstrVal = SysAllocString(args);
  }
  bool ok = file && (!args || params.bstrVal) &&
            SUCCEEDED(shell->ShellExecute(file, params, empty, empty, empty));
  VariantClear(&params);
  SysFreeString(file);
  return ok;
}
void run(const wstring &target, const wchar_t *args) {
  if (bench || target.empty())
    return;
  hide();
  if (IsUserAnAdmin() ? !openFromDesktop(target, args)
                      : INT_PTR(ShellExecuteW(nullptr, L"open", target.c_str(), args, nullptr,
                                              SW_SHOWNORMAL)) <= 32)
    MessageBoxW(nullptr, L"无法打开所选项目。", L"CoShell", MB_ICONWARNING);
}
void launchItem(const Item &a) {
  if (bench)
    return;
  if (!catalog::packaged(a)) {
    run(a.path);
    return;
  }
  hide();
  if (FAILED(catalog::launch(a)))
    run(a.path);
}
