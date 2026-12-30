#include <CredentialIntegrity.h>
#include <HalStorage.h>

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

#include "games/Sudoku.h"
#include "games/SudokuPuzzles.h"

namespace {
using namespace sudoku;
using Digits = std::array<int, CELLS>;

uint32_t seed = 1;
uint32_t randomBelow(uint32_t limit) {
  seed = seed * 1664525 + 1013904223;
  return (static_cast<uint64_t>(seed) * limit) >> 32;
}
uint32_t firstPick = 0;
bool picked = false;
uint32_t pickPuzzle(uint32_t limit) {
  if (picked) return randomBelow(limit);
  picked = true;
  assert(limit == PUZZLES_PER_LEVEL);
  return firstPick;
}

int unitCell(int unit, int i) {
  if (unit < 9) return unit * 9 + i;
  if (unit < 18) return i * 9 + unit - 9;
  const int box = unit - 18;
  return (box / 3 * 3 + i / 3) * 9 + box % 3 * 3 + i % 3;
}
bool inUnit(int unit, int cell) {
  for (int i = 0; i < 9; ++i)
    if (unitCell(unit, i) == cell) return true;
  return false;
}

// An independent solver. Candidates are bit masks, zero for a filled cell.
struct Solver {
  Digits digits{};
  std::array<int, CELLS> options{};

