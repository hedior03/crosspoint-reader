#pragma once

#include <array>
#include <cstdint>

namespace puzzle15 {
using Board = std::array<uint8_t, 16>;
constexpr Board SOLVED{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0};
constexpr uint8_t NONE = 16;
constexpr uint64_t MAX_TIME_MS = uint64_t{UINT32_MAX} * 1000 + 999;

struct Game {
  Board board = SOLVED;
  uint32_t moves = 0;
  uint8_t undoCell = NONE;
  uint64_t elapsedMs = 0;

  void shuffle(uint32_t (*randomBelow)(uint32_t));
  bool canMove(int cell) const;
  bool move(int cell);
  bool undo();
  bool won() const { return board == SOLVED; }
  bool valid() const;

 private:
  int gap() const;
};

// Only the main loop advances the clock. A changed activity visit skips time under an overlay.
class Clock {
 public:
  void sample(Game& game, uint32_t now, uint32_t visit, bool active);

 private:
  bool running = false;
  uint32_t last = 0;
  uint32_t lastVisit = 0;
};

class Store {
 public:
  bool load(Game& game);
  bool save(const Game& game);

 private:
  uint32_t generation = 0;
  bool readable = true;
  bool known[2]{};
};
}  // namespace puzzle15
