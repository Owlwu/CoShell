#pragma once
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
