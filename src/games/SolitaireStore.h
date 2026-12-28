#pragma once

#include "Solitaire.h"

namespace solitaire {
class Store {
 public:
  bool load(Game& game);
  bool save(const Game& game);

 private:
  uint32_t generation = 0;
  bool readable = true;
};
}  // namespace solitaire
