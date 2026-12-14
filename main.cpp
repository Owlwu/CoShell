#include <windows.h>
#pragma comment(                                                                                   \
    linker,                                                                                        \
    "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#include "vendor/everything_ipc.h"
#include <algorithm>
#include <chrono>
#include <commctrl.h>
#include <cwctype>
#include <dwmapi.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <psapi.h>
#include <powrprof.h>
#include <wtsapi32.h>
#include <shellapi.h>
#include <shlobj.h>
#include <string>
#include <vector>

#include <windowsx.h>
using std::max;
using std::min;
#include <gdiplus.h>
using namespace std;
namespace fs = std::filesystem;
using Clock = chrono::steady_clock;
double elapsed(Clock::time_point t) {
  return chrono::duration<double, milli>(Clock::now() - t).count();
}
struct Item {
  wstring name, path, key;
  int type = 0;
  wstring literal, alias, full, initials, original, programFolder;
  bool directory = false;
};
struct Row {
  RECT r;
  Item item;
  int action;
};
vector<Item> apps, docs,
    settings = {{L"控制面板", L"control.exe", L"control panel", 1},
                {L"设置", L"ms-settings:", L"settings", 1},
                {L"显示设置", L"ms-settings:display", L"display", 1},
                {L"更改鼠标设置", L"ms-settings:mousetouchpad", L"mouse", 1},
                {L"个性化", L"ms-settings:personalization", L"personalization", 1},
                {L"蓝牙和设备", L"ms-settings:bluetooth", L"bluetooth", 1},
                {L"网络和 Internet", L"ms-settings:network-status", L"network", 1},
                {L"已安装的应用", L"ms-settings:appsfeatures", L"apps", 1},
                {L"声音", L"ms-settings:sound", L"audio sound", 1},
                {L"Windows 更新", L"ms-settings:windowsupdate", L"windows update", 1},
                {L"电源和电池", L"ms-settings:powersleep", L"power battery", 1},
                {L"壁纸", L"ms-settings:personalization-background", L"wallpaper", 1},
                {L"主题", L"ms-settings:themes", L"themes", 1},
                {L"颜色", L"ms-settings:personalization-colors", L"colors", 1},
                {L"默认应用", L"ms-settings:defaultapps", L"default apps", 1},
                {L"日期和时间", L"ms-settings:dateandtime", L"date time", 1},
                {L"语言和区域", L"ms-settings:regionlanguage", L"region language", 1},
                {L"存储", L"ms-settings:storagesense", L"storage", 1},
                {L"通知", L"ms-settings:notifications", L"notifications", 1},
                {L"关于本机", L"ms-settings:about", L"about", 1},
                {L"任务栏设置", L"ms-settings:taskbar", L"taskbar", 1}};
vector<Row> rows;
HWND win, edit, ev;
HFONT normal, captionFont, glyph, symbolFont, arrowFont, menuFont;
int dpi = 96, sel = 0, hover = -1, page = 0;
bool keyboardSelection = false;
bool smoke = false, all = false, bench = false, online = false, waiting = false, modal = false,
     hot = false;
wstring query, downloads;
DWORD serial = 103;
map<wstring, HICON> cache;
constexpr int W = 412, homeRowHeight = 38;
int contentBottom();
int menuHeight();
constexpr COLORREF ink = RGB(10, 10, 10), blue = RGB(21, 84, 166), paper = RGB(255, 255, 255),
                   base = RGB(243, 243, 243);