  explicit Solver(const Digits& given) {
    options.fill(511);
    for (int i = 0; i < CELLS; ++i)
      if (given[i]) put(i, given[i]);
  }
  void put(int cell, int digit) {
    digits[cell] = digit;
    options[cell] = 0;
    for (int unit = 0; unit < 27; ++unit) {
      if (!inUnit(unit, cell)) continue;
      for (int i = 0; i < 9; ++i) options[unitCell(unit, i)] &= ~(1 << (digit - 1));
    }
  }
  bool solved() const { return std::count(digits.begin(), digits.end(), 0) == 0; }
  // Stops counting at two.
  int solutions(Digits* answer = nullptr) const {
    int best = -1;
    for (int i = 0; i < CELLS; ++i) {
      if (digits[i]) continue;
      if (best < 0 || __builtin_popcount(options[i]) < __builtin_popcount(options[best])) best = i;
    }
    if (best < 0) {
      if (answer) *answer = digits;
      return 1;
    }
    int found = 0;
    for (int digit = 1; digit <= 9 && found < 2; ++digit) {
      if (!(options[best] & (1 << (digit - 1)))) continue;
      Solver next = *this;
      next.put(best, digit);
      found += next.solutions(answer);
    }
    return std::min(found, 2);
  }
  bool nakedSingles() {
    bool moved = false;
    for (int i = 0; i < CELLS; ++i) {
      if (__builtin_popcount(options[i]) != 1) continue;
      put(i, __builtin_ctz(options[i]) + 1);
      moved = true;
    }
    return moved;
  }
  bool hiddenSingles() {
    for (int unit = 0; unit < 27; ++unit) {
      for (int digit = 1; digit <= 9; ++digit) {
        int count = 0, at = 0;
        for (int i = 0; i < 9; ++i) {
          if (!(options[unitCell(unit, i)] & (1 << (digit - 1)))) continue;
          ++count;
          at = unitCell(unit, i);
        }
        if (count != 1) continue;
        put(at, digit);
        return true;
      }
    }
    return false;
  }
  bool remove(int cell, int mask) {
    if (!(options[cell] & mask)) return false;
    options[cell] &= ~mask;
    return true;
  }
  bool lockedCandidates() {
    bool moved = false;
    for (int unit = 0; unit < 27; ++unit) {
      for (int bit = 1; bit < 512; bit <<= 1) {
        for (int other = 0; other < 27; ++other) {
          if (other == unit) continue;
          int count = 0;
          bool inside = true;
          for (int i = 0; i < 9; ++i) {
            const int cell = unitCell(unit, i);
            if (!(options[cell] & bit)) continue;
            ++count;
            inside = inside && inUnit(other, cell);
          }
          if (!count || !inside) continue;
          for (int i = 0; i < 9; ++i) {
            const int cell = unitCell(other, i);
            if (!inUnit(unit, cell) && remove(cell, bit)) moved = true;
          }
        }
      }
    }
    return moved;
  }
  bool nakedPairs() {
    bool moved = false;
    for (int unit = 0; unit < 27; ++unit) {
      for (int i = 0; i < 9; ++i) {
        const int pair = options[unitCell(unit, i)];
        if (__builtin_popcount(pair) != 2) continue;
        for (int j = i + 1; j < 9; ++j) {
          if (options[unitCell(unit, j)] != pair) continue;
          for (int k = 0; k < 9; ++k)
            if (k != i && k != j && remove(unitCell(unit, k), pair)) moved = true;
        }
      }
    }
    return moved;
  }
};

bool solvable(const Digits& given, Difficulty level) {
  Solver s(given);
  while (!s.solved()) {
    if (s.nakedSingles()) continue;
    if (level >= Difficulty::Medium && s.hiddenSingles()) continue;
    if (level >= Difficulty::Hard && (s.lockedCandidates() || s.nakedPairs())) continue;
    return false;
  }
  return true;
}

void checkGrade(const Digits& given, Difficulty level) {
  assert(Solver(given).solutions() == 1);
  assert(solvable(given, level));
  if (level != Difficulty::Easy) assert(!solvable(given, static_cast<Difficulty>(static_cast<int>(level) - 1)));
}

Digits givensOf(const Game& g) {
  Digits out{};
  for (int i = 0; i < CELLS; ++i)
    if (isGiven(g.cells[i])) out[i] = digitOf(g.cells[i]);
  return out;
}
Digits solve(const Game& g) {
  Digits answer{};
  assert(Solver(givensOf(g)).solutions(&answer) == 1);
  return answer;
}
int firstEmpty(const Game& g, int from = 0) {
  while (digitOf(g.cells[from])) ++from;
  return from;
}
bool same(const Game& a, const Game& b) {
  return a.cells == b.cells && a.difficulty == b.difficulty && a.undoCount == b.undoCount && a.undos == b.undos &&
         a.elapsedMs == b.elapsedMs;
}

void puzzles() {
  std::set<std::string> boards;
  for (int level = 0; level < 3; ++level) {
    const auto difficulty = static_cast<Difficulty>(level);
    for (uint32_t n = 0; n < PUZZLES_PER_LEVEL; ++n) {
      const char* text = PUZZLES[level][n];
      assert(std::strlen(text) == CELLS && boards.insert(text).second);
      Digits given{};
      for (int i = 0; i < CELLS; ++i) {
        assert(text[i] >= '0' && text[i] <= '9');
        given[i] = text[i] - '0';
      }
      const int clues = CELLS - std::count(given.begin(), given.end(), 0);
      assert(level == 0 ? clues >= 36 : level == 1 ? clues >= 30 && clues < 36 : clues >= 24 && clues < 30);
      checkGrade(given, difficulty);

      // Every reshuffled deal keeps the clue count, single solution and grade.
      for (int deal = 0; deal < 5; ++deal) {
        Game g;
        g.undoCount = 3;
        g.elapsedMs = 99;
        firstPick = n;
        picked = false;
        g.start(difficulty, pickPuzzle);
        assert(g.valid() && !g.won() && !g.undoCount && !g.elapsedMs && g.difficulty == difficulty);
        const auto dealt = givensOf(g);
        assert(CELLS - std::count(dealt.begin(), dealt.end(), 0) == clues);
        for (int i = 0; i < CELLS; ++i) assert(isGiven(g.cells[i]) ? !g.conflicts(i) : !g.cells[i]);
        checkGrade(dealt, difficulty);
        std::string key;
        for (int digit : dealt) key += static_cast<char>('0' + digit);
        assert(boards.insert(key).second);
      }
    }
  }
}

void entries() {
  Game g;
  assert(!g.valid() && !g.won() && g.undo() == NONE);
  g.start(Difficulty::Medium, randomBelow);
  const Game fresh = g;
  for (int i = 0; i < CELLS; ++i) {
    if (!isGiven(g.cells[i])) continue;
    for (int digit = 0; digit <= 9; ++digit) assert(!g.enter(i, digit) && !g.toggleNote(i, digit));
  }
  const int cell = firstEmpty(g);
  for (int bad : {-1, CELLS, 255}) assert(!g.enter(bad, 1) && !g.toggleNote(bad, 1));
  assert(!g.enter(cell, -1) && !g.enter(cell, 10) && !g.enter(cell, 0));
  assert(!g.toggleNote(cell, 0) && !g.toggleNote(cell, 10));
  assert(same(g, fresh));

  for (int digit = 1; digit <= 9; ++digit) assert(g.toggleNote(cell, digit) && hasNote(g.cells[cell], digit));
  assert(!digitOf(g.cells[cell]) && g.toggleNote(cell, 5) && !hasNote(g.cells[cell], 5));
  const auto notes = g.cells[cell];
  assert(g.enter(cell, 9) && digitOf(g.cells[cell]) == 9 && !hasNote(g.cells[cell], 1));
  assert(!g.enter(cell, 9) && !g.toggleNote(cell, 1));
  assert(g.enter(cell, 4) && g.enter(cell, 0) && !g.cells[cell] && g.valid());
  assert(g.undo() == cell && digitOf(g.cells[cell]) == 4);
  assert(g.undo() == cell && digitOf(g.cells[cell]) == 9);
  assert(g.undo() == cell && g.cells[cell] == notes && g.valid());
  assert(g.enter(cell, 0) && !g.cells[cell] && g.undo() == cell && g.cells[cell] == notes);

  // Only the latest sixteen changes stay available.
  g = fresh;
  const int other = firstEmpty(g, cell + 1);
  assert(g.enter(other, 7));
  for (int n = 0; n < 16; ++n) assert(g.toggleNote(cell, n % 9 + 1));
  assert(g.valid() && g.undoCount == 16);
  for (int n = 0; n < 16; ++n) assert(g.undo() == cell);
  assert(!g.cells[cell] && g.undo() == NONE && digitOf(g.cells[other]) == 7);
}

void validation() {
  Game g;
  g.start(Difficulty::Easy, randomBelow);
  const auto answer = solve(g);
  const Game fresh = g;
  int row = 0, column = 0, box = 0;
  for (int cell = 0; cell < CELLS; ++cell) {
    if (isGiven(g.cells[cell])) continue;
    for (int digit = 1; digit <= 9; ++digit) {
      bool inRow = false, inColumn = false, inBox = false;
      for (int i = 0; i < CELLS; ++i) {
        if (i == cell || digitOf(fresh.cells[i]) != digit) continue;
        inRow |= i / 9 == cell / 9;
        inColumn |= i % 9 == cell % 9;
        inBox |= i / 27 == cell / 27 && i % 9 / 3 == cell % 9 / 3;
      }
      g = fresh;
      assert(g.enter(cell, digit) && g.conflicts(cell) == (inRow || inColumn || inBox));
      assert(g.conflictingEntries() == g.conflicts(cell));
      if (digit == answer[cell]) assert(!g.conflicts(cell));
      row += inRow && !inColumn && !inBox;
      column += inColumn && !inRow && !inBox;
      box += inBox && !inRow && !inColumn;
    }
    g = fresh;
    assert(g.toggleNote(cell, 1) && !g.conflicts(cell));
  }
  assert(row && column && box);

  // Check reports duplicates only. A wrong digit that breaks no rule yet is not revealed.
  g.start(Difficulty::Hard, randomBelow);
  const auto hard = solve(g);
  bool unrevealed = false;
  for (int cell = 0; cell < CELLS && !unrevealed; ++cell) {
    for (int digit = 1; digit <= 9 && !unrevealed; ++digit) {
      Game copy = g;
      if (digit != hard[cell] && copy.enter(cell, digit)) unrevealed = !copy.conflictingEntries();
    }
  }
  assert(unrevealed);
}

void victory() {
  for (int level = 0; level < 3; ++level) {
    Game g;
    g.start(static_cast<Difficulty>(level), randomBelow);
    const auto answer = solve(g);
    int last = NONE;
    for (int i = 0; i < CELLS; ++i) {
      if (isGiven(g.cells[i])) continue;
      assert(!g.won() && !g.full() && g.enter(i, answer[i]) && !g.conflicts(i));
      last = i;
    }
    assert(g.won() && g.valid());
    assert(g.enter(last, answer[last] % 9 + 1) && g.full() && !g.won() && g.conflictingEntries());
    assert(g.undo() == last && g.won());
  }
}

void elapsed() {
  Game g;
  sudoku::Clock timer;
  timer.sample(g, UINT32_MAX - 19, 1, true);
  timer.sample(g, 80, 1, true);
  assert(g.elapsedMs == 100);
  timer.sample(g, 10080, 3, true);  // Covered by another screen.
  assert(g.elapsedMs == 100);
  timer.sample(g, 10100, 3, false);  // Paused.
  timer.sample(g, 90100, 3, false);
  assert(g.elapsedMs == 120);
  timer.sample(g, 99999, 3, true);
  assert(g.elapsedMs == 120);
  timer.sample(g, 100999, 3, false);
  assert(g.elapsedMs == 1120);
  g.elapsedMs = UINT32_MAX - 5;
  timer.sample(g, 0, 4, true);
  timer.sample(g, 1000, 4, true);
  assert(g.elapsedMs == UINT32_MAX);
}

constexpr const char* A = "/.crosspoint/sudoku-a.bin";
constexpr const char* B = "/.crosspoint/sudoku-b.bin";

void persistence() {
  Storage.files.clear();
  const std::vector<uint8_t> neighbor{1, 2, 3};
  for (const char* path : {"/.crosspoint/2048-a.bin", "/.crosspoint/solitaire-b.bin", "/.crosspoint/puzzle15-a.bin"})
    Storage.files[path] = neighbor;
  Game g;
  Store store;
  assert(!store.load(g) && !store.save(g) && Storage.files.size() == 3);  // Nothing to save before the first deal.
  g.start(Difficulty::Hard, randomBelow);
  const int cell = firstEmpty(g);
  g.elapsedMs = 456;
  assert(store.save(g) && !Storage.files.count(A) && Storage.files.at(B).size() == 244);
  assert(std::memcmp(Storage.files.at(B).data(), "SDU\1\1\0\0\0\xc8\1\0\0", 12) == 0);
  const Game first = g;
  assert(g.toggleNote(cell, 3) && g.enter(cell, 8));
  assert(store.save(g) && Storage.files.at(A).size() == 244);
  Game loaded;
  assert(Store{}.load(loaded) && same(loaded, g));
  assert(loaded.undo() == cell && hasNote(loaded.cells[cell], 3) && loaded.undo() == cell && !loaded.cells[cell] &&
         loaded.undo() == NONE);

  // A damaged newest record falls back to the older slot, even when its CRC matches.
  auto& newest = Storage.files.at(A);
  const auto good = newest;
  const int given = std::find_if(g.cells.begin(), g.cells.end(), isGiven) - g.cells.begin();
  struct Corruption {
    int offset;
    uint8_t value;
  };
  for (auto [offset, value] : {Corruption{0, 0},
                               {3, 2},
                               {4, 3},
                               {12 + 2 * cell, 1},
                               {13 + 2 * cell, 0x14},
                               {13 + 2 * cell, 0x40},
                               {12 + 2 * given, 1},
                               {13 + 2 * given, 0x20},
                               {13 + 2 * given, 0x34},
                               {174, 3},
                               {175, 17},
                               {178, CELLS},
                               {178, static_cast<uint8_t>(given)},
                               {177, 0x20},
                               {179, 1}}) {
    newest = good;
    assert(newest[offset] != value);
    newest[offset] = value;
    assert(Store{}.load(loaded) && same(loaded, first));
    const auto crc = credential_integrity::crc32({reinterpret_cast<const char*>(newest.data()), 240});
    std::memcpy(newest.data() + 240, &crc, 4);
    assert(Store{}.load(loaded) && same(loaded, first));
  }
  for (size_t size : {0, 7, 243, 245}) {
    newest = good;
    newest.resize(size);
    assert(Store{}.load(loaded) && same(loaded, first));
  }
  newest = good;

  // An interrupted write leaves the current game readable and the next save retries the same slot.
  const Game second = g;
  assert(g.enter(cell, 2));
  Storage.shortWrite = true;
  assert(!store.save(g));
  Storage.shortWrite = false;
  assert(Store{}.load(loaded) && same(loaded, second));
  Storage.failClose = true;
  assert(!store.save(g));
  Storage.failClose = false;
  assert(store.save(g) && Store{}.load(loaded) && same(loaded, g));

  Storage.failRead = true;
  Store unreadable;
  const auto saved = Storage.files;
  assert(!unreadable.load(loaded) && !unreadable.save(g) && Storage.files == saved);
  Storage.failRead = false;

  // A failed lookup looks like an empty card. It must not replace the stored game.
  Store visit;
  Storage.failExists = true;
  Game replacement;
  assert(!visit.load(replacement));
  Storage.failExists = false;
  replacement.start(Difficulty::Easy, randomBelow);
  assert(!visit.save(replacement) && !visit.save(replacement) && Storage.files == saved);
  assert(store.save(g) && store.save(g));

  for (const char* path : {"/.crosspoint/2048-a.bin", "/.crosspoint/solitaire-b.bin", "/.crosspoint/puzzle15-a.bin"})
    assert(Storage.files.at(path) == neighbor);
  assert(Storage.files.size() == 5);
}
}  // namespace

int main() {
  puzzles();
  entries();
  validation();
  victory();
  elapsed();
  persistence();
  puts("Sudoku passed 36 graded puzzles, 180 reshuffled deals, entries, notes, undo, check, wins, clock and recovery.");
}
