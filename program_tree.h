#pragma once
#include <set>

namespace programs {
// Folder paths are relative to the user or common Programs directory. Neither
// grouping nor expansion changes the flat catalog used for search and pins.
struct FolderNode {
  wstring name;
  map<wstring, FolderNode> children;
  vector<const Item *> shortcuts;
};
struct Entry {
  Item item;
  int parent, depth;
};
vector<Entry> entries;
set<wstring> expanded;

void append(const FolderNode &node, int parent, int depth, const wstring &prefix) {
  for (auto item : node.shortcuts)
    entries.push_back({*item, parent, depth});
  auto appendFolder = [&](const wstring &key, const FolderNode &sub) {
    auto path = prefix + key;
    int index = int(entries.size());
    entries.push_back({{sub.name, path, key, 2}, parent, depth});
    if (expanded.contains(path))
      append(sub, index, depth + 1, path + L"\\");
  };
  for (auto &[key, sub] : node.children)
    if (key != L":modern")
      appendFolder(key, sub);
  if (auto modern = node.children.find(L":modern"); modern != node.children.end())
    appendFolder(modern->first, modern->second);
}
void rebuild() {
  FolderNode root;
  for (const auto &app : apps) {
    if (appearance::current.modernFolder && catalog::packaged(app)) {
      // ':' cannot collide with a real Programs subdirectory.
      auto &modern = root.children[L":modern"];
      modern.name = L"Modern 应用";
      modern.shortcuts.push_back(&app);
      continue;
    }
    auto node = &root;
    for (auto &part : fs::path(app.programFolder)) {
      auto &child = node->children[lower(part.native())];
      if (child.name.empty())
        child.name = part.native();
      node = &child;
    }
    node->shortcuts.push_back(&app);
  }
  // Sort by displayed labels, so renamed and localized apps stay in place.
  auto order = [](auto &&self, FolderNode &node) -> void {
    stable_sort(node.shortcuts.begin(), node.shortcuts.end(), [](auto a, auto b) {
      return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS,
                             a->name.c_str(), -1, b->name.c_str(), -1, nullptr, nullptr,
                             0) == CSTR_LESS_THAN;
    });
    for (auto &[key, child] : node.children)
      self(self, child);
  };
  order(order, root);
  entries.clear();
  append(root, -1, 0, L"");
}
} // namespace programs