int px(int a) { return MulDiv(a, dpi, 96); }
RECT box(int x, int y, int w, int h) { return {px(x), px(y), px(x + w), px(y + h)}; }
wstring lower(wstring s) {
  if (!s.empty())
    CharLowerBuffW(s.data(), DWORD(s.size()));
  return s;
}
wstring folder(REFKNOWNFOLDERID id) {
  PWSTR p = nullptr;
  if (FAILED(SHGetKnownFolderPath(id, 0, nullptr, &p)))
    return {};
  wstring s(p);
  CoTaskMemFree(p);
  return s;
}
void indexApps() {
  downloads = folder(FOLDERID_Downloads);
  map<wstring, Item> unique;
  for (auto root : {folder(FOLDERID_CommonPrograms), folder(FOLDERID_Programs)}) {
    if (root.empty())
      continue;
    error_code ec;
    for (fs::recursive_directory_iterator
             it(root, fs::directory_options::skip_permission_denied, ec),
         end;
         it != end && !ec; it.increment(ec)) {
      auto p = it->path();
      if (lower(p.extension()) != L".lnk")
        continue;
      auto n = p.stem().wstring(), k = lower(n);
      if (k.find(L"uninstall") != wstring::npos || k.find(L"卸载") != wstring::npos)
        continue;
      // User shortcuts override common shortcuts only in the same relative folder.
      auto relative = lower(p.lexically_relative(root).native());
      auto &entry = unique[relative];
      entry = {n, p.wstring(), k};
      if (it.depth() > 0)
        entry.programFolder = p.parent_path().lexically_relative(root).native();
    }
  }
  for (auto &[k, v] : unique)
    apps.push_back(v);
  // Prefer installed desktop applications for the initial ten slots.
  int slot = 0;
  for (auto n : {L"google chrome", L"file explorer", L"visual studio 2026", L"android studio",
                 L"typora", L"lx music", L"wps office", L"pixpin", L"7-zip file manager",
                 L"microsoft edge", L"thunderbird"}) {
    auto pos =
        find_if(apps.begin() + slot, apps.end(), [&](auto &a) { return a.key.starts_with(n); });
    if (pos != apps.end()) {
      rotate(apps.begin() + slot, pos, pos + 1);
      ++slot;
    }
  }
}
#include "pins.h"
void hide();
#include "appearance.h"
int pins::limit() { return appearance::current.homeRows; }
int contentBottom() { return 8 + homeRowHeight * pins::limit(); }
int menuHeight() { return contentBottom() + 76; }
int rightSlots() {
  int top = appearance::current.avatar ? 52 : 10;
  return min(11, (contentBottom() - top) / 25);
}
#include "integration.h"
#include "search.h"
#include "library.h"
#include "catalog.h"
wstring category(const Item &a);
extern int pressed, drop;
extern bool dragging;
enum {
  Place,
  Tools,
  Launch,
  Programs,
  Power,
  PowerMenu,
  Clear,
  More,
  Next,
  Prev,
  PanelMore,
  PanelClose,
  ProgramFolder
};
void label(HDC, RECT, const wstring &, COLORREF, HFONT, bool center = false);
void fill(HDC, RECT, COLORREF);
#include "places.h"
void layout();
void repaint();
HICON icon(const Item &, bool);
void run(const wstring &, const wchar_t *args = nullptr);
namespace places {
void pinDoc(wstring, wstring);
void stopHover();
} // namespace places
#include "documents.h"
#include "doc_panel.h"
#include "portrait.h"
#include "program_tree.h"
namespace programs {
constexpr int top = 9;
int count = 17, height = 22;
int first = 0, wheel = 0, grip = -1;
bool visible() { return all && !places::expanded && query.empty(); }
int limit() { return max(0, int(entries.size()) - count); }
RECT track() { return box(244, top, 14, count * height); }
RECT thumb() {
  auto bar = track();
  int span = bar.bottom - bar.top;
  int length = max(px(24), MulDiv(span, count, max(count, int(entries.size()))));
  int y = bar.top + MulDiv(first, span - length, max(1, limit()));
  return {px(249), y, px(252), y + length};
}
void reset() {
  entries.clear();
  expanded.clear();
  first = wheel = 0;
  if (grip >= 0) {
    grip = -1;
    if (GetCapture() == win)
      ReleaseCapture();
  }
}
} // namespace programs
void layout() {
  rows.clear();
  auto row = [](int x, int y, int w, int h, Item item, int act = Launch) {
    rows.push_back({box(x, y, w, h), item, act});
  };
  if (query.empty()) {
    bool compact = programs::visible();
    if (compact) {
      programs::height = appearance::current.largePrograms ? 34 : 22;
      programs::count = (contentBottom() - 14) / programs::height;
      programs::first = min(programs::first, programs::limit());
      for (int i = 0; i < programs::count && programs::first + i < int(programs::entries.size());
           ++i) {
        auto &entry = programs::entries[programs::first + i];
        row(8, programs::top + i * programs::height, 236, programs::height, entry.item,
            entry.item.type == 2 ? ProgramFolder : Launch);
      }
    } else {
      int start = all ? page * pins::limit() : 0;
      const auto &list = all ? places::listing() : pins::entries;
      for (int i = 0; i < pins::limit() && start + i < int(list.size()); ++i)
        row(6, 7 + i * homeRowHeight, 248, homeRowHeight, list[start + i]);
    }
    if (panel::active())
      panel::appendRows();
    else {
      auto visible = places::visible();
      int count = min(int(visible.size()), rightSlots());
      int y = appearance::current.avatar ? 52 : 10;
      auto gapAfter = [&](int n) {
        return places::current.items[visible[n]].path == downloads ||
               (n + 1 < count &&
                places::current.items[visible[n + 1]].path == L"shell:ControlPanelFolder");
      };
      int space = contentBottom() - y;
      for (int n = 0; n < count; ++n)
        if (gapAfter(n))
          space -= 3;
      int height = min(36, space / max(1, count));
      for (int n = 0; n < count; ++n) {
        auto &e = places::current.items[visible[n]];
        if (n == count - 1 && int(visible.size()) > count)
          row(264, y, 142, height, {L"其他位置", L"", L"more", places::Menu}, Place);
        else {
          auto key = e.kind == places::RecentList   ? L"recent"
                     : e.kind == places::PinnedList ? L"pins"
                     : e.kind == places::Settings   ? L"settings"
                                                    : L"";
          row(264, y, 142, height, {e.name, e.path, key, e.mode}, Place);
        }
        y += height;
        if (gapAfter(n))
          y += 3;
      }
    }
    if (compact)
      row(8, contentBottom(), 248, 25, {L"返回"}, Programs);
    else
      row(6, contentBottom() + 1, all ? 90 : 248, 26, {all ? L"返回" : L"所有程序"}, Programs);
    if (places::expanded) {
      if (page)
        row(175, contentBottom() + 1, 36, 26, {L"‹"}, Prev);
      if ((page + 1) * pins::limit() < int(places::listing().size()))
        row(215, contentBottom() + 1, 36, 26, {L"›"}, Next);
    }
  } else {
    int y = 8;
    auto k = search::compact(query);
    auto programs = search::top(apps, k, 3);
    auto options =
        appearance::current.settings ? search::top(settings, k, 2) : vector<search::Match>{};
    auto group = [&](const vector<search::Match> &matches, const wstring &name) {
      int height = appearance::current.largeSearch ? 34 : 24;
      if (matches.empty() || y + 20 + height > contentBottom())
        return;
      row(13, y, 380, 19, {name}, -1);
      y += 20;
      for (auto match : matches) {
        if (y + height > contentBottom())
          break;
        row(22, y, 374, height, *match.item);
        y += height + 1;
      }
    };
    bool settingsFirst =
        !options.empty() && (programs.empty() || options.front().value >= programs.front().value);
    if (settingsFirst)
      group(options, L"设置");
    group(programs, L"程序");
    if (!settingsFirst)
      group(options, L"设置");
    vector<pair<wstring, vector<const Item *>>> buckets;
    for (auto match : search::top(docs, k, 4, true)) {
      auto kind = category(*match.item);
      auto it = find_if(buckets.begin(), buckets.end(), [&](auto &g) { return g.first == kind; });
      if (it == buckets.end())
        buckets.push_back({kind, {match.item}});
      else
        it->second.push_back(match.item);
    }
    for (auto &[kind, items] : buckets) {
      if (y + 17 + 36 > contentBottom())
        break;
      row(13, y, 380, 17, {kind}, -1);
      y += 17;
      for (auto a : items) {
        if (y + 36 > contentBottom())
          break;
        row(22, y, 374, 36, *a);
        y += 36;
      }
    }
    row(10, contentBottom() + 1, 244, 22, {online ? L"查看更多结果" : L"浏览所有程序"}, More);
  }
  row(262, menuHeight() - 36, 57, 24, {L"关机"}, Power);
  row(319, menuHeight() - 36, 21, 24, {L"电源选项"}, PowerMenu);
  // Keep Up from the initial selection on More, away from the power actions.
  row(264, contentBottom() + 1, 66, 25, {L"更多"}, Tools);
  if (!query.empty())
    row(12, menuHeight() - 37, 24, 26, {L"×"}, Clear);
  if (sel >= int(rows.size()))
    sel = 0;
  while (rows[sel].action < 0)
    ++sel;
}
void repaint() { InvalidateRect(win, nullptr, FALSE); }
void refresh() {
  panel::reset();
  places::syncView();
  if (programs::visible())
    programs::rebuild();
  hover = -1;
  sel = 0;
  layout();
  repaint();
}
void change() {
  wchar_t buf[260]{};
  GetWindowTextW(edit, buf, 260);
  query = buf;
  keyboardSelection = !query.empty();
  programs::reset();
  places::resetView();
  KillTimer(win, 1);
  KillTimer(win, 2);
  ++serial;
  docs.clear();
  all = false;
  page = 0;
  ev = FindWindowW(EVERYTHING_IPC_WNDCLASSW, nullptr);
  online = appearance::current.files && ev != nullptr;
  waiting = online && !query.empty();
  if (waiting)
    SetTimer(win, 1, 45, nullptr);
  refresh();
}
// Everything 1.4 IPC. Replies arrive on the window queue; discard superseded
// queries.
Clock::time_point sentAt;
void ask() {
  KillTimer(win, 1);
  if (!waiting)
    return;
  sentAt = Clock::now();
  // Keep the compact preview focused on personal files. Full query stays available in Everything.
  wstring request =
      LR"(file: !"\$Recycle.Bin\" !"\Windows\" !"\AppData\" !"\Program Files\" !"\Program Files (x86)\" !"\ProgramData\" !"\node_modules\" !"\.git\" )";
  if (lower(query).starts_with(L"folder:"))
    request.erase(0, 6);
  else if (query.find(L'.') == wstring::npos)
    request += L"ext:doc;docx;pdf;xls;xlsx;ppt;pptx;txt;md;png;jpg;jpeg;webp;gif;bmp;svg;mp4;mkv;"
               L"avi;mov;webm;mp3;flac;wav;m4a;zip;7z;rar;csv;rtf ";
  request += L"<" + query + L">";
  vector<BYTE> mem(offsetof(EVERYTHING_IPC_QUERYW, search_string) + (request.size() + 1) * 2);
  auto q = reinterpret_cast<EVERYTHING_IPC_QUERYW *>(mem.data());
  q->reply_hwnd = HandleToULong(win);
  q->reply_copydata_message = serial;
  q->max_results = 32;
  memcpy(q->search_string, request.c_str(), (request.size() + 1) * 2);
  COPYDATASTRUCT cd{EVERYTHING_IPC_COPYDATAQUERYW, DWORD(mem.size()), mem.data()};
  DWORD_PTR result = 0;
  SetTimer(win, 2, 1500, nullptr);
  if (!SendMessageTimeoutW(ev, WM_COPYDATA, WPARAM(win), LPARAM(&cd), SMTO_ABORTIFHUNG | SMTO_BLOCK,
                           75, &result) ||
      !result) {
    KillTimer(win, 2);
    waiting = online = false;
    layout();
    repaint();
  }
}
bool receive(COPYDATASTRUCT *cd) {
  if (!waiting || !cd || cd->dwData != serial || !cd->lpData ||
      cd->cbData < offsetof(EVERYTHING_IPC_LISTW, items))
    return false;
  auto list = static_cast<EVERYTHING_IPC_LISTW *>(cd->lpData);
  if (list->numitems > 32 ||
      offsetof(EVERYTHING_IPC_LISTW, items) + sizeof(EVERYTHING_IPC_ITEMW) * list->numitems >
          cd->cbData)
    return false;
  auto read = [&](DWORD off) -> wstring {
    if (off >= cd->cbData || off % 2)
      return {};
    auto s = reinterpret_cast<const WCHAR *>(static_cast<BYTE *>(cd->lpData) + off);
    size_t n = (cd->cbData - off) / 2, len = wcsnlen(s, n);
    return len < n ? wstring(s, len) : L"";
  };
  for (DWORD i = 0; i < list->numitems; i++) {
    auto a = list->items[i];
    auto n = read(a.filename_offset);
    fs::path p = read(a.path_offset);
    if (!n.empty() && n.find_first_of(L"\\/:") == wstring::npos && p.is_absolute() &&
        !p.wstring().starts_with(L"\\\\"))
      docs.push_back({n, (p / n).wstring(), L"", (a.flags & EVERYTHING_IPC_FOLDER) ? 2 : 3});
  }
  waiting = false;
  KillTimer(win, 2);
  // A late file reply can insert several rows before the footer.
  int action = rows[sel].action;
  layout();
  if (action != Launch) {
    auto match =
        find_if(rows.begin(), rows.end(), [action](auto &row) { return row.action == action; });
    sel = action == More || match == rows.end() ? (rows[0].action < 0 ? 1 : 0)
                                                : int(match - rows.begin());
  }
  hover = -1;
  repaint();
  return true;
}

