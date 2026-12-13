#pragma once
namespace search {
#include "vendor/pinyin.inc"
wstring compact(const wstring &value) {
  wstring s;
  for (wchar_t c : lower(value))
    if (c == L'ü')
      s += L'v';
    else if (c != L' ' && c != L'-' && c != L'_' && c != L'\'')
      s += c;
  return s;
}
// Resolve common ambiguous readings in app names before falling back to the character table.
wstring_view syllable(wstring_view text, size_t i) {
  auto c = text[i];
  if (c == L'重' && (text.substr(i, 2) == L"重庆" || text.substr(i, 2) == L"重复" ||
                     text.substr(i, 2) == L"重新"))
    return L"chong";
  if (c == L'行' && i && text[i - 1] == L'银')
    return L"hang";
  if (c == L'乐' && i && text[i - 1] == L'音')
    return L"yue";
  if (c == L'长' && text.substr(i, 2) == L"长大")
    return L"zhang";
  if (c == L'〇')
    return L"ling";
  if (c >= 0x3400 && c < 0xa000)
    return syllables[han[c - 0x3400]];
  return {};
}
void prepare(Item &a) {
  a.literal = compact(a.name);
  a.alias = compact(a.key);
  a.full.clear();
  a.initials.clear();
  auto s = lower(a.name);
  bool start = true;
  for (size_t i = 0; i < s.size(); ++i) {
    auto py = syllable(s, i);
    if (!py.empty()) {
      a.full += py;
      a.initials += py.front();
      start = true;
    } else if (iswalnum(s[i])) {
      a.full += s[i];
      if (start || iswupper(a.name[i]) || iswdigit(a.name[i]))
        a.initials += s[i];
      start = false;
    } else
      start = true;
  }
}
int score(const Item &a, const wstring &k, bool file) {
  if (k.empty())
    return file ? 1 : 0;
  auto weight = [&](const wstring &s, int exact, int prefix, int inside) {
    auto pos = s.find(k);
    if (pos == wstring::npos)
      return 0;
    if (!pos)
      return s.size() == k.size() ? exact : prefix;
    return inside ? inside - int(min(pos, size_t(25))) : 0;
  };
  if (file)
    return max(1, weight(compact(a.name), 1000, 760, 550));
  int v = max(weight(a.literal, 1000, 850, 620), weight(a.alias, 960, 810, 560));
  if (appearance::current.pinyin && k.size() >= 2) {
    v = max(v, weight(a.full, 930, 750, k.size() >= 3 ? 480 : 0));
    v = max(v, weight(a.initials, 890, 710, 435));
  }
  // A pin only breaks close ties. It must not outrank an exact match.
  if (appearance::current.boost && v && a.type == 0 && pins::findPath(a.path) >= 0)
    v += 15;
  return v;
}
struct Match {
  const Item *item;
  int value;
};
vector<Match> top(const vector<Item> &src, const wstring &k, size_t limit, bool files = false) {
  vector<Match> result;
  for (auto &a : src)
    if (int v = score(a, k, files))
      result.push_back({&a, v});
  stable_sort(result.begin(), result.end(), [](auto x, auto y) {
    if (x.value != y.value)
      return x.value > y.value;
    return x.item->name.size() < y.item->name.size();
  });
  if (result.size() > limit)
    result.resize(limit);
  return result;
}
} // namespace search
