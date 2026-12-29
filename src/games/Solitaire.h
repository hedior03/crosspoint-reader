#pragma once

#include <array>
#include <cstdint>

#ifndef SOLITAIRE_DOUBLE_TAP_MS
#define SOLITAIRE_DOUBLE_TAP_MS 450
#endif
static_assert(SOLITAIRE_DOUBLE_TAP_MS >= 200 && SOLITAIRE_DOUBLE_TAP_MS <= 800);

namespace solitaire {
using Card = uint8_t;
enum Suit : uint8_t { Hearts, Diamonds, Spades, Clubs };
constexpr Suit suit(Card card) { return static_cast<Suit>(card / 13); }
constexpr int rank(Card card) { return card % 13 + 1; }
constexpr Card cardOf(int suitIndex, int value) { return suitIndex * 13 + value - 1; }
constexpr bool red(Card card) { return suit(card) == Hearts || suit(card) == Diamonds; }

enum class Pile : uint8_t { None, Stock, Waste, Foundation, Tableau };
struct Pick {
  Pile pile = Pile::None;
  uint8_t column = 0;
  uint8_t row = 0;  // Zero-based, starting at the first face-up card.
};

struct Position {
  // Waste, remaining stock, then each column from hidden bottom to exposed top.
  // Foundation cards are implied by their suit and highest rank.
  std::array<Card, 52> cards{};
  uint8_t hand = 0;
  uint8_t waste = 0;
  std::array<uint8_t, 7> count{};
  std::array<uint8_t, 7> hidden{};
  std::array<uint8_t, 4> foundation{};
  uint32_t moves = 0;

  int start(int column) const;
  int visible(int column) const { return count[column] - hidden[column]; }
  Card face(int column, int row) const { return cards[start(column) + hidden[column] + row]; }
  bool valid() const;
  bool won() const;
  bool draw();
};

enum class Progress : uint8_t { Playing, Won, NoMoves, NoObviousMoves };
enum class Result : uint8_t { Ignored, Selection, Changed };
struct Game {
  Position current;
  Position previous;
  bool canUndo = false;
  Pick selection;

  void deal(uint32_t (*randomBelow)(uint32_t));
  Result tap(Pick target);
  Result tapAt(Pick target, uint32_t now);
  void forgetTap() { armed = false; }
  bool canPlace(Pick target) const;
  Progress progress() const;
  uint8_t finishCount() const;
  bool finishOne();
  bool undo();

 private:
  bool armed = false;
  uint32_t selectedAt = 0;
  void checkpoint();
  Card firstCard(Pick source) const;
  Pick destination(Pick source, Card card, int size, bool includeShuffle) const;
  int length(Pick source) const;
  bool accepts(Pick target, Card card, int size) const;
  void transfer(Pick target, int size);
};
}  // namespace solitaire