HFONT font(int h, const wchar_t *face = L"Microsoft YaHei UI") {
  return CreateFontW(-px(h), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY,
                     0, face);
}
void fill(HDC dc, RECT r, COLORREF c) {
  SetDCBrushColor(dc, c);
  FillRect(dc, &r, (HBRUSH)GetStockObject(DC_BRUSH));
}
void roundBox(HDC dc, RECT r, COLORREF c, COLORREF edge, int radius = 6) {
  auto b = SelectObject(dc, GetStockObject(DC_BRUSH)), p = SelectObject(dc, GetStockObject(DC_PEN));
  SetDCBrushColor(dc, c);
  SetDCPenColor(dc, edge);
  RoundRect(dc, r.left, r.top, r.right, r.bottom, px(radius * 2), px(radius * 2));
  SelectObject(dc, b);
  SelectObject(dc, p);
}
void label(HDC dc, RECT r, const wstring &s, COLORREF c, HFONT f, bool center) {
  auto old = SelectObject(dc, f);
  SetTextColor(dc, c);
  DrawTextW(dc, s.c_str(), -1, &r,
            DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | (center ? DT_CENTER : 0));
  SelectObject(dc, old);
}
#include "results.h"
HICON icon(const Item &a, bool big) {
  if (a.directory)
    return icon({L"", L"folder", L"", 2}, big);
  wstring key = (big ? L"B" : L"S") + (a.type == 3   ? fs::path(a.path).extension().wstring()
                                       : a.type == 2 ? L"<folder>"
                                                     : a.path);
  if (cache.contains(key))
    return cache[key];
  if (cache.size() > 200) {
    for (auto &[k, h] : cache)
      if (h)
        DestroyIcon(h);
    cache.clear();
  }
  if (catalog::packaged(a)) {
    if (auto h = catalog::packageIcon(a, big))
      return cache[key] = h;
  }
  SHFILEINFOW info{};
  // Retrieve the image itself without Explorer's shortcut overlay.
  if (!a.type) {
    auto images =
        HIMAGELIST(SHGetFileInfoW(a.path.c_str(), 0, &info, sizeof(info),
                                  SHGFI_SYSICONINDEX | (big ? SHGFI_LARGEICON : SHGFI_SMALLICON)));
    if (images)
      if (auto h = ImageList_GetIcon(images, info.iIcon, ILD_TRANSPARENT))
        return cache[key] = h;
  }
  SHGetFileInfoW(a.path.c_str(), a.type == 2 ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL,
                 &info, sizeof(info),
                 SHGFI_ICON | (big ? SHGFI_LARGEICON : SHGFI_SMALLICON) |
                     (a.type ? SHGFI_USEFILEATTRIBUTES : 0));
  return cache[key] = info.hIcon;
}
void draw(HDC dc) {
  SetBkMode(dc, TRANSPARENT);
  fill(dc, box(0, 0, panel::width, menuHeight()), appearance::surface());
  bool home = query.empty();
  if (home) {
    bool compact = programs::visible();
    fill(dc, box(11, contentBottom() - (compact ? 2 : 0), 238, 1), RGB(216, 216, 216));
    if (compact && programs::limit()) {
      auto color = programs::grip < 0 ? RGB(141, 141, 142) : RGB(92, 92, 93);
      roundBox(dc, programs::thumb(), color, color, 2);
    }
    if (panel::active())
      panel::draw(dc);

    if (places::expanded && places::inlineList.empty())
      label(dc, box(10, contentBottom() / 2 - 31, 244, 26), L"暂无固定项目", ink, normal, true);
    if (!all && pins::entries.empty()) {
      label(dc, box(10, contentBottom() / 2 - 30, 245, 24), L"还没有固定程序", ink, normal, true);
      label(dc, box(10, contentBottom() / 2 - 3, 245, 22), L"在“所有程序”中右击即可固定",
            RGB(100, 100, 110), captionFont, true);
    }
    if (places::expanded)
      label(dc, box(96, contentBottom() + 1, 76, 26),
            to_wstring(page + 1) + L" / " +
                to_wstring(
                    max(size_t(1), (places::listing().size() + pins::limit() - 1) / pins::limit())),
            RGB(100, 100, 104), captionFont, true);
  } else {
    fill(dc, box(6, 7, 400, contentBottom() - 7), paper);
    if (rows.front().action == More)
      label(dc, box(12, contentBottom() / 2 - 34, 388, 34),
            waiting ? L"正在搜索…" : L"没有匹配的结果", RGB(102, 102, 110), normal, true);
  }
  fill(dc, box(0, menuHeight() - 48, panel::width, 1), RGB(217, 217, 217));
  fill(dc, box(0, menuHeight() - 47, panel::width, 47), appearance::footer(appearance::surface()));
  roundBox(dc, box(12, menuHeight() - 36, 237, 24), paper, RGB(172, 172, 176), 5);
  if (home)
    label(dc, box(12, menuHeight() - 36, 24, 24), L"\uE721", RGB(105, 105, 105), symbolFont, true);
  int highlight = hover;
  if (hover < 0 && (keyboardSelection || panel::active()))
    highlight = sel;
  for (int i = 0; i < int(rows.size()); ++i) {
    auto &a = rows[i];
    auto r = a.r;
    if (a.action < 0) {
      label(dc, r, a.item.name, home ? ink : blue, home ? menuFont : captionFont);
      continue;
    }
    bool hotRow = highlight == i;
    if (panel::active() && panel::view.anchor == i && !panel::view.global)
      roundBox(dc, r, RGB(236, 241, 249), RGB(210, 221, 236), 4);
    if (hotRow && a.action != Clear) {
      if (pressed == i && !dragging)
        roundBox(dc, r, RGB(225, 229, 235), RGB(211, 215, 221), 4);
      else if (home && hover == i)
        roundBox(dc, r, RGB(249, 249, 249), RGB(231, 231, 231), 4);
      else
        roundBox(dc, r, RGB(222, 236, 252), RGB(207, 226, 249), 4);
    }
    if (panel::isDoc(i)) {
      panel::drawDoc(dc, i, hotRow);
      continue;
    }
    if (a.action == PanelClose || a.action == PanelMore) {
      label(dc, r, a.item.name, hotRow ? blue : RGB(95, 95, 95),
            a.action == PanelClose ? arrowFont : captionFont, true);
      continue;
    }
    int middle = (r.top + r.bottom) / 2;
    if (a.action == Clear) {
      label(dc, r, L"\uE711", blue, glyph, true);
      continue;
    }
    if (a.action == Place) {
      places::drawRow(dc, a);
      continue;
    }
    if (a.action == Tools) {
      label(dc, {r.left + px(2), r.top, r.left + px(23), r.bottom}, L"\uE712", ink, symbolFont,
            true);
      r.left += px(29);
      label(dc, r, a.item.name, ink, menuFont);
      continue;
    }
    if (a.action == Power) {
      label(dc, box(264, menuHeight() - 36, 22, 24), L"\uE7E8", ink, symbolFont, true);
      label(dc, box(288, menuHeight() - 36, 30, 24), L"关机", ink, menuFont);
      continue;
    }
    if (a.action == PowerMenu) {
      label(dc, r, L"\uE76C", ink, arrowFont, true);
      continue;
    }
    if (a.action == Next || a.action == Prev) {
      label(dc, r, a.item.name, ink, normal, true);
      continue;
    }
    if (a.action == Programs) {
      label(dc, {px(10), r.top, px(26), r.bottom}, all ? L"\uE76B" : L"\uE76C", ink, arrowFont,
            true);
      r.left = px(46);
      label(dc, r, a.item.name, ink, menuFont);
      continue;
    }
    bool compactApp = programs::visible() && (a.action == Launch || a.action == ProgramFolder);
    if (compactApp) {
      auto &entry = programs::entries[programs::first + i];
      r.left += px(16 * min(entry.depth, 7));
      if (a.action == ProgramFolder && (hotRow || programs::expanded.contains(a.item.path))) {
        bool open = programs::expanded.contains(a.item.path);
        label(dc, {r.right - px(24), r.top, r.right, r.bottom}, open ? L"\uE70D" : L"\uE76C",
              RGB(95, 99, 108), glyph, true);
        r.right -= px(24);
      }
    }
    bool large = compactApp ? appearance::current.largePrograms
                            : a.action == Launch && (home || appearance::current.largeSearch);
    int size = px(large ? 32 : 16);
    int x = r.left + px(compactApp ? 2 : 4);
    if (a.action == More || a.item.type == 1) {
      const wchar_t *g = a.action == More                ? L"\uE721"
                         : a.item.path == L"control.exe" ? L"\uE9E9"
                                                         : L"\uE713";
      label(dc, {x, r.top, x + size, r.bottom}, g, RGB(48, 106, 161), large ? symbolFont : glyph,
            true);
    } else if (auto h = icon(a.item, large))
      DrawIconEx(dc, x, middle - size / 2, h, size, size, 0, nullptr, DI_NORMAL);
    r.left = x + size + px(large || compactApp ? 4 : 6);
    if (places::showsPin(a)) {
      label(dc, {r.right - px(23), r.top, r.right, r.bottom}, L"\uE718", blue, glyph, true);
      r.right = places::arrowRight(a);
    }
    if (places::showArrow(i)) {
      label(dc, {r.right - px(24), r.top, r.right, r.bottom}, L"\uE76C", ink, arrowFont, true);
      r.right -= px(24);
    }
    if (dragging && drop == i && i != pressed) {
      int y = i < pressed ? r.top : r.bottom - px(2);
      fill(dc, {a.r.left, y, a.r.right, y + px(2)}, blue);
    }
    r.right -= px(4);
    if (!home && a.action == Launch)
      resultLabel(dc, r, a.item);
    else
      label(dc, r, a.item.name, ink, home ? menuFont : normal);
  }
}
void scale(int next);
bool positioning = false;
void position() {
  if (positioning)
    return;
  positioning = true;
  if (panel::active())
    panel::close();
  POINT cursor{};
  if (!appearance::current.primary)
    GetCursorPos(&cursor);
  HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
  MONITORINFO info{sizeof(info)};
  GetMonitorInfoW(monitor, &info);
  UINT dx = GetDpiForWindow(win), dy = dx;
  if (FAILED(GetDpiForMonitor(monitor, MDT_EFFECTIVE_DPI, &dx, &dy)))
    dx = GetDpiForWindow(win);
  auto anchor = integration::anchor(monitor, info);
  int next = fitDpi(anchor.area, dx);
  static int lastHeight = 0;
  if (next != dpi || lastHeight != menuHeight()) {
    scale(next);
    lastHeight = menuHeight();
  }
  RECT r = placement(anchor.area, dx, anchor.detected, anchor.startX);
  SetWindowPos(win, HWND_TOPMOST, r.left, r.top, r.right - r.left, r.bottom - r.top,
               SWP_NOACTIVATE);
  positioning = false;
}
void scale(int next) {
  if (dpi != next) {
    for (auto &[key, ico] : cache)
      if (ico)
        DestroyIcon(ico);
    cache.clear();
  }
  dpi = next;
  for (auto f : {normal, captionFont, glyph, symbolFont, arrowFont, menuFont})
    if (f)
      DeleteObject(f);
  NONCLIENTMETRICSW metrics{sizeof(metrics)};
  menuFont = SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi)
                 ? CreateFontIndirectW(&metrics.lfMenuFont)
                 : nullptr;
  if (!menuFont)
    menuFont = font(12);
  normal = font(13);
  symbolFont = font(16, L"Segoe Fluent Icons");
  arrowFont = font(10, L"Segoe Fluent Icons");
  captionFont = font(12);
  glyph = font(13, L"Segoe Fluent Icons");
  SendMessageW(edit, WM_SETFONT, WPARAM(menuFont), TRUE);
  HDC dc = GetDC(edit);
  auto old = SelectObject(dc, menuFont);
  TEXTMETRICW tm{};
  GetTextMetricsW(dc, &tm);
  SelectObject(dc, old);
  ReleaseDC(edit, dc);
  MoveWindow(edit, px(44), px(menuHeight() - 24) - tm.tmHeight / 2, px(199), tm.tmHeight + 1, TRUE);
  layout();
}
void openMenu(bool fromShellInput = false) {
  auto previous = GetForegroundWindow();
  position();
  // WM_SETTEXT sends EN_CHANGE synchronously. Avoid rebuilding the layout twice.
  if (GetWindowTextLengthW(edit))
    SetWindowTextW(edit, L"");
  else
    change();
  ShowWindow(win, SW_SHOW);
  SetForegroundWindow(win);
  // A hook notification does not itself deliver input to our window.
  // Retry only for an explicit shell activation with unchanged foreground.
  if (fromShellInput && previous && previous != win && GetForegroundWindow() == previous &&
      !IsHungAppWindow(previous)) {
    DWORD source = GetCurrentThreadId(), target = GetWindowThreadProcessId(previous, nullptr);
    if (target && source != target && AttachThreadInput(source, target, TRUE)) {
      SetForegroundWindow(win);
      AttachThreadInput(source, target, FALSE);
    }
  }
  SetFocus(edit);
  integration::reveal();
  documents::requestArrows();
  UpdateWindow(win);
}
void hide() {
  integration::releaseBar();
  ShowWindow(win, SW_HIDE);
}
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
#include "place_editor.h"
int hit(LPARAM l);
#include "flyouts.h"
#include "shortcuts.h"
#include "preferences.h"
namespace power {
enum Action { Cancel, Shutdown, Switch, SignOut, Lock, Restart, SleepPC };
void menu(places::Popup &popup) {
  auto add = [&](int id, LPCWSTR text, LPCWSTR symbol) {
    AppendMenuW(popup.top, MF_STRING, id, text);
    int side = px(16);
    auto dc = CreateCompatibleDC(nullptr);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), side, -side, 1, 32, BI_RGB};
    void *bits{};
    auto bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (bitmap) {
      auto old = SelectObject(dc, bitmap);
      RECT r{0, 0, side, side};
      fill(dc, r, paper);
      SetBkMode(dc, TRANSPARENT);
      label(dc, r, symbol, RGB(0, 0, 0), glyph, true);
      GdiFlush();
      for (int i = 0; i < side * side; ++i) {
        auto &pixel = static_cast<DWORD *>(bits)[i];
        pixel = (255u - GetGValue(pixel)) << 24;
      }
      SelectObject(dc, old);
      MENUITEMINFOW item{sizeof(item)};
      item.fMask = MIIM_BITMAP;
      item.hbmpItem = bitmap;
      SetMenuItemInfoW(popup.top, id, FALSE, &item);
      popup.images.push_back(bitmap);
    }
    DeleteDC(dc);
  };
  add(Switch, L"切换用户(&W)", L"\uE77B");
  add(SignOut, L"退出登录(&I)", L"\uE8D7");
  AppendMenuW(popup.top, MF_SEPARATOR, 0, nullptr);
  add(Lock, L"锁定(&O)", L"\uE72E");
  add(Restart, L"重启(&R)", L"\uE777");
  AppendMenuW(popup.top, MF_SEPARATOR, 0, nullptr);
  add(SleepPC, L"睡眠(&S)", L"\uE708");
}
void show(bool dropdown) {
  if (bench || modal)
    return;
  modal = true;
  int id = Shutdown;
  if (dropdown) {
    places::Popup popup;
    menu(popup);
    POINT at{px(340), px(menuHeight() - 12)};
    ClientToScreen(win, &at);
    id = TrackPopupMenu(popup.top, TPM_RETURNCMD | TPM_BOTTOMALIGN | TPM_LEFTALIGN, at.x, at.y, 0,
                        win, nullptr);
  }
  LPCWSTR prompts[] = {L"",
                       L"确定关机？请先保存工作。",
                       L"确定切换用户？当前会话将断开。",
                       L"确定退出登录？请先保存工作。",
                       L"确定锁定此电脑？",
                       L"确定重新启动计算机？请先保存工作。",
                       L"确定让电脑进入睡眠状态？"};
  if (id >= Shutdown && id <= SleepPC &&
      MessageBoxW(win, prompts[id], L"CoShell", MB_OKCANCEL | MB_ICONWARNING | MB_DEFBUTTON2) ==
          IDOK) {
    hide();
    bool ok = true;
    switch (id) {
    case Shutdown:
    case Restart: {
      wchar_t sys[MAX_PATH]{};
      if (GetSystemDirectoryW(sys, MAX_PATH))
        run(wstring(sys) + L"\\shutdown.exe", id == Shutdown ? L"/s /t 0" : L"/r /t 0");
      break;
    }
    case Switch:
      ok = WTSDisconnectSession(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, FALSE);
      break;
    case SignOut:
      ok = ExitWindowsEx(EWX_LOGOFF, 0);
      break;
    case Lock:
      ok = LockWorkStation();
      break;
    case SleepPC:
      ok = SetSuspendState(FALSE, FALSE, FALSE);
      break;
    }
    if (!ok)
      MessageBoxW(nullptr, L"系统未能完成此操作。", L"CoShell", MB_ICONWARNING);
  }
  modal = false;
  if (GetForegroundWindow() != win)
    hide();
  else
    SetFocus(edit);
}
} // namespace power
namespace programs {
void toggle(int index);
}
void activate(int i) {
  if (i < 0 || i >= int(rows.size()) || bench)
    return;
  auto row = rows[i];
  switch (row.action) {
  case ProgramFolder:
    programs::toggle(programs::first + i);
    break;
  case PanelClose:
    panel::close();
    break;
  case PanelMore:
    if (panel::view.global)
      run(folder(FOLDERID_Recent));
    else
      places::pickDoc(panel::view.app.path);
    break;
  case Clear:
    SetWindowTextW(edit, L"");
    break;
  case Programs:
    programs::reset();
    places::resetView();
    all = !all;
    keyboardSelection = false;
    page = 0;
    refresh();
    break;
  case Next:
    ++page;
    refresh();
    break;
  case Prev:
    --page;
    refresh();
    break;
  case Place:
    places::go(i);
    break;
  case Tools: {
    modal = true;
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, 1, L"添加程序…");
    AppendMenuW(menu, MF_STRING, 2, L"CoShell 设置…");
    AppendMenuW(menu, MF_STRING, 3, L"外观…");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, 4, L"退出 CoShell");
    POINT at{row.r.left, row.r.top};
    ClientToScreen(win, &at);
    int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_BOTTOMALIGN | TPM_LEFTALIGN, at.x, at.y, 0,
                            win, nullptr);
    DestroyMenu(menu);
    modal = false;
    if (id == 1)
      shortcuts::browse();
    else if (id == 2)
      preferences::show();
    else if (id == 3)
      appearance::show();
    else if (id == 4)
      PostMessageW(win, WM_CLOSE, 0, 0);
    else if (GetForegroundWindow() != win)
      hide();
    break;
  }
  case Power:
  case PowerMenu:
    power::show(row.action == PowerMenu);
    break;
  case More:
    if (online) {
      wchar_t path[MAX_PATH]{};
      DWORD n = MAX_PATH, pid = 0;
      GetWindowThreadProcessId(ev, &pid);
      HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
      if (h) {
        if (QueryFullProcessImageNameW(h, 0, path, &n) &&
            lower(fs::path(path).filename().wstring()) == L"everything.exe") {
          auto q = query;
          replace(q.begin(), q.end(), L'"', L' ');
          run(path, (L"-search \"" + q + L"\"").c_str());
          CloseHandle(h);
          break;
        }
        CloseHandle(h);
      }
    }
    SetWindowTextW(edit, L"");
    all = true;
    refresh();
    break;
  case Launch:
    launchItem(row.item);
    break;
  }
}
int hit(LPARAM l) {
  POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
  for (int i = 0; i < int(rows.size()); ++i)
    if (rows[i].action >= 0 && PtInRect(&rows[i].r, p))
      return i;
  return -1;
}
#include "menu_actions.h"
namespace programs {
void scrollTo(int pos, int selected = -1) {
  int next = clamp(pos, 0, limit());
  if (next == first && selected < 0)
    return;
  if (selected < 0)
    keyboardSelection = false;
  places::watch(-1, 0);
  if (panel::active())
    panel::close();
  first = next;
  hover = -1;
  layout();
  if (selected >= 0) {
    sel = selected - first;
    keyboardSelection = true;
  }
  repaint();
}
void toggle(int index) {
  if (!visible() || index < 0 || index >= int(entries.size()) || entries[index].item.type != 2)
    return;
  auto path = entries[index].item.path;
  bool opening = expanded.insert(path).second;
  if (!opening)
    expanded.erase(path);
  places::stopHover();
  if (panel::active())
    panel::close();
  rebuild();
  int pos = first;
  if (opening) {
    // Reveal the newly expanded children without scrolling their parent away.
    int last = index;
    while (last + 1 < int(entries.size()) && last + 1 < index + count &&
           entries[last + 1].depth > entries[index].depth)
      ++last;
    pos = max(first, last - count + 1);
  }
  scrollTo(pos, index);
}
bool key(WPARAM k) {
  if (!visible() || entries.empty() || grip >= 0 || panel::isDoc(sel))
    return false;
  if (sel >= count || first + sel >= int(entries.size()))
    return false;
  int current = first + sel, last = int(entries.size()) - 1;
  int target = current;
  if (k == VK_HOME)
    target = 0;
  else if (k == VK_END)
    target = last;
  else if (rows[sel].action != Launch && rows[sel].action != ProgramFolder)
    return false;
  else if (k == VK_LEFT || k == VK_RIGHT) {
    auto &entry = entries[current];
    if (entry.item.type == 2 && expanded.contains(entry.item.path) == (k == VK_LEFT)) {
      toggle(current);
      return true;
    }
    if (k == VK_LEFT && entry.parent >= 0)
      target = entry.parent;
    else if (k == VK_RIGHT && entry.item.type == 2 && current < last)
      target = current + 1;
    else
      return false;
  } else if (k == VK_PRIOR || k == VK_NEXT)
    target = clamp(current + (k == VK_PRIOR ? -count : count), 0, last);
  else if (k == VK_DOWN && current < last)
    ++target;
  else if (k == VK_UP && current > 0)
    --target;
  else
    return false;
  int pos =
      (k == VK_NEXT || k == VK_PRIOR) ? target - sel : clamp(first, target - count + 1, target);
  scrollTo(pos, target);
  return true;
}
bool beginScroll(LPARAM l) {
  POINT p{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
  auto bar = track();
  if (!visible() || !limit() || !PtInRect(&bar, p))
    return false;
  SetFocus(edit);
  auto t = thumb();
  if (p.y < t.top || p.y >= t.bottom)
    scrollTo(first + (p.y < t.top ? -count : count));
  else {
    grip = p.y - t.top;
    SetCapture(win);
    repaint();
  }
  return true;
}
void drag(int y) {
  auto bar = track(), t = thumb();
  int travel = (bar.bottom - bar.top) - (t.bottom - t.top);
  if (travel > 0)
    scrollTo(MulDiv(y - grip - bar.top, limit(), travel));
}
void roll(int delta) {
  UINT lines = 3;
  SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
  wheel += delta * int(min(lines, UINT(count)));
  scrollTo(first - wheel / WHEEL_DELTA);
  wheel %= WHEEL_DELTA;
}
} // namespace programs
LRESULT CALLBACK editProc(HWND h, UINT msg, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
  // The EDIT control receives Shift+F10 as a system key on some layouts.
  if ((msg == WM_CONTEXTMENU && l == -1) ||
      ((msg == WM_SYSKEYDOWN || msg == WM_KEYDOWN) &&
       (w == VK_APPS || (w == VK_F10 && GetKeyState(VK_SHIFT) < 0)))) {
    if (!dragging && pressed < 0 && sel >= 0 && sel < int(rows.size())) {
      POINT p{rows[sel].r.left + px(40), rows[sel].r.bottom};
      ClientToScreen(win, &p);
      contextMenu(sel, p);
    }
    return 0;
  }
  if (msg == WM_KEYDOWN) {
    if (dragging || pressed >= 0) {
      cancelDrag();
      return 0;
    }
    if (bench && (w == VK_UP || w == VK_DOWN) && GetKeyState(VK_CONTROL) < 0)
      return 0;
    if (w == VK_OEM_COMMA && GetKeyState(VK_CONTROL) < 0) {
      appearance::show();
      return 0;
    }
    if (panel::key(w))
      return 0;
    if (programs::visible() && !panel::active() && !keyboardSelection &&
        (w == VK_DOWN || w == VK_UP || w == VK_TAB || w == VK_RETURN || w == VK_RIGHT)) {
      keyboardSelection = true;
      hover = -1;
      sel = w == VK_UP
                ? max(0, min(programs::count, int(programs::entries.size()) - programs::first) - 1)
                : 0;
      repaint();
      return 0;
    }
    if (programs::key(w))
      return 0;
    if (!keyboardSelection && !all && !panel::active() &&
        (w == VK_RETURN || w == VK_RIGHT || w == VK_F2 ||
         ((w == VK_UP || w == VK_DOWN) && GetKeyState(VK_CONTROL) < 0))) {
      hover = -1;
      keyboardSelection = true;
      repaint();
      return 0;
    }
    if (w == VK_RIGHT && query.empty() &&
        (rows[sel].action == Power || rows[sel].action == PowerMenu)) {
      power::show(true);
      return 0;
    }
    if (w == VK_RIGHT && places::hasMenu(sel)) {
      places::go(sel);
      return 0;
    }
    if (w == VK_F2 && rows[sel].action == Launch && rows[sel].item.type == 0) {
      shortcuts::rename(rows[sel].item);
      return 0;
    }
    if ((w == VK_UP || w == VK_DOWN) && GetKeyState(VK_CONTROL) < 0 && homeSlot(sel)) {
      int to = sel + (w == VK_UP ? -1 : 1);
      if (homeSlot(to))
        applyPins(pins::moveItem(sel, to), to);
      return 0;
    }
    if (w == VK_ESCAPE) {
      if (all) {
        programs::reset();
        places::resetView();
        all = keyboardSelection = false;
        page = 0;
        refresh();
        return 0;
      }
      hide();
      return 0;
    }
    if (w == VK_RETURN) {
      if (!(waiting && rows[sel].action == More))
        activate(sel);
      return 0;
    }
    if (w == VK_UP || w == VK_DOWN || w == VK_TAB) {
      int step = w == VK_UP || (w == VK_TAB && GetKeyState(VK_SHIFT) < 0) ? -1 : 1;
      int n = int(rows.size());
      if (!query.empty() && w != VK_TAB) {
        // Keep search arrows within results and "More", away from power controls.
        auto end = find_if(rows.begin(), rows.end(), [](auto &row) { return row.action == More; });
        n = int(end - rows.begin()) + 1;
        if (sel >= n)
          sel = step > 0 ? n - 1 : 0;
      }
      if (!keyboardSelection && !all && !panel::active())
        sel = step > 0 ? n - 1 : 0;
      keyboardSelection = true;
      do {
        sel = (sel + step + n) % n;
      } while (rows[sel].action < 0 || rows[sel].action == Clear);
      hover = -1;
      repaint();
      return 0;
    }
  }
  if (msg == WM_CHAR && (w == 13 || w == 27 || w == 9 || (panel::active() && w == 16)))
    return 0;
  return DefSubclassProc(h, msg, w, l);
}

NOTIFYICONDATAW tray{};
UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
bool addTray() {
  if (!tray.hIcon) {
    DWORD pixels[32 * 32]{};
    BYTE mask[128]{};
    for (int y = 0; y < 32; y++)
      for (int x = 0; x < 32; x++) {
        int dx = max(0, abs(x - 16) - 8), dy = max(0, abs(y - 16) - 8);
        if (dx * dx + dy * dy < 50) {
          bool line = x >= 8 && x <= (y > 19 ? 18 : 24) &&
                      ((y >= 8 && y <= 10) || (y >= 15 && y <= 17) || (y >= 22 && y <= 24));
          pixels[y * 32 + x] = line ? 0xffffffff : 0xff2469c7;
        }
      }
    tray.cbSize = sizeof(tray);
    tray.hWnd = win;
    tray.uID = 1;
    tray.uFlags = NIF_ICON | NIF_TIP | NIF_MESSAGE;
    tray.uCallbackMessage = WM_APP + 6;
    tray.hIcon = CreateIcon(GetModuleHandleW(nullptr), 32, 32, 1, 32, mask, (BYTE *)pixels);
    wcscpy_s(tray.szTip, hot ? L"CoShell  ·  Ctrl + Alt + 空格" : L"CoShell");
  }
  return Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
}
// Keep a single top-down DIB while the menu is open. Release it on hide so
// the resident process does not hold high-DPI pixel buffers between sessions.
struct PaintSurface {
  HDC dc{};
  HBITMAP bitmap{};
  HGDIOBJ old{};
  DWORD *bits{};
  int width{}, height{};
  void release() {
    if (old)
      SelectObject(dc, old);
    if (bitmap)
      DeleteObject(bitmap);
    if (dc)
      DeleteDC(dc);
    *this = {};
  }
  bool prepare(HDC target, int w, int h) {
    if (dc && width == w && height == h)
      return true;
    release();
    dc = CreateCompatibleDC(target);
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
    void *data{};
    bitmap = CreateDIBSection(target, &info, DIB_RGB_COLORS, &data, nullptr, 0);
    if (!dc || !bitmap || !(old = SelectObject(dc, bitmap))) {
      release();
      return false;
    }
    bits = static_cast<DWORD *>(data);
    width = w;
    height = h;
    return true;
  }
} surface;
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == taskbarCreated && tray.hIcon) {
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
        draw(surface.dc);
        if (appearance::active) {
          GdiFlush();
          appearance::composite(surface.bits, width, height, query.empty());
        }
        BitBlt(out, 0, 0, width, height, surface.dc, 0, 0, SRCCOPY);
      } else
        draw(out);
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
    if (!bench && !modal && LOWORD(w) == WA_INACTIVE)
      hide();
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
      places::stopHover();
      surface.release();
      portrait::hide();
      integration::releaseBar();
    }
    break;
  case WM_DESTROY:
    surface.release();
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
#include "bench.h"
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR cmd, int) {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  integration::trial = wstring(cmd) == L"--test-input";
  smoke = wstring(cmd) == L"--smoke";
  bench = wstring(cmd) == L"--bench";
  auto cls = bench ? L"CoShell.Benchmark"
                   : (wstring(cmd) == L"--smoke" ? L"CoShell.Smoke" : L"CoShell.Launcher");
  if (HWND prev = FindWindowW(cls, nullptr)) {
    if (!bench) {
      DWORD pid = 0;
      GetWindowThreadProcessId(prev, &pid);
      AllowSetForegroundWindow(pid);
      PostMessageW(prev,
                   wstring(cmd) == L"--exit"
                       ? WM_CLOSE
                       : (wstring(cmd) == L"--settings" ? WM_APP + 7 : WM_APP + 5),
                   0, 0);
    }
    return 0;
  }
  if (wstring(cmd) == L"--exit")
    return 0;
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  catalog::start();
  if (wstring(cmd) == L"--test-calculator") {
    catalog::merge();
    auto hit = search::top(apps, L"jsq", 4);
    auto it = find_if(hit.begin(), hit.end(), [](auto &match) {
      return match.item->path ==
             wstring(catalog::prefix) + L"Microsoft.WindowsCalculator_8wekyb3d8bbwe!App";
    });
    bool launched = it != hit.end() && SUCCEEDED(catalog::launch(*it->item));
    CoUninitialize();
    return launched ? 0 : 5;
  }
  INITCOMMONCONTROLSEX init{sizeof(init), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
  InitCommonControlsEx(&init);
  WNDCLASSW wc{};
  wc.lpfnWndProc = proc;
  wc.hInstance = inst;
  wc.lpszClassName = cls;
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  RegisterClassW(&wc);
  win =
      CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_TOPMOST, cls, L"CoShell", WS_POPUP | WS_CLIPCHILDREN,
                      0, 0, W, menuHeight(), nullptr, nullptr, inst, nullptr);
  if (!win)
    return 1;
  DWORD corner = 2;
  DwmSetWindowAttribute(win, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));
  edit = CreateWindowExW(WS_EX_LAYERED, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 0, 0,
                         1, 1, win, HMENU(1), inst, nullptr);
  if (!edit)
    return 2;
  // Isolate native EDIT painting from the transparent DWM surface.
  SetLayeredWindowAttributes(edit, 0, 255, LWA_ALPHA);
  SendMessageW(edit, EM_SETLIMITTEXT, 250, 0);
  SendMessageW(edit, EM_SETCUEBANNER, TRUE, LPARAM(L"搜索程序和文件"));
  SetWindowSubclass(edit, editProc, 1, 0);
  if (!bench && !smoke)
    DragAcceptFiles(win, TRUE);
  auto t = Clock::now();
  indexApps();

  catalog::moreSettings();
  auto local = folder(FOLDERID_LocalAppData);
  if (!local.empty())
    pins::file = fs::path(local) / L"CoShell" / L"pins.txt";
  if (!local.empty())
    library::file = pins::file.parent_path() / L"library.txt";
  places::root = pins::file.parent_path();
  places::load();
  library::read();
  for (auto &a : apps) {
    search::prepare(a);
    library::apply(a);
  }
  for (auto &a : settings)
    search::prepare(a);
  if (!local.empty())
    appearance::path = pins::file.parent_path() / L"appearance.txt";
  if (!bench && !smoke)
    appearance::current = appearance::read(appearance::path);
  if (wstring(cmd) == L"--safe-preview") {
    appearance::current.tint = appearance::Options{}.tint;
    appearance::current.opacity = appearance::Options{}.opacity;
    appearance::current.acrylic = appearance::Options{}.acrylic;
  }
  if (wstring(cmd) == L"--safe" || wstring(cmd) == L"--safe-preview")
    appearance::current.winKey = appearance::current.startButton = false;
  appearance::apply();
  // Preserve pinned package IDs on the initial paint, before a user can edit the list.
  ifstream pinned(pins::file);
  for (string line; getline(pinned, line);)
    if (line.starts_with("shell:AppsFolder")) {
      catalog::merge();
      break;
    }
  pinned.close();
  pins::load();
  stable_sort(apps.begin(), apps.end(), [](const Item &a, const Item &b) { return a.key < b.key; });
  double indexMs = elapsed(t);
  scale(GetDpiForWindow(win));
  hot = RegisterHotKey(win, 1, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_SPACE) != 0;
  bool trayReady = !bench && addTray();
  integration::apply();
  if (integration::trial)
    integration::stats.begin();
  if (!hot && !bench && wstring(cmd) != L"--smoke")
    MessageBoxW(win, L"Ctrl + Alt + 空格已被占用，可再次运行 CoShell.exe 唤起菜单。", L"CoShell",
                MB_ICONINFORMATION);
  if (smoke || wstring(cmd) == L"--settings")
    catalog::merge();
  else if (!bench && catalog::job.valid())
    SetTimer(win, 3, 40, nullptr);
  if (wstring(cmd) == L"--settings")
    PostMessageW(win, WM_APP + 7, 0, 0);
  else if (!integration::trial)
    openMenu();
  int result = 0;
  if (smoke) {
    bench = true;
    pump();
    wchar_t exe[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    ofstream report(fs::path(exe).parent_path() / "smoke.txt");
    bool ok = true;
    auto check = [&](const char *name, bool passed) {
      report << name << " " << passed << endl;
      ok &= passed;
    };
    check("visible", IsWindowVisible(win));
    check("focus", GetFocus() == edit);
    check("hotkey", hot);
    check("tray", trayReady);
    check("no_hooks", !integration::mouse && !integration::keyboard);
    check("pins", pinSmoke());
    SetWindowTextW(edit, L"aa");
    pump();
    SendMessageW(edit, WM_KEYDOWN, VK_ESCAPE, 0);
    check("escape", !IsWindowVisible(win));
    SendMessageW(win, WM_HOTKEY, 1, 0);
    pump();
    check("reopen", IsWindowVisible(win) && query.empty() && GetFocus() == edit);
    bench = false;
    SendMessageW(win, WM_ACTIVATE, WA_INACTIVE, 0);
    check("deactivate", !IsWindowVisible(win));
    SendMessageW(win, WM_APP + 7, 0, 0);
    pump();
    HWND settingsWindow = preferences::dialog;
    check("settings_visible", settingsWindow && IsWindowVisible(settingsWindow) && !modal);
    if (settingsWindow) {
      SendMessageW(win, WM_HOTKEY, integration::winSource, 0);
      pump();
      check("settings_launcher_open",
            IsWindowVisible(win) && GetFocus() == edit && IsWindowVisible(settingsWindow));
      SendMessageW(win, WM_HOTKEY, integration::buttonSource, 0);
      pump();
      check("settings_launcher_close", !IsWindowVisible(win) && IsWindowVisible(settingsWindow));
      ShowWindow(settingsWindow, SW_HIDE);
      SendMessageW(win, WM_APP + 7, 0, 0);
      check("settings_restore",
            settingsWindow == preferences::dialog && IsWindowVisible(settingsWindow));
      SendMessageW(settingsWindow, WM_CLOSE, 0, 0);
      check("settings_close", !preferences::dialog && !IsWindow(settingsWindow));
    }
    result = ok ? 0 : 4;
    DestroyWindow(win);
  } else if (bench) {
    result = benchmark(indexMs);
    DestroyWindow(win);
  } else {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
      if (preferences::translate(msg))
        continue;
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }
  if (documents::probe.valid())
    documents::probe.wait();
  for (auto &[k, h] : cache)
    if (h)
      DestroyIcon(h);
  for (auto f : {normal, captionFont, glyph, symbolFont, arrowFont, menuFont})
    DeleteObject(f);
  CoUninitialize();
  return result;
}
