#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <algorithm>
#include <cstdlib>

#include "Puzzle15.h"

namespace puzzle15 {
namespace {
bool adjacent(int a, int b) {
  return a >= 0 && a < 16 && b >= 0 && b < 16 && std::abs(a / 4 - b / 4) + std::abs(a % 4 - b % 4) == 1;
}

bool aligned(int blank, int cell) {
  return blank >= 0 && blank < 16 && cell >= 0 && cell < 16 && blank != cell &&
         (blank / 4 == cell / 4 || blank % 4 == cell % 4);
}

void slide(Board& board, int blank, int cell) {
  const int stride = blank / 4 == cell / 4 ? 1 : 4;
  const int step = cell > blank ? stride : -stride;
  for (int i = blank; i != cell; i += step) board[i] = board[i + step];
  board[cell] = 0;
}
}  // namespace

int Game::gap() const { return std::find(board.begin(), board.end(), 0) - board.begin(); }

void Game::shuffle(uint32_t (*randomBelow)(uint32_t)) {
  board = SOLVED;
  moves = 0;
  undoCell = NONE;
  elapsedMs = 0;
  int blank = 15;
  int previous = NONE;
  for (int i = 0; i < 192; ++i) {
    int choices[4];
    int count = 0;
    for (int cell = 0; cell < 16; ++cell) {
      if (cell != previous && adjacent(blank, cell)) choices[count++] = cell;
    }
    const int next = choices[randomBelow(count)];
    std::swap(board[next], board[blank]);
    previous = blank;
    blank = next;
  }
  // Even a walk with no immediate reversals can return to the solved board.
  if (won()) std::swap(board[14], board[15]);
}

bool Game::canMove(int cell) const { return moves < UINT32_MAX && !won() && aligned(gap(), cell); }

bool Game::move(int cell) {
  if (!canMove(cell)) return false;
  undoCell = gap();
  slide(board, undoCell, cell);
  ++moves;
  return true;
}

bool Game::undo() {
  const int blank = gap();
  if (!moves || !aligned(blank, undoCell)) return false;
  slide(board, blank, undoCell);
  --moves;
  undoCell = NONE;
  return true;
}

bool Game::valid() const {
  if (elapsedMs > MAX_TIME_MS || (won() && !moves)) return false;
  uint32_t seen = 0;
  int inversions = 0;
  for (int i = 0; i < 16; ++i) {
    const auto value = board[i];
    if (value >= 16 || (seen & (1u << value))) return false;
    seen |= 1u << value;
    if (value)
      for (int j = 0; j < i; ++j)
        if (board[j] > value) ++inversions;
  }
  const int blank = gap();
  if ((inversions + 4 - blank / 4) % 2 != 1) return false;
  if (undoCell == NONE) return true;
  if (!moves || !aligned(blank, undoCell)) return false;
  Board prior = board;
  slide(prior, blank, undoCell);
  return prior != SOLVED;
}

void Clock::sample(Game& game, uint32_t now, uint32_t visit, bool active) {
  if (running && lastVisit == visit) game.elapsedMs = std::min(MAX_TIME_MS, game.elapsedMs + (now - last));
  last = now;
  lastVisit = visit;
  running = active;
}
}  // namespace puzzle15
#endif
