#pragma once
#include <set>

namespace pp {

// Everything permanent about one level. Object ids are the Tiled object ids,
// so keep them stable once you ship saves.
struct LevelRecord {
  bool complete = false;
  std::set<int> coins;
  std::set<int> secrets;
  std::set<int> brokenWalls;
  std::set<int> hearts;  // heart containers collected here (Tiled object ids)
  bool bossDefeated = false;
  int checkpoint = -1;  // last checkpoint touched, -1 = none (cleared on completion)
};

}  // namespace pp