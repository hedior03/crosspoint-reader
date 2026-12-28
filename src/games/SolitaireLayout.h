#pragma once

#include <algorithm>

namespace solitaire::layout {
constexpr int WIDTH = 58;
constexpr int HEIGHT = 82;
constexpr int TOP = 44;
constexpr int BOARD = 155;
constexpr int BADGE = 15;
constexpr int PITCH = 43;
constexpr int x(int column) { return 13 + 66 * column; }

constexpr int height(int visible) { return HEIGHT + std::max(0, visible - 1) * PITCH; }

constexpr int backPitch(int hidden, int visible) {
  if (!hidden) return 0;
  const int pitch = std::min(20, (777 - BOARD - height(visible)) / hidden);
  return pitch >= 9 ? pitch : 0;
}
constexpr int first(int hidden, int visible) {
  const int pitch = backPitch(hidden, visible);
  return BOARD + (hidden && !pitch ? BADGE : hidden * pitch);
}

// The final card exposes its full height. Empty columns still accept a King.
constexpr int rowAt(int y, int hidden, int visible) {
  const int local = y - first(hidden, visible);
  if (local < 0 || local >= height(visible)) return -1;
  return std::min(local / PITCH, std::max(0, visible - 1));
}
static_assert(first(6, 13) + height(13) <= 777);
static_assert(x(6) + WIDTH == 480 - 13);
}  // namespace solitaire::layout
