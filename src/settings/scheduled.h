#pragma once
#include <taskschd.h>
#include <sddl.h>
#include <oleauto.h>

namespace scheduled {
using catalog::ComPtr;
enum class Mode { off, normal, admin, conflict };
constexpr auto tag = L"CoShell.Login.4094B70B";
struct Text {
  BSTR value{};
  Text() = default;
  explicit Text(const wchar_t *s) : value(SysAllocString(s)) {}
  Text(const Text &) = delete;
  ~Text() { SysFreeString(value); }
  operator BSTR() const { return value; }
  bool equals(const wchar_t *s) const { return value && !_wcsicmp(value, s); }
};
wstring sid() {
  HANDLE token{};
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    return {};
  DWORD size{};
  GetTokenInformation(token, TokenUser, nullptr, 0, &size);
  vector<BYTE> bytes(size);
  LPWSTR s{};
  if (GetTokenInformation(token, TokenUser, bytes.data(), size, &size))
    ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER *>(bytes.data())->User.Sid, &s);
  CloseHandle(token);
  wstring id = s ? s : L"";
  LocalFree(s);
  return id;
}
struct Login {
  ComPtr<ITaskService> service;
  ComPtr<ITaskFolder> root;
  wstring user = sid();
  Text name{(wstring(tag) + L"." + user).c_str()};
  VARIANT empty{};
  bool connect() {
    return !user.empty() &&
           SUCCEEDED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER,
                                      IID_PPV_ARGS(&service))) &&
           SUCCEEDED(service->Connect(empty, empty, empty, empty)) &&
           SUCCEEDED(service->GetFolder(Text(L"\\"), &root));
  }
  Mode inspect() {
    if (!installed::active || bench || smoke || !connect())
      return Mode::conflict;
    ComPtr<IRegisteredTask> task;
    auto hr = root->GetTask(name, &task);
    if (hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND))
      return Mode::off;
    ComPtr<ITaskDefinition> def;
    ComPtr<IRegistrationInfo> info;
    ComPtr<IActionCollection> actions;
    ComPtr<IAction> action;
    ComPtr<IExecAction> exec;
    ComPtr<IPrincipal> principal;
    Text source, path, args;
    long count{};
    TASK_RUNLEVEL_TYPE level{};
    if (FAILED(hr) || FAILED(task->get_Definition(&def)) ||
        FAILED(def->get_RegistrationInfo(&info)) || FAILED(info->get_Source(&source.value)) ||
        !source.equals(tag) || FAILED(def->get_Actions(&actions)) ||
        FAILED(actions->get_Count(&count)) || count != 1 || FAILED(actions->get_Item(1, &action)) ||
        FAILED(action.As(&exec)) || FAILED(exec->get_Path(&path.value)) ||
        !path.equals(startup::executable().c_str()) || FAILED(exec->get_Arguments(&args.value)) ||
        !args.equals(L"--startup") || FAILED(def->get_Principal(&principal)) ||
        FAILED(principal->get_RunLevel(&level)))
      return Mode::conflict;
    return level == TASK_RUNLEVEL_HIGHEST ? Mode::admin : Mode::normal;
  }
  bool set(Mode mode, bool fresh = false) {
    auto old = inspect();
    if (old == Mode::conflict || mode == Mode::conflict || !IsUserAnAdmin() ||
        (fresh && old != Mode::off))
      return false;
    if (mode == old)
      return true;
    if (mode == Mode::off)
      return SUCCEEDED(root->DeleteTask(name, 0));
    return submit(mode, old == Mode::off ? TASK_CREATE : TASK_UPDATE);
  }
  bool validate(Mode mode) { return bench && connect() && submit(mode, TASK_VALIDATE_ONLY); }

private:
  bool submit(Mode mode, TASK_CREATION flags) {
    ComPtr<ITaskDefinition> def;
    ComPtr<IRegistrationInfo> info;
    ComPtr<IPrincipal> principal;
    ComPtr<ITaskSettings> limits;
    ComPtr<ITriggerCollection> triggers;
    ComPtr<ITrigger> trigger;
    ComPtr<ILogonTrigger> login;
    ComPtr<IActionCollection> actions;
    ComPtr<IAction> action;
    ComPtr<IExecAction> exec;
    auto exe = startup::executable();
    Text id(user.c_str());
    if (FAILED(service->NewTask(0, &def)) || FAILED(def->get_RegistrationInfo(&info)) ||
        FAILED(info->put_Source(Text(tag))) || FAILED(info->put_Author(Text(L"CoShell"))) ||
        FAILED(def->get_Principal(&principal)) || FAILED(principal->put_UserId(id)) ||
        FAILED(principal->put_LogonType(TASK_LOGON_INTERACTIVE_TOKEN)) ||
        FAILED(principal->put_RunLevel(mode == Mode::admin ? TASK_RUNLEVEL_HIGHEST
                                                           : TASK_RUNLEVEL_LUA)) ||
        FAILED(def->get_Settings(&limits)) ||
        FAILED(limits->put_DisallowStartIfOnBatteries(VARIANT_FALSE)) ||
        FAILED(limits->put_StopIfGoingOnBatteries(VARIANT_FALSE)) ||
        FAILED(limits->put_ExecutionTimeLimit(Text(L"PT0S"))) ||
        FAILED(def->get_Triggers(&triggers)) ||
        FAILED(triggers->Create(TASK_TRIGGER_LOGON, &trigger)) || FAILED(trigger.As(&login)) ||
        FAILED(login->put_UserId(id)) || FAILED(def->get_Actions(&actions)) ||
        FAILED(actions->Create(TASK_ACTION_EXEC, &action)) || FAILED(action.As(&exec)) ||
        FAILED(exec->put_Path(Text(exe.c_str()))) ||
        FAILED(exec->put_WorkingDirectory(Text(exe.parent_path().c_str()))) ||
        FAILED(exec->put_Arguments(Text(L"--startup"))))
      return false;
    VARIANT account{};
    account.vt = VT_BSTR;
    account.bstrVal = id;
    ComPtr<IRegisteredTask> registered;
    return SUCCEEDED(root->RegisterTaskDefinition(
        name, def.Get(), flags, account, empty, TASK_LOGON_INTERACTIVE_TOKEN, empty, &registered));
  }
};
const wchar_t *command(Mode mode) {
  return mode == Mode::off     ? L"--login-off"
         : mode == Mode::admin ? L"--login-admin"
                               : L"--login-normal";
}
bool configure(Mode mode) {
  if (IsUserAnAdmin())
    return Login{}.set(mode);
  auto exe = startup::executable();
  SHELLEXECUTEINFOW op{sizeof(op)};
  op.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
  op.lpVerb = L"runas";
  op.lpFile = exe.c_str();
  op.lpParameters = command(mode);
  op.nShow = SW_SHOWNORMAL;
  if (!ShellExecuteExW(&op) || !op.hProcess)
    return false;
  DWORD code{};
  bool ok = WaitForSingleObject(op.hProcess, 30000) == WAIT_OBJECT_0 &&
            GetExitCodeProcess(op.hProcess, &code) && !code;
  CloseHandle(op.hProcess);
  return ok;
}
} // namespace scheduled
