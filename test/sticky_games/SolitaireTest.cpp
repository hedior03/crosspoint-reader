#include <CredentialIntegrity.h>
#include <HalStorage.h>

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <numeric>

#include "games/SolitaireLayout.h"
#include "games/SolitaireStore.h"

using namespace solitaire;
namespace {
constexpr Pick STOCK{Pile::Stock};
constexpr Pick WASTE{Pile::Waste};
constexpr Pick column(uint8_t c, uint8_t row = 0) { return {Pile::Tableau, c, row}; }
constexpr Pick home(Suit s) { return {Pile::Foundation, s}; }
uint32_t randomBelow(uint32_t n) {
  static uint32_t seed = 17;
  seed = 1664525U * seed + 1013904223U;
  return seed % n;
}

bool same(const Position& a, const Position& b) { return std::memcmp(&a, &b, sizeof(a)) == 0; }

// Swap into a dealt position so even crafted fixtures contain all 52 cards.
void put(Position& p, int index, Card card) {
  auto it = std::find(p.cards.begin(), p.cards.end(), card);
  assert(it != p.cards.end());
  std::swap(p.cards[index], *it);
}

void play(Game& g, Pick from, Pick to) {
  const auto before = g.current;
  assert(g.tap(from) == Result::Selection);
  assert(g.tap(to) == Result::Changed);
  assert(g.current.valid() && g.canUndo && same(before, g.previous));
  assert(g.current.moves == before.moves + 1 && g.selection.pile == Pile::None);
}

void stockAndDeal() {
  Game g;
  g.deal(randomBelow);
  assert(g.current.valid() && !g.canUndo && !g.current.won());
  for (int i = 0; i < 7; ++i) assert(g.current.hidden[i] == i && g.current.visible(i) == 1);
  const auto original = g.current;
  assert(g.tap(WASTE) == Result::Ignored && g.tap(home(Hearts)) == Result::Ignored);
  for (int i = 1; i <= 24; ++i) {
    assert(g.tap(STOCK) == Result::Changed && g.current.valid());
    assert(g.current.waste == i && g.current.cards[i - 1] == original.cards[i - 1]);
  }
  assert(g.tap(WASTE) == Result::Selection);
  assert(g.tap(STOCK) == Result::Changed && !g.current.waste && g.current.moves == 25);
  assert(g.selection.pile == Pile::None && g.undo());
  assert(g.current.waste == 24 && g.current.moves == 24 && !g.undo());
  assert(g.tap(STOCK) == Result::Changed && g.tap(STOCK) == Result::Changed);
  assert(g.current.cards[0] == original.cards[0]);
  assert(g.undo() && !g.current.waste && g.current.valid());
  g.deal(randomBelow);
  assert(!g.undo() && !g.current.moves && g.current.valid());
}

void suffixes() {
  Game g;
  g.deal(randomBelow);
  auto& p = g.current;
  const int at = p.start(3);
  p.hidden[3] = 0;
  put(p, at, cardOf(Clubs, 7));
  put(p, at + 1, cardOf(Diamonds, 6));
  put(p, at + 2, cardOf(Clubs, 5));
  put(p, at + 3, cardOf(Hearts, 4));
  put(p, p.start(2) - 1, cardOf(Spades, 7));
  put(p, p.start(1) - 1, cardOf(Hearts, 7));
  put(p, p.start(5) - 1, cardOf(Spades, 8));
  assert(p.valid());
  const Position original = p;
  assert(g.tap(column(7)) == Result::Ignored && g.tap(column(3, 4)) == Result::Ignored);
  assert(g.tap(column(3, 1)) == Result::Selection);
  assert(g.tap(home(Diamonds)) == Result::Ignored);
  assert(g.tap(column(0)) == Result::Ignored && g.tap(column(4)) == Result::Ignored);
  assert(same(original, p) && !g.canUndo && g.selection.row == 1);
  assert(g.canPlace(column(1)) && !g.canPlace(column(0)) && !g.canPlace(column(7)));
  assert(!g.canPlace(home(Diamonds)) && !g.canPlace(column(3)));
  assert(g.tap(column(3, 3)) == Result::Ignored && g.selection.row == 1);
  assert(g.tap(column(3, 1)) == Result::Selection && g.selection.pile == Pile::None);
  play(g, column(3, 1), column(1));
  assert(p.visible(3) == 1 && p.visible(1) == 4 && p.face(1, 1) == cardOf(Diamonds, 6));
  assert(p.face(1, 3) == cardOf(Hearts, 4) && p.hidden[1] == 1);
  assert(g.undo() && same(p, original));
  p.hidden[3] = 1;
  const auto hidden = p;
  play(g, column(3), column(1));
  assert(p.hidden[3] == 0 && p.visible(3) == 1 && p.face(3, 0) == cardOf(Clubs, 7));
  assert(g.undo() && same(p, hidden) && !g.undo());
}

void foundationsAndEmpty() {
  Game g;
  g.deal(randomBelow);
  auto& p = g.current;
  put(p, 24, cardOf(Hearts, 1));
  put(p, 26, cardOf(Spades, 2));
  put(p, 0, cardOf(Hearts, 2));
  put(p, 1, cardOf(Clubs, 13));
  put(p, 2, cardOf(Hearts, 12));
  assert(g.tap(column(0)) == Result::Selection && g.tap(home(Spades)) == Result::Ignored);
  assert(g.tap(home(Hearts)) == Result::Changed && !p.count[0] && p.valid());
  play(g, home(Hearts), column(1));
  assert(!p.foundation[Hearts] && g.undo());
  assert(g.tap(STOCK) == Result::Changed && g.tap(WASTE) == Result::Selection);
  const auto before = p;
  assert(g.tap(column(0)) == Result::Ignored && g.tap(home(Diamonds)) == Result::Ignored && same(p, before));
  assert(g.tap(home(Hearts)) == Result::Changed && p.valid());
  assert(p.foundation[Hearts] == 2 && p.hand == 23 && p.waste == 0);
  assert(g.tap(STOCK) == Result::Changed);
  play(g, WASTE, column(0));
  assert(g.tap(STOCK) == Result::Changed);
  play(g, WASTE, column(0));
  assert(p.face(0, 0) == cardOf(Clubs, 13) && p.face(0, 1) == cardOf(Hearts, 12));
}

void finish() {
  Game g;
  auto& p = g.current;
  p.foundation = {13, 13, 13, 12};
  p.count[0] = 1;
  p.cards[0] = cardOf(Clubs, 13);
  assert(p.valid() && !p.won() && g.tap(STOCK) == Result::Ignored);
  play(g, column(0), home(Clubs));
  assert(p.won() && g.tap(home(Hearts)) == Result::Ignored);
  assert(g.undo() && !p.won() && p.valid());
}

void persistence() {
  Game g;
  g.deal(randomBelow);
  const auto initial = g.current;
  Store store;
  assert(!store.load(g) && store.save(g));
  const auto saved = Storage.files;
  Game fresh;
  Store missed;
  Storage.failExists = true;
  assert(!missed.load(fresh));
  Storage.failExists = false;
  assert(!missed.save(fresh) && !missed.save(fresh) && Storage.files == saved);
  assert(g.tap(STOCK) == Result::Changed && store.save(g));
  Game loaded;
  assert(Store{}.load(loaded) && same(loaded.current, g.current) && loaded.undo() && same(loaded.current, initial));
  auto& newest = Storage.files.at("/.crosspoint/solitaire-a.bin");
  assert(newest.size() == 168);
  const auto intact = newest;
  newest[14] ^= 1;
  assert(Store{}.load(loaded) && same(initial, loaded.current));
  for (int offset : {3, 12, 64, 65, 66, 73, 80, 88}) {
    newest = intact;
    newest[offset] = 255;
    const auto crc = credential_integrity::crc32({reinterpret_cast<const char*>(newest.data()), 164});
    std::memcpy(newest.data() + 164, &crc, sizeof(crc));
    assert(Store{}.load(loaded) && same(initial, loaded.current));
  }
  newest.resize(30);
  assert(Store{}.load(loaded) && same(initial, loaded.current));
  newest = intact;
  Storage.shortWrite = true;
  assert(!store.save(g));
  Storage.shortWrite = false;
  assert(Store{}.load(loaded) && same(loaded.current, g.current));
  Storage.failClose = true;
  assert(!store.save(g));
  Storage.failClose = false;
  Storage.failRead = true;
  Store unreadable;
  assert(!unreadable.load(loaded) && !unreadable.save(g));
  Storage.failRead = false;
}

Game blocked(bool foundationReturn) {
  Game g;
  auto& p = g.current;
  p.hand = foundationReturn ? 23 : 24;
  p.foundation[Spades] = foundationReturn;
  p.count = {1, 2, 3, 4, 5, 6, 7};
  p.hidden = {0, 1, 2, 3, 4, 5, 6};
  std::array<bool, 52> used{};
  if (foundationReturn) used[cardOf(Spades, 1)] = true;
  for (int c = 0; c < 7; ++c) {
    const Card face = cardOf(Hearts, c + 2);
    p.cards[p.start(c + 1) - 1] = face;
    used[face] = true;
  }
  int at = 0;
  for (Card card = 0; card < 52 && at < p.hand; ++card) {
    if (used[card] || rank(card) == 1 || (!red(card) && rank(card) < 8)) continue;
    p.cards[at++] = card;
    used[card] = true;
  }
  assert(at == p.hand);
  Card next = 0;
  for (int c = 0; c < 7; ++c)
    for (int j = 0; j < c; ++j) {
      while (used[next]) ++next;
      p.cards[p.start(c) + j] = next++;
    }
  assert(p.valid());
  return g;
}

void statusAndShortcuts() {
  auto g = blocked(false);
  const auto before = g.current;
  assert(g.progress() == Progress::NoMoves && same(g.current, before));
  g.current.waste = 17;
  // The reachable Ace is below the waste top and becomes available after a redeal.
  put(g.current, 1, cardOf(Clubs, 1));
  assert(g.current.valid() && g.progress() == Progress::Playing && g.current.waste == 17);
  g = blocked(true);
  assert(g.progress() == Progress::NoObviousMoves);
  play(g, home(Spades), column(0));
  assert(g.undo());
  g = blocked(false);
  put(g.current, 0, cardOf(Clubs, 1));
  assert(g.tap(STOCK) == Result::Changed);
  assert(g.tapAt(WASTE, UINT32_MAX - 99) == Result::Selection);
  assert(g.tapAt(WASTE, SOLITAIRE_DOUBLE_TAP_MS - 100) == Result::Changed && g.current.foundation[Clubs] == 1);
  assert(g.undo() && g.current.waste == 1 && g.current.valid());
  assert(g.tapAt(WASTE, 1000) == Result::Selection);
  assert(g.tapAt(WASTE, 1001 + SOLITAIRE_DOUBLE_TAP_MS) == Result::Selection && !g.current.foundation[Clubs]);
  assert(g.tapAt(WASTE, 2550) == Result::Selection);
  g.forgetTap();
  assert(g.tapAt(WASTE, 2600) == Result::Selection && g.selection.pile == Pile::None);
  assert(g.tapAt(WASTE, 2650) == Result::Selection && g.tapAt(column(0), 2680) == Result::Changed);
  assert(g.current.face(0, 1) == cardOf(Clubs, 1) && !g.current.foundation[Clubs]);
  assert(g.undo());
  assert(g.tapAt(WASTE, 2720) == Result::Selection && g.tapAt(STOCK, 2750) == Result::Changed);
  assert(g.tapAt(WASTE, 2780) == Result::Selection);
  g.deal(randomBelow);
  assert(g.tapAt(column(0), 2800) == Result::Selection);
  g.deal(randomBelow);
  auto& p = g.current;
  put(p, p.start(3), cardOf(Diamonds, 6));
  put(p, p.start(3) + 1, cardOf(Clubs, 5));
  put(p, p.start(3) + 2, cardOf(Hearts, 4));
  put(p, p.start(3) + 3, cardOf(Spades, 3));
  p.hidden[3] = 0;
  put(p, p.start(1) - 1, cardOf(Spades, 7));
  put(p, p.start(2) - 1, cardOf(Clubs, 7));
  assert(p.valid());
  assert(g.tapAt(column(3), 3000) == Result::Selection && g.tapAt(column(3, 1), 3010) == Result::Ignored);
  assert(!g.canUndo && g.selection.pile == Pile::Tableau && g.selection.row == 0);
  assert(g.tapAt(column(3), 3020) == Result::Selection && g.selection.pile == Pile::None);
  assert(g.tapAt(column(3), 3100) == Result::Selection && g.tapAt(column(3), 3150) == Result::Changed);
  assert(p.visible(0) == 5 && !p.count[3] && p.valid());
  assert(g.undo());
  Game kings;
  kings.current.foundation = {13, 13, 13, 12};
  kings.current.count[0] = 1;
  kings.current.cards[0] = cardOf(Clubs, 13);
  assert(kings.tapAt(column(0), 10) == Result::Selection && kings.tapAt(column(0), 20) == Result::Changed);
  assert(kings.progress() == Progress::Won);
  kings.current.foundation = {13, 13, 13, 11};
  kings.current.cards[0] = cardOf(Clubs, 13);
  kings.current.cards[1] = cardOf(Clubs, 12);
  kings.current.count[0] = 1;
  kings.current.hand = 1;
  std::swap(kings.current.cards[0], kings.current.cards[1]);
  assert(kings.current.valid());
  assert(kings.tapAt(column(0), 30) == Result::Selection && kings.tapAt(column(0), 90) == Result::Selection);
  assert(kings.current.count[0] == 1);
}

void automaticFinish() {
  Game g;
  auto& p = g.current;
  p.foundation = {11, 12, 12, 13};
  p.hand = p.waste = 2;
  p.cards = {cardOf(Hearts, 13), cardOf(Hearts, 12), cardOf(Spades, 13), cardOf(Diamonds, 13)};
  p.count = {1, 1};
  const auto initial = p;
  assert(p.valid() && g.finishCount() == 4 && same(p, initial) && !g.canUndo);
  assert(g.finishOne() && p.foundation[Spades] == 13 && p.moves == 1 && p.valid());
  assert(g.finishOne() && p.foundation[Diamonds] == 13 && p.moves == 2 && p.valid());
  assert(g.finishOne() && p.foundation[Hearts] == 12 && p.waste == 1 && p.valid());
  Storage.files.clear();
  Store store;
  assert(store.save(g));
  Game resume;
  assert(Store{}.load(resume) && same(resume.current, p) && resume.finishCount() == 1);
  assert(resume.finishOne() && resume.current.won() && resume.current.moves == 4 && !resume.finishOne());
  assert(resume.undo() && same(resume.current, p) && !resume.undo());
  Storage.files.clear();

  p = initial;
  --p.waste;
  assert(p.valid() && !g.finishCount() && !g.finishOne());
  assert(g.tap(STOCK) == Result::Changed && g.finishCount() == 4);
  std::swap(p.cards[0], p.cards[1]);  // Two Kings can move, then the waste blocks the Queen.
  const auto blocked = p;
  const auto undo = g.previous;
  assert(p.valid() && !g.finishCount() && same(p, blocked) && same(g.previous, undo) && g.canUndo);
  assert(g.finishOne() && g.finishOne() && !g.finishOne() && !p.won());
  p = initial;
  p.count = {0, 2};
  p.hidden[1] = 1;
  assert(p.valid() && !g.finishCount() && !g.finishOne());

  p = {};
  for (int c = 0; c < 4; ++c) {
    p.count[c] = 13;
    for (int i = 0; i < 13; ++i) p.cards[c * 13 + i] = cardOf((c + 2 * (i % 2)) % 4, 13 - i);
  }
  assert(p.valid() && g.finishCount() == 52);
  assert(g.tap(column(0)) == Result::Selection && !g.finishCount() && !g.finishOne());
  assert(g.tap(column(0)) == Result::Selection);
  for (int i = 1; i <= 52; ++i) assert(g.finishOne() && p.valid() && p.moves == static_cast<uint32_t>(i));
  assert(p.won() && !g.finishCount() && !g.finishOne());
}

void destinationZones() {
  // The physical foundation column is significant when picking, not when dropping.
  for (uint8_t c = 0; c < 4; ++c) {
    Game g = blocked(false);
    put(g.current, 0, cardOf(Clubs, 1));
    assert(g.tap(STOCK) == Result::Changed);
    const auto before = g.current;
    assert(g.tapAt(WASTE, 10) == Result::Selection);
    for (uint8_t suit = 0; suit < 4; ++suit) assert(g.canPlace(home(static_cast<Suit>(suit))) == (suit == Clubs));
    assert(g.canPlace(column(0)) && !g.canPlace({Pile::Foundation, 4}));
    assert(g.tapAt({Pile::Foundation, c}, 25) == Result::Changed);
    assert(g.current.foundation[Clubs] == 1 && g.current.valid() && g.current.moves == before.moves + 1);
    assert(g.tapAt(home(Spades), 30) == Result::Ignored);
    assert(g.tapAt(home(Clubs), 35) == Result::Selection);
    assert(g.tapAt(home(Spades), 40) == Result::Ignored && g.selection.column == Clubs);
    assert(g.undo() && same(g.current, before) && !g.undo());
    assert(g.tapAt(WASTE, 100) == Result::Selection);
    assert(g.tapAt(WASTE, 100 + SOLITAIRE_DOUBLE_TAP_MS) == Result::Changed);
    assert(g.current.foundation[Clubs] == 1 && g.undo());
  }

  auto g = blocked(false);
  const auto before = g.current;
  assert(g.tapAt(column(0), 0) == Result::Selection);
  assert(g.tapAt(home(Clubs), 20) == Result::Ignored && !g.canPlace(home(Hearts)));
  assert(g.selection.pile == Pile::Tableau && same(before, g.current) && !g.canUndo);
  assert(g.tapAt(column(0), 25) == Result::Selection && g.selection.pile == Pile::None);
}

void longColumn() {
  using namespace layout;
  for (int hidden = 0; hidden <= 6; ++hidden)
    for (int n = 1; n <= 13; ++n) {
      const int y = first(hidden, n);
      assert(y + height(n) <= 777);
      assert(rowAt(y - 1, hidden, n) == -1 && rowAt(y + height(n) - 1, hidden, n) == n - 1);
      for (int i = 0; i < n; ++i) assert(rowAt(y + i * PITCH, hidden, n) == i);
    }
  assert(left(0) == 0 && left(7) == 480);
  for (int c = 0; c < 7; ++c) {
    assert(left(c) < x(c) && x(c) + WIDTH < left(c + 1));
    assert(!faceX(c, x(c) - 1) && faceX(c, x(c)) && faceX(c, x(c) + WIDTH - 1) && !faceX(c, x(c) + WIDTH));
    if (c) assert(left(c) == x(c - 1) + WIDTH + GUTTER / 2);
  }
  assert(backPitch(6, 1) == 20 && backPitch(6, 12) < 20 && backPitch(6, 13) == 0);
  assert(rowAt(BOARD, 6, 13) == -1 && rowAt(BOARD, 0, 0) == -1);
  for (int row = 0; row < 13; ++row) {
    const int y = first(6, 13) + PITCH * row;
    assert(rowAt(y, 6, 13) == row && rowAt(y + PITCH - 1, 6, 13) == row);
  }
  assert(rowAt(767, 6, 13) == 12 && rowAt(768, 6, 13) == -1);
  Game g;
  auto& p = g.current;
  p.count = {0, 0, 1, 1, 4, 6, 16};
  p.hidden = {0, 0, 0, 0, 3, 5, 3};
  p.hand = 24;
  std::iota(p.cards.begin(), p.cards.end(), 0);
  for (int i = 0; i < 13; ++i) put(p, 39 + i, cardOf(i % 2 ? Hearts : Spades, 13 - i));
  assert(p.valid());
  play(g, column(6), column(0));
  assert(p.visible(0) == 13 && p.hidden[6] == 2 && p.visible(6) == 1);
  play(g, column(0), column(1));
}
}  // namespace

int main() {
  stockAndDeal();
  suffixes();
  foundationsAndEmpty();
  finish();
  persistence();
  statusAndShortcuts();
  automaticFinish();
  destinationZones();
  longColumn();
  puts("Solitaire rules, deck integrity, suffixes, undo, win, layout and save recovery passed.");
}
