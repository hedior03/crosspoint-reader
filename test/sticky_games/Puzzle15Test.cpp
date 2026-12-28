#include <CredentialIntegrity.h>
#include <HalStorage.h>

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "games/Puzzle15.h"

namespace {
using namespace puzzle15;
constexpr Board SHORT = {1, 2, 3, 4, 5, 6, 11, 7, 9, 10, 8, 12, 13, 14, 15, 0};
constexpr Board LONG = {1, 2, 7, 3, 6, 0, 11, 4, 5, 9, 15, 8, 13, 10, 14, 12};
uint32_t randomBelow(uint32_t limit) {
  static uint32_t seed = 123;
  seed = seed * 1664525 + 1013904223;
  return seed % limit;
}
int cell(const Game& g, int tile) { return std::find(g.board.begin(), g.board.end(), tile) - g.board.begin(); }
void solve(Board board, std::initializer_list<int> tiles) {
  Game g{board};
  assert(g.valid());
  for (auto tile : tiles) {
    const auto before = g;
    assert(g.move(cell(g, tile)) && g.valid() && g.moves == before.moves + 1);
    Game copy = g;
    assert(copy.undo() && copy.board == before.board && !copy.undo());
  }
  assert(g.won() && g.board == SOLVED && !g.move(14));
}

// Walk the bottom-right square. Every twelfth step returns to solved.
int steps = 0;
uint32_t cycle(uint32_t count) {
  constexpr int path[] = {15, 14, 10, 11};
  const int from = path[steps % 4];
  const int next = path[(steps + 1) % 4];
  const int last = steps ? path[(steps + 3) % 4] : -1;
  ++steps;
  uint32_t choice = 0;
  for (int i = 0; i < next; ++i)
    if (i != last && std::abs(i / 4 - from / 4) + std::abs(i % 4 - from % 4) == 1) ++choice;
  assert(choice < count);
  return choice;
}
void shuffled() {
  Game g;
  g.shuffle(cycle);
  assert(steps == 192 && g.valid() && !g.won() && !g.moves && !g.undo());
  assert(g.move(15) && g.won());
  for (int i = 0; i < 500; ++i) {
    g.shuffle(randomBelow);
    assert(g.valid() && !g.won() && !g.moves && !g.elapsedMs && !g.undo());
  }
}
void allSlides() {
  int legal = 0;
  for (int blank = 0; blank < 16; ++blank) {
    Game start{SHORT, 9, NONE, 12345};
    // Reach each gap by adjacent swaps, independently of the move implementation.
    for (int j = 15; j % 4 > blank % 4; --j) std::swap(start.board[j], start.board[j - 1]);
    for (int j = 12 + blank % 4; j > blank; j -= 4) std::swap(start.board[j], start.board[j - 4]);
    assert(start.valid() && cell(start, 0) == blank);
    for (int target = -1; target <= 16; ++target) {
      Game g = start;
      const bool allowed = target >= 0 && target < 16 && ((blank / 4 == target / 4) != (blank % 4 == target % 4));
      assert(g.canMove(target) == allowed && g.move(target) == allowed);
      if (!allowed) {
        assert(g.board == start.board && g.moves == start.moves && g.undoCell == NONE &&
               g.elapsedMs == start.elapsedMs);
        continue;
      }
      ++legal;
      Board expected = start.board;
      const int step = (target < blank ? -1 : 1) * (target / 4 == blank / 4 ? 1 : 4);
      for (int i = blank; i != target; i += step) std::swap(expected[i], expected[i + step]);
      assert(g.board == expected && g.moves == 10 && g.undoCell == blank && g.elapsedMs == start.elapsedMs &&
             g.valid());
      // Invalid input after a slide must also keep its undo.
      assert(!g.move(target) && !g.move((target + 5) % 16));
      Storage.files.clear();
      Game loaded;
      assert(Store{}.save(g) && Store{}.load(loaded));
      assert(loaded.board == expected && loaded.moves == 10 && loaded.undoCell == blank &&
             loaded.elapsedMs == start.elapsedMs);
      assert(loaded.undo() && loaded.board == start.board && loaded.moves == start.moves &&
             loaded.elapsedMs == start.elapsedMs);
      assert(loaded.undoCell == NONE && !loaded.undo() && loaded.valid());
    }
  }
  assert(legal == 96);
}

void winningSlides() {
  for (int stride : {1, 4}) {
    Game setup;
    for (int n = 1; n <= 3; ++n) {
      const int blank = 15 - n * stride;
      std::swap(setup.board[blank + stride], setup.board[blank]);
      Game g = setup;
      g.moves = 1;
      g.undoCell = 15;
      assert(!g.valid());  // A previous board cannot already be solved.
      g = setup;
      assert(g.valid() && g.move(15) && g.won() && g.moves == 1 && !g.move(blank));
      Storage.files.clear();
      Game loaded;
      assert(Store{}.save(g) && Store{}.load(loaded) && loaded.won());
      assert(loaded.undo() && loaded.board == setup.board && !loaded.moves && !loaded.undo());
    }
  }
}

void previousSave() {
  Storage.files.clear();
  // Version 1 from the adjacent-only firmware after sliding tile 6 on LONG.
  Storage.files["/.crosspoint/puzzle15-b.bin"] = {
      0x50, 0x31, 0x35, 0x01, 0x01, 0, 0, 0, 0x01, 0, 0,  0,  0xc8, 0x01, 0, 0, 0, 0, 0,    0,    1,    2,
      7,    3,    0,    6,    11,   4, 5, 9, 15,   8, 13, 10, 14,   12,   5, 0, 0, 0, 0xb2, 0x47, 0x31, 0xd1};
  Store store;
  Game g;
  assert(store.load(g) && g.moves == 1 && g.elapsedMs == 456);
  assert(g.undo() && g.board == LONG && !g.moves);
  assert(g.move(13) && store.save(g));
  Game resumed;
  assert(Store{}.load(resumed) && resumed.board == g.board && resumed.elapsedMs == 456 && resumed.moves == 1);
  assert(resumed.undo() && resumed.board == LONG);
}

void elapsed() {
  Game g{SHORT};
  puzzle15::Clock timer;
  timer.sample(g, UINT32_MAX - 19, 1, true);
  timer.sample(g, 80, 1, true);
  assert(g.elapsedMs == 100);
  timer.sample(g, 10080, 3, true);
  assert(g.elapsedMs == 100);
  timer.sample(g, 10100, 3, false);
  timer.sample(g, 90100, 3, false);
  assert(g.elapsedMs == 120);
  timer.sample(g, 99999, 5, true);
  timer.sample(g, 100999, 5, false);
  assert(g.elapsedMs == 1120);
}
void failedLookup() {
  Storage.files.clear();
  Game original{LONG};
  Store writer;
  assert(writer.save(original));
  const auto saved = Storage.files;
  Game fresh{SHORT};
  Store visit;
  Storage.failExists = true;
  assert(!visit.load(fresh));
  Storage.failExists = false;
  assert(!visit.save(fresh) && !visit.save(fresh));
  assert(Storage.files == saved);
  Game recovered;
  assert(Store{}.load(recovered) && recovered.board == LONG);
  assert(writer.save(original) && writer.save(original));
}
void resume() {
  Storage.files.clear();
  Game g{LONG};
  Store store;
  assert(!store.load(g));
  assert(!g.move(cell(g, 12)) && !g.move(-1) && !g.move(16) && !g.move(5));
  assert(g.board == LONG && !g.moves && !g.undo());
  assert(store.save(g) && g.move(cell(g, 6)));
  g.elapsedMs = (uint64_t{1} << 32) + 456;
  assert(store.save(g));
  Game loaded;
  assert(Store{}.load(loaded) && loaded.moves == 1 && loaded.board == g.board && loaded.elapsedMs == g.elapsedMs);
  assert(loaded.undo() && loaded.board == LONG && loaded.elapsedMs == g.elapsedMs && !loaded.moves && !loaded.undo());
  auto& fresh = Storage.files.at("/.crosspoint/puzzle15-a.bin");
  const auto good = fresh;
  assert(fresh.size() == 44);
  fresh[0] ^= 1;
  assert(Store{}.load(loaded) && loaded.board == LONG);
  // Include out-of-range, wrapped, same-gap and diagonal undo cells with a valid CRC.
  struct Corruption {
    int offset;
    uint8_t value;
  };
  for (auto [offset, value] : {Corruption{3, 255}, {17, 255}, {20, 255}, {36, 255}, {36, 3}, {36, 4}, {36, 9}}) {
    fresh = good;
    fresh[offset] = value;
    const auto crc = credential_integrity::crc32({reinterpret_cast<const char*>(fresh.data()), 40});
    std::memcpy(fresh.data() + 40, &crc, 4);
    assert(Store{}.load(loaded) && loaded.board == LONG);
  }
  fresh.resize(7);
  assert(Store{}.load(loaded) && loaded.board == LONG);
  fresh = good;
  Storage.shortWrite = true;
  assert(!store.save(g));
  Storage.shortWrite = false;
  assert(Store{}.load(loaded) && loaded.board == g.board);
  Storage.failRead = true;
  Store unreadable;
  assert(!unreadable.load(loaded) && !unreadable.save(g));
  Storage.failRead = false;
  Storage.failClose = true;
  assert(!store.save(g));
  Storage.failClose = false;
  Game corrupt{LONG};
  std::swap(corrupt.board[0], corrupt.board[1]);
  assert(!corrupt.valid() && !store.save(corrupt));
  corrupt.board = LONG;
  corrupt.board[9] = 7;
  assert(!corrupt.valid());
  corrupt.board = LONG;
  corrupt.moves = 1;
  corrupt.undoCell = 15;
  assert(!corrupt.valid());
}
}  // namespace
int main() {
  solve(SHORT, {12, 8, 11, 7, 8, 12});
  solve(LONG, {6, 5, 9, 10, 14, 15, 11, 7, 3, 4, 8, 12});
  allSlides();
  winningSlides();
  previousSave();
  shuffled();
  elapsed();
  failedLookup();
  resume();
  puts("15 Puzzle passed 96 slides, invalid taps, wins, legacy resume, undo, shuffle, clock and recovery.");
}
