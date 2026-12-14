#pragma once
void run(const wstring &target, const wchar_t *args) {
  if (bench || target.empty())
    return;
  hide();
  if (INT_PTR(ShellExecuteW(nullptr, L"open", target.c_str(), args, nullptr, SW_SHOWNORMAL)) <= 32)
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
