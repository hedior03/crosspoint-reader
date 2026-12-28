#pragma once

#include <array>
#include <cstdint>

namespace game2048 {
// Zero means empty. Store powers of two as exponents so a board takes 16 bytes.
using Board = std::array<uint8_t, 16>;
using RandomBelow = uint32_t (*)(uint32_t limit);
enum class Direction { Left, Right, Up, Down };
enum class Dialog { None, Restart, Won, Over };

struct Turn {
  Board tiles{};
  uint32_t score = 0;
  bool continued = false;
  bool hasMoves() const;
  bool hasWon() const;
};

struct Game {
  Turn current{};
  Turn previous{};
  uint32_t best = 0;
  bool canUndo = false;
  bool confirming = false;

  void start(RandomBelow randomBelow);
  bool move(Direction direction, RandomBelow randomBelow);
  bool undo();
  Dialog dialog() const;
  bool requestRestart();
  bool confirmRestart(RandomBelow randomBelow);
  bool keepPlaying();
};

constexpr uint32_t value(uint8_t exponent) { return exponent ? 1U << exponent : 0; }
}  // namespace game2048
