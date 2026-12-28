#pragma once

#include "Game2048.h"

namespace game2048 {
// Two alternating, versioned SD records. An interrupted write leaves the last valid slot intact.
class GameStore {
 public:
  bool load(Game& game);
  bool save(const Game& game);

 private:
  uint32_t generation = 0;
  bool readable = true;
  bool known[2]{};
};
}  // namespace game2048
