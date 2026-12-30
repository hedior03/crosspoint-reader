#pragma once

#include <array>
#include <cstdint>

namespace sudoku {
constexpr int CELLS = 81;
constexpr uint8_t NONE = CELLS;

enum class Difficulty : uint8_t { Easy, Medium, Hard };

// Bits 0-8 are pencil notes 1-9, bits 9-12 the digit, bit 13 marks a given.
using Cell = uint16_t;
constexpr int digitOf(Cell cell) { return (cell >> 9) & 15; }
constexpr bool isGiven(Cell cell) { return cell & 0x2000; }
constexpr bool hasNote(Cell cell, int digit) { return cell & (1u << (digit - 1)); }

// The save record stores this struct as is. Keep it free of padding.
struct Game {
  uint32_t elapsedMs = 0;
  std::array<Cell, CELLS> cells{};
  Difficulty difficulty = Difficulty::Easy;
  uint8_t undoCount = 0;
  std::array<uint32_t, 16> undos{};  // Oldest first: cell index << 16 | the cell before the change.

  void start(Difficulty level, uint32_t (*randomBelow)(uint32_t));
  bool enter(int cell, int digit);  // Zero erases the digit or all notes.
  bool toggleNote(int cell, int digit);
  uint8_t undo();  // The restored cell, or NONE.
  bool conflicts(int cell) const;
  int conflictingEntries() const;
  bool full() const;
  bool won() const;
  bool valid() const;

 private:
  bool change(int cell, Cell next);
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
}  // namespace sudoku
