#pragma once
#include <future>
#include <propkey.h>
#include <wrl/client.h>
#include <shellscalingapi.h>
namespace catalog {
using Microsoft::WRL::ComPtr;
constexpr wstring_view prefix = L"shell:AppsFolder\\";
bool packaged(const Item &item) { return item.type == 0 && item.path.starts_with(prefix); }
int count = 0;
map<wstring, wstring> desktopIds;
// AppsFolder exposes only shell launch entries. A packaged app's AUMID includes '!'.
void addPackages(vector<Item> &packages) {
  ComPtr<IShellItem> folder;
  ComPtr<IEnumShellItems> list;
  if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, nullptr,
                                  IID_PPV_ARGS(&folder))) ||
      FAILED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&list))))
    return;
  ComPtr<IShellItem> raw;
  while (list->Next(1, raw.ReleaseAndGetAddressOf(), nullptr) == S_OK) {
    ComPtr<IShellItem2> app;
    if (FAILED(raw.As(&app)))
      continue;
    PWSTR id = nullptr, name = nullptr;
    if (FAILED(app->GetString(PKEY_AppUserModel_ID, &id)) || !id)
      continue;
    wstring appId(id);
    CoTaskMemFree(id);
    if (appId.find(L'!') == wstring::npos) {
      PWSTR location = nullptr;
      if (SUCCEEDED(app->GetDisplayName(SIGDN_FILESYSPATH, &location)) && location) {
        desktopIds[lower(location)] = appId;
        CoTaskMemFree(location);
      }
      continue;
    }
    if (appId.find_first_of(L"/\\:\r\n") != wstring::npos)
      continue;
    if (FAILED(app->GetDisplayName(SIGDN_NORMALDISPLAY, &name)) || !name)
      continue;
    wstring title(name);
    CoTaskMemFree(name);
    if (title.empty())
      continue;
    auto path = wstring(prefix) + appId;
    if (any_of(packages.begin(), packages.end(), [&](auto &a) { return a.path == path; }))
      continue;
    wstring key = lower(title);
    if (appId.starts_with(L"Microsoft.WindowsCalculator_"))
      key = L"calculator";
    if (appId.starts_with(L"Microsoft.WindowsNotepad_"))
      key = L"notepad";
    if (appId.starts_with(L"Microsoft.WindowsStore_"))
      key = L"microsoft store";
    if (appId.starts_with(L"Microsoft.WindowsTerminal_"))
      key = L"terminal";
    if (appId.starts_with(L"Microsoft.ScreenSketch_"))
      key = L"snipping tool";
    if (lower(appId).starts_with(L"windows.immersivecontrolpanel_"))
      continue;
    packages.push_back({title, path, key});
  }
}
future<vector<Item>> job;
void start() {
  job = async(launch::async, [] {
    vector<Item> entries;
    if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
      addPackages(entries);
      CoUninitialize();
    }
    for (auto &entry : entries)
      search::prepare(entry);
    return entries;
  });
}
void merge() {
  if (!job.valid())
    return;
  auto incoming = job.get();
  count = int(incoming.size());
  for (auto &item : incoming)
    library::apply(item);
  apps.insert(apps.end(), make_move_iterator(incoming.begin()), make_move_iterator(incoming.end()));
  stable_sort(apps.begin(), apps.end(), [](const Item &a, const Item &b) { return a.key < b.key; });
}
HRESULT launch(const Item &item) {
  if (!packaged(item))
    return E_INVALIDARG;
  ComPtr<IApplicationActivationManager> manager;
  auto hr = CoCreateInstance(CLSID_ApplicationActivationManager, nullptr, CLSCTX_LOCAL_SERVER,
                             IID_PPV_ARGS(&manager));
  DWORD pid = 0;
  if (SUCCEEDED(hr))
    hr = manager->ActivateApplication(item.path.c_str() + prefix.size(), nullptr, AO_NONE, &pid);
  return hr;
}
HICON packageIcon(const Item &item, bool large) {
  PIDLIST_ABSOLUTE id = nullptr;
  if (FAILED(SHParseDisplayName(item.path.c_str(), nullptr, &id, 0, nullptr)))
    return nullptr;
  SHFILEINFOW info{};
  SHGetFileInfoW(reinterpret_cast<PCWSTR>(id), 0, &info, sizeof(info),
                 SHGFI_PIDL | SHGFI_ICON | (large ? SHGFI_LARGEICON : SHGFI_SMALLICON));
  ILFree(id);
  return info.hIcon;
}
void moreSettings() {
  const Item extra[] = {
      {L"启动应用", L"ms-settings:startupapps", L"startup apps", 1},
      {L"可选功能", L"ms-settings:optionalfeatures", L"optional features", 1},
      {L"字体", L"ms-settings:fonts", L"fonts", 1},
      {L"开始菜单", L"ms-settings:personalization-start", L"start menu", 1},
      {L"锁屏界面", L"ms-settings:lockscreen", L"lock screen", 1},
      {L"输入设置", L"ms-settings:typing", L"typing", 1},
      {L"键盘", L"ms-settings:easeofaccess-keyboard", L"keyboard", 1},
      {L"鼠标指针和触控", L"ms-settings:easeofaccess-mousepointer", L"mouse pointer", 1},
      {L"打印机和扫描仪", L"ms-settings:printers", L"printers", 1},
      {L"USB 设备", L"ms-settings:usb", L"usb", 1},
      {L"以太网", L"ms-settings:network-ethernet", L"ethernet", 1},
      {L"无线网络", L"ms-settings:network-wifi", L"wifi", 1},
      {L"移动热点", L"ms-settings:network-mobilehotspot", L"hotspot", 1},
      {L"网络代理", L"ms-settings:network-proxy", L"proxy", 1},
      {L"VPN", L"ms-settings:network-vpn", L"vpn", 1},
      {L"高级网络设置", L"ms-settings:network-advancedsettings", L"advanced network", 1},
      {L"多任务处理", L"ms-settings:multitasking", L"multitasking", 1},
      {L"剪贴板", L"ms-settings:clipboard", L"clipboard", 1},
      {L"夜间模式", L"ms-settings:nightlight", L"night light", 1},
      {L"高级显示", L"ms-settings:display-advanced", L"advanced display", 1},
      {L"图形设置", L"ms-settings:display-advancedgraphics", L"graphics", 1},
      {L"音量合成器", L"ms-settings:apps-volume", L"volume mixer", 1},
      {L"游戏模式", L"ms-settings:gaming-gamemode", L"game mode", 1},
      {L"放大镜", L"ms-settings:easeofaccess-magnifier", L"magnifier", 1},
      {L"讲述人", L"ms-settings:easeofaccess-narrator", L"narrator", 1},
      {L"辅助功能视觉效果", L"ms-settings:easeofaccess-visualeffects", L"visual effects", 1},
      {L"颜色筛选器", L"ms-settings:easeofaccess-colorfilter", L"color filters", 1},
      {L"系统激活", L"ms-settings:activation", L"activation", 1},
      {L"疑难解答", L"ms-settings:troubleshoot", L"troubleshoot", 1},
      {L"系统恢复", L"ms-settings:recovery", L"recovery", 1},
      {L"更新历史记录", L"ms-settings:windowsupdate-history", L"update history", 1}};
  settings.insert(settings.end(), begin(extra), end(extra));
}
} // namespace catalog
// Fit the whole menu inside the usable monitor area, including negative desktop coordinates.
int fitDpi(RECT r, int target) {
  return max(1, min({target, int((r.right - r.left) * 96 / W),
                     int((r.bottom - r.top) * 96 / (menuHeight() + 7))}));
}
RECT placement(RECT r, int target, bool align = false, int startX = 0) {
  int d = fitDpi(r, target), width = MulDiv(W, d, 96), height = MulDiv(menuHeight(), d, 96);
  int left = r.left + (r.right - r.left - width) / 2;
  if (align)
    left = clamp(startX - MulDiv(104, d, 96), int(r.left), int(r.right) - width);
  int top = max(int(r.top), int(r.bottom - height - MulDiv(7, d, 96)));
  return {left, top, left + width, top + height};
}
