#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include <algorithm>
#include <cstring>
#include <numeric>

#include "Solitaire.h"

namespace solitaire {
namespace {
bool stacksOn(Card card, Card below) { return red(card) != red(below) && rank(card) + 1 == rank(below); }
}  // namespace

int Position::start(int column) const { return std::accumulate(count.begin(), count.begin() + column, int(hand)); }

bool Position::won() const {
  return std::all_of(foundation.begin(), foundation.end(), [](uint8_t top) { return top == 13; });
}

bool Position::valid() const {
  if (hand > 24 || waste > hand) return false;
  uint64_t seen = 0;
  for (int s = 0; s < 4; ++s) {
    if (foundation[s] > 13) return false;
    for (int r = 1; r <= foundation[s]; ++r) seen |= uint64_t{1} << cardOf(s, r);
  }
  const int used = start(7);
  if (used > 52) return false;
  for (int i = 0; i < used; ++i) {
    if (cards[i] >= 52) return false;
    const uint64_t bit = uint64_t{1} << cards[i];
    if (seen & bit) return false;
    seen |= bit;
  }
  if (seen != (uint64_t{1} << 52) - 1) return false;
  for (int c = 0; c < 7; ++c) {
    if (hidden[c] > c || (hidden[c] && hidden[c] >= count[c]) || visible(c) > 13) return false;
    for (int i = 1; i < visible(c); ++i) {
      if (!stacksOn(face(c, i), face(c, i - 1))) return false;
    }
  }
  return true;
}

bool Position::draw() {
  if (!hand) return false;
  waste = waste == hand ? 0 : waste + 1;
  return true;
}

void Game::deal(uint32_t (*randomBelow)(uint32_t)) {
  forgetTap();
  current = {};
  selection = {};
  canUndo = false;
  std::iota(current.cards.begin(), current.cards.end(), 0);
  for (int n = 52; n > 1; --n) std::swap(current.cards[n - 1], current.cards[randomBelow(n)]);
  current.hand = 24;
  for (int c = 0; c < 7; ++c) {
    current.count[c] = c + 1;
    current.hidden[c] = c;
  }
}

void Game::checkpoint() {
  forgetTap();
  previous = current;
  canUndo = true;
  if (current.moves != UINT32_MAX) ++current.moves;
}

bool Game::undo() {
  forgetTap();
  if (!canUndo) return false;
  current = previous;
  canUndo = false;
  selection = {};
  return true;
}

int Game::length(Pick source) const {
  const int c = source.column;
  switch (source.pile) {
    case Pile::Waste:
      return current.waste ? 1 : 0;
    case Pile::Foundation:
      return current.foundation[c] ? 1 : 0;
    case Pile::Tableau:
      return current.visible(c) - source.row;
    default:
      return 0;
  }
}

bool Game::accepts(Pick target, Card card, int size) const {
  const int c = target.column;
  if (target.pile == Pile::Foundation) {
    return size == 1 && suit(card) == c && rank(card) == current.foundation[c] + 1;
  }
  if (target.pile != Pile::Tableau) return false;
  const int n = current.visible(c);
  return n ? stacksOn(card, current.face(c, n - 1)) : rank(card) == 13;
}

bool Game::canPlace(Pick target) const {
  if (selection.pile == Pile::None || (target.pile == selection.pile && target.column == selection.column))
    return false;
  if ((target.pile == Pile::Tableau && target.column >= 7) || (target.pile == Pile::Foundation && target.column >= 4))
    return false;
  return accepts(target, firstCard(selection), length(selection));
}

void Game::transfer(Pick target, int size) {
  auto& p = current;
  const int from = selection.column;
  const int to = target.column;
  Card run[13];
  auto* cards = p.cards.data();
  int used = p.start(7);
  if (selection.pile == Pile::Foundation) {
    run[0] = cardOf(from, p.foundation[from]--);
  } else {
    const bool waste = selection.pile == Pile::Waste;
    const int end = waste ? p.waste : p.start(from + 1);
    std::memcpy(run, cards + end - size, size);
    std::memmove(cards + end - size, cards + end, used - end);
    used -= size;
    if (waste) {
      --p.hand;
      --p.waste;
    } else {
      p.count[from] -= size;
      if (p.hidden[from] && p.hidden[from] == p.count[from]) --p.hidden[from];
    }
  }
  if (target.pile == Pile::Foundation) {
    ++p.foundation[to];
    cards[used] = 0;
    return;
  }
  // Recompute the destination offset after removing the source run.
  const int end = p.start(to + 1);
  std::memmove(cards + end + size, cards + end, used - end);
  std::memcpy(cards + end, run, size);
  p.count[to] += size;
}

Card Game::firstCard(Pick source) const {
  if (source.pile == Pile::Waste) return current.cards[current.waste - 1];
  if (source.pile == Pile::Foundation) return cardOf(source.column, current.foundation[source.column]);
  return current.face(source.column, source.row);
}

Pick Game::destination(Pick source, Card card, int size, bool includeShuffle) const {
  Pick home{Pile::Foundation, static_cast<uint8_t>(suit(card))};
  if (accepts(home, card, size)) return home;
  // Every destination exposes the same source card. Prefer the leftmost legal column.
  for (uint8_t c = 0; c < 7; ++c) {
    if (source.pile == Pile::Tableau && source.column == c) continue;
    if (!includeShuffle && source.pile == Pile::Tableau && !current.count[c] && size == current.count[source.column])
      continue;
    Pick target{Pile::Tableau, c};
    if (accepts(target, card, size)) return target;
  }
  return {};
}

uint8_t Game::finishCount() const {
  // A playable top can hide a blocked waste. Prove the entire sequence first.
  Game trial = *this;
  for (uint8_t n = 1; n <= 52; ++n) {
    if (!trial.finishOne()) return 0;
    if (trial.current.won()) return n;
  }
  return 0;
}

bool Game::finishOne() {
  if (selection.pile != Pile::None || current.hand != current.waste) return false;
  for (auto hidden : current.hidden) {
    if (hidden) return false;
  }
  const auto send = [this](Pick source) {
    const Card card = firstCard(source);
    const Pick home{Pile::Foundation, suit(card)};
    if (!accepts(home, card, 1)) return false;
    selection = source;
    return tap(home) == Result::Changed;
  };
  for (uint8_t c = 0; c < 7; ++c) {
    const int n = current.visible(c);
    if (n && send({Pile::Tableau, c, static_cast<uint8_t>(n - 1)})) return true;
  }
  return current.waste && send({Pile::Waste});
}

Progress Game::progress() const {
  if (current.won()) return Progress::Won;
  bool reversible = false;
  for (uint8_t c = 0; c < 7; ++c) {
    for (uint8_t row = 0; row < current.visible(c); ++row) {
      Pick source{Pile::Tableau, c, row};
      const int n = length(source);
      const auto target = destination(source, firstCard(source), n, true);
      if (target.pile == Pile::None) continue;
      if (target.pile == Pile::Tableau && !current.count[target.column] && n == current.count[c]) {
        reversible = true;
        continue;
      }
      return Progress::Playing;
    }
  }
  // Draw-one and unlimited redeals leave the packet intact. Its cursor identifies a repeat.
  Position probe = current;
  uint32_t seen = 0;
  while (!(seen & (1u << probe.waste))) {
    seen |= 1u << probe.waste;
    if (probe.waste && destination({Pile::Waste}, probe.cards[probe.waste - 1], 1, true).pile != Pile::None)
      return Progress::Playing;
    if (!probe.draw()) break;
  }
  for (uint8_t c = 0; c < 4; ++c) {
    Pick source{Pile::Foundation, c};
    if (length(source) && destination(source, firstCard(source), 1, true).pile != Pile::None)
      return Progress::NoObviousMoves;
  }
  return reversible ? Progress::NoObviousMoves : Progress::NoMoves;
}

Result Game::tapAt(Pick target, uint32_t now) {
  const bool same = selection.pile == target.pile && selection.column == target.column && selection.row == target.row;
  if (armed && same && now - selectedAt <= SOLITAIRE_DOUBLE_TAP_MS) {
    const auto dest = destination(selection, firstCard(selection), length(selection), false);
    if (dest.pile != Pile::None) return tap(dest);
  }
  // All four foundations form one drop zone. Picking a foundation top still needs its exact card.
  if (target.pile == Pile::Foundation && target.column < 4 &&
      (selection.pile == Pile::Tableau || selection.pile == Pile::Waste))
    target.column = suit(firstCard(selection));
  const Result result = tap(target);
  if (result == Result::Selection && selection.pile != Pile::None) {
    selectedAt = now;
    armed = true;
  }
  return result;
}

Result Game::tap(Pick target) {
  forgetTap();
  if (current.won() || target.pile == Pile::None || (target.pile == Pile::Tableau && target.column >= 7) ||
      (target.pile == Pile::Foundation && target.column >= 4))
    return Result::Ignored;
  if (target.pile == Pile::Stock) {
    if (!current.hand) return Result::Ignored;
    checkpoint();
    current.draw();
    selection = {};
    return Result::Changed;
  }
  if (selection.pile == Pile::None) {
    if (length(target) <= 0) return Result::Ignored;
    selection = target;
    return Result::Selection;
  }
  if (selection.pile == target.pile && selection.column == target.column) {
    if (selection.row != target.row) return Result::Ignored;
    selection = {};
    return Result::Selection;
  }
  if (!canPlace(target)) return Result::Ignored;
  checkpoint();
  transfer(target, length(selection));
  selection = {};
  return Result::Changed;
}
}  // namespace solitaire
#endif
