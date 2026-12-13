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
  for (auto &[key, sub] : node.children) {
    auto path = prefix + key;
    int index = int(entries.size());
    entries.push_back({{sub.name, path, key, 2}, parent, depth});
    if (expanded.contains(path))
      append(sub, index, depth + 1, path + L"\\");
  }
}
void rebuild() {
  FolderNode root;
  for (const auto &app : apps) {
    auto node = &root;
    for (auto &part : fs::path(app.programFolder)) {
      auto &child = node->children[lower(part.native())];
      if (child.name.empty())
        child.name = part.native();
      node = &child;
    }
    node->shortcuts.push_back(&app);
  }
  entries.clear();
  append(root, -1, 0, L"");
}
} // namespace programs
