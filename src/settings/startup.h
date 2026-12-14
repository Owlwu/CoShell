#pragma once
namespace startup {
enum class State { off, current, legacy, conflict };
fs::path shortcut() {
  // Diagnostic dialogs also exercise Restore defaults and Save.
  if (bench || smoke)
    return {};
  auto dir = folder(FOLDERID_Startup);
  return dir.empty() ? fs::path{} : fs::path(dir) / L"CoShell.lnk";
}
fs::path executable() {
  wchar_t path[32768]{};
  DWORD n = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
  return n && n < ARRAYSIZE(path) ? fs::path(path) : fs::path{};
}
bool requestAdmin(const wchar_t *args) {
  auto exe = executable();
  if (exe.empty() || IsUserAnAdmin())
    return false;
  SHELLEXECUTEINFOW launch{sizeof(launch)};
  launch.fMask = SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
  launch.lpVerb = L"runas";
  launch.lpFile = exe.c_str();
  launch.lpParameters = args;
  launch.nShow = SW_SHOWNORMAL;
  if (ShellExecuteExW(&launch))
    return true;
  if (GetLastError() != ERROR_CANCELLED)
    MessageBoxW(nullptr, L"无法请求管理员权限。", L"CoShell", MB_ICONWARNING);
  return false;
}
State inspect(const fs::path &path) {
  if (path.empty())
    return State::conflict;
  error_code ec;
  if (!fs::exists(path, ec))
    return ec ? State::conflict : State::off;
  catalog::ComPtr<IShellLinkW> link;
  catalog::ComPtr<IPersistFile> file;
  wchar_t target[32768]{}, args[1024]{};
  if (FAILED(
          CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) ||
      FAILED(link.As(&file)) || FAILED(file->Load(path.c_str(), STGM_READ)) ||
      link->GetPath(target, ARRAYSIZE(target), nullptr, SLGP_RAWPATH) != S_OK ||
      FAILED(link->GetArguments(args, ARRAYSIZE(args))) ||
      _wcsicmp(fs::path(target).filename().c_str(), L"CoShell.exe") ||
      (*args && wcscmp(args, L"--startup")))
    return State::conflict;
  return *args && !_wcsicmp(target, executable().c_str()) ? State::current : State::legacy;
}
bool save(const fs::path &path, bool enable) {
  auto state = inspect(path);
  if (state == State::conflict)
    return false;
  if (!enable)
    return state == State::off || DeleteFileW(path.c_str());
  if (state == State::current)
    return true;
  auto exe = executable();
  catalog::ComPtr<IShellLinkW> link;
  catalog::ComPtr<IPersistFile> file;
  if (exe.empty() ||
      FAILED(
          CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link))) ||
      FAILED(link.As(&file)) || FAILED(link->SetPath(exe.c_str())) ||
      FAILED(link->SetWorkingDirectory(exe.parent_path().c_str())) ||
      FAILED(link->SetArguments(L"--startup")))
    return false;
  // Keep a working shortcut intact if the replacement cannot be written.
  wchar_t temp[MAX_PATH]{};
  if (!GetTempFileNameW(path.parent_path().c_str(), L"csh", 0, temp))
    return false;
  if (SUCCEEDED(file->Save(temp, FALSE)) &&
      MoveFileExW(temp, path.c_str(), state == State::off ? 0 : MOVEFILE_REPLACE_EXISTING))
    return true;
  DeleteFileW(temp);
  return false;
}
} // namespace startup
