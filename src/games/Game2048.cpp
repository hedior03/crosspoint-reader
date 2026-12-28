#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <algorithm>

#include "Game2048.h"

namespace game2048 {
namespace {
void spawn(Board& tiles, RandomBelow randomBelow) {
  const auto empty = std::count(tiles.begin(), tiles.end(), 0);
  if (!empty) return;
  auto slot = randomBelow(empty);
  for (auto& tile : tiles) {
    if (tile != 0) continue;
    if (slot-- == 0) {
      tile = randomBelow(10) == 9 ? 2 : 1;
      return;
    }
  }
}

// Traverse each row or column from the destination edge.
int index(Direction direction, int line, int offset) {
  switch (direction) {
    case Direction::Left:
      return 4 * line + offset;
    case Direction::Right:
      return 4 * line + 3 - offset;
    case Direction::Up:
      return line + 4 * offset;
    case Direction::Down:
      return line + 4 * (3 - offset);
  }
  return 0;
}
}  // namespace

bool Turn::hasMoves() const {
  for (int i = 0; i < 16; ++i) {
    if (!tiles[i] || (i % 4 != 3 && tiles[i] == tiles[i + 1]) || (i < 12 && tiles[i] == tiles[i + 4])) return true;
  }
  return false;
}

bool Turn::hasWon() const { return *std::max_element(tiles.begin(), tiles.end()) >= 11; }

Dialog Game::dialog() const {
  if (confirming) return Dialog::Restart;
  if (!current.continued && current.hasWon()) return Dialog::Won;
  return current.hasMoves() ? Dialog::None : Dialog::Over;
}

void Game::start(RandomBelow randomBelow) {
  current = {};
  previous = {};
  canUndo = confirming = false;
  spawn(current.tiles, randomBelow);
  spawn(current.tiles, randomBelow);
}

bool Game::move(Direction direction, RandomBelow randomBelow) {
  if (dialog() != Dialog::None) return false;
  Turn next = current;
  next.tiles.fill(0);
  for (int line = 0; line < 4; ++line) {
    int write = 0;
    uint8_t pending = 0;
    for (int offset = 0; offset < 4; ++offset) {
      const uint8_t tile = current.tiles[index(direction, line, offset)];
      if (!tile) continue;
      if (pending == tile) {
        // Commit a merged pair immediately. Neither tile can merge again.
        next.tiles[index(direction, line, write++)] = tile + 1;
        next.score += value(tile + 1);
        pending = 0;
      } else {
        if (pending) next.tiles[index(direction, line, write++)] = pending;
        pending = tile;
      }
    }
    if (pending) next.tiles[index(direction, line, write)] = pending;
  }
  if (next.tiles == current.tiles) return false;
  previous = current;
  canUndo = true;
  spawn(next.tiles, randomBelow);
  current = next;
  best = std::max(best, current.score);
  return true;
}

bool Game::undo() {
  if (!canUndo || confirming) return false;
  current = previous;
  previous = {};
  canUndo = false;
  return true;
}

bool Game::requestRestart() {
  if (confirming) return false;
  confirming = true;
  return true;
}

bool Game::confirmRestart(RandomBelow randomBelow) {
  if (!confirming && dialog() != Dialog::Over) return false;
  start(randomBelow);
  return true;
}

bool Game::keepPlaying() {
  if (confirming) {
    confirming = false;
    return true;
  }
  if (dialog() != Dialog::Won) return false;
  current.continued = true;
  return true;
}
}  // namespace game2048
#endif
