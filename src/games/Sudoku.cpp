#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <algorithm>
#include <utility>

#include "Sudoku.h"
#include "SudokuPuzzles.h"

namespace sudoku {
namespace {
constexpr Cell NOTES = 0x1FF;
constexpr Cell GIVEN = 0x2000;
constexpr Cell withDigit(int digit) { return static_cast<Cell>(digit << 9); }

bool sameUnit(int a, int b) { return a / 9 == b / 9 || a % 9 == b % 9 || (a / 27 == b / 27 && a % 9 / 3 == b % 9 / 3); }

// A player's cell holds one digit or any notes, never both.
bool validEntry(uint32_t cell) { return cell <= NOTES || (!(cell & NOTES) && cell <= withDigit(9)); }

void shuffle(uint8_t* items, int count, uint32_t (*randomBelow)(uint32_t)) {
  for (int i = count - 1; i > 0; --i) std::swap(items[i], items[randomBelow(i + 1)]);
}

// Reorders the three bands and the three lines inside each band.
std::array<uint8_t, 9> shuffledLines(uint32_t (*randomBelow)(uint32_t)) {
  std::array<uint8_t, 9> lines{};
  uint8_t bands[] = {0, 1, 2};
  shuffle(bands, 3, randomBelow);
  for (int i = 0; i < 9; ++i) lines[i] = bands[i / 3] * 3 + i % 3;
  for (int band = 0; band < 9; band += 3) shuffle(&lines[band], 3, randomBelow);
  return lines;
}
}  // namespace

void Game::start(Difficulty level, uint32_t (*randomBelow)(uint32_t)) {
  const char* puzzle = PUZZLES[static_cast<int>(level)][randomBelow(PUZZLES_PER_LEVEL)];
  // Relabeling digits and reordering lines keeps the single solution and the difficulty.
  uint8_t digits[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
  shuffle(digits, 9, randomBelow);
  const auto rows = shuffledLines(randomBelow);
  const auto columns = shuffledLines(randomBelow);
  *this = {};
  difficulty = level;
  for (int i = 0; i < CELLS; ++i) {
    const int digit = puzzle[rows[i / 9] * 9 + columns[i % 9]] - '0';
    if (digit) cells[i] = GIVEN | withDigit(digits[digit - 1]);
  }
}

bool Game::change(int cell, Cell next) {
  if (cells[cell] == next) return false;
  if (undoCount == undos.size()) {
    std::copy(undos.begin() + 1, undos.end(), undos.begin());
    --undoCount;
  }
  undos[undoCount++] = static_cast<uint32_t>(cell) << 16 | cells[cell];
  cells[cell] = next;
  return true;
}

bool Game::enter(int cell, int digit) {
  if (cell < 0 || cell >= CELLS || digit < 0 || digit > 9 || isGiven(cells[cell])) return false;
  return change(cell, withDigit(digit));
}

bool Game::toggleNote(int cell, int digit) {
  if (cell < 0 || cell >= CELLS || digit < 1 || digit > 9 || digitOf(cells[cell])) return false;
  return change(cell, cells[cell] ^ (1u << (digit - 1)));
}

uint8_t Game::undo() {
  if (!undoCount) return NONE;
  const uint32_t step = undos[--undoCount];
  const uint8_t cell = step >> 16;
  cells[cell] = static_cast<Cell>(step);
  return cell;
}

bool Game::conflicts(int cell) const {
  const int digit = digitOf(cells[cell]);
  if (!digit) return false;
  for (int i = 0; i < CELLS; ++i) {
    if (i != cell && digitOf(cells[i]) == digit && sameUnit(i, cell)) return true;
  }
  return false;
}

int Game::conflictingEntries() const {
  int count = 0;
  for (int i = 0; i < CELLS; ++i) count += !isGiven(cells[i]) && conflicts(i);
  return count;
}

bool Game::full() const { return std::all_of(cells.begin(), cells.end(), digitOf); }

// Every duplicate digit on a full board involves an entry, because the givens never conflict.
bool Game::won() const { return full() && !conflictingEntries(); }

bool Game::valid() const {
  if (difficulty > Difficulty::Hard || undoCount > undos.size()) return false;
  int givens = 0;
  for (int i = 0; i < CELLS; ++i) {
    if (!isGiven(cells[i])) {
      if (!validEntry(cells[i])) return false;
      continue;
    }
    const uint32_t digit = cells[i] ^ GIVEN;
    if (!digit || (digit & NOTES) || !validEntry(digit)) return false;
    for (int j = 0; j < i; ++j) {
      if (isGiven(cells[j]) && cells[j] == cells[i] && sameUnit(i, j)) return false;
    }
    ++givens;
  }
  if (givens < 17) return false;  // Fewer givens cannot have a single solution.
  return std::all_of(undos.begin(), undos.begin() + undoCount, [this](uint32_t step) {
    const uint32_t cell = step >> 16;
    return cell < CELLS && !isGiven(cells[cell]) && validEntry(step & 0xFFFF);
  });
}

void Clock::sample(Game& game, uint32_t now, uint32_t visit, bool active) {
  if (running && lastVisit == visit) game.elapsedMs += std::min(now - last, UINT32_MAX - game.elapsedMs);
  last = now;
  lastVisit = visit;
  running = active;
}
}  // namespace sudoku
#endif
