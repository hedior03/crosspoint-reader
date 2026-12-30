#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -DCROSSPOINT_SERIAL_TEST_HOOKS \
  -Itest/sticky_games/stubs -Isrc -Ilib/Serialization -Ilib/hal \
  src/games/Game2048.cpp src/games/GameStore.cpp src/games/GameDemo.cpp \
  test/sticky_games/Game2048Test.cpp -o "$out/2048"
"$out/2048"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
  -Itest/sticky_games/stubs -Isrc -Ilib/Serialization -Ilib/hal \
  src/games/Solitaire.cpp src/games/SolitaireStore.cpp test/sticky_games/SolitaireTest.cpp -o "$out/solitaire"
"$out/solitaire"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
  -Itest/sticky_games/stubs -Isrc -Ilib/Serialization -Ilib/hal \
  src/games/Puzzle15.cpp src/games/Puzzle15Store.cpp test/sticky_games/Puzzle15Test.cpp -o "$out/puzzle15"
"$out/puzzle15"

"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror \
  -Itest/sticky_games/stubs -Isrc -Ilib/Serialization -Ilib/hal \
  src/games/Sudoku.cpp src/games/SudokuStore.cpp test/sticky_games/SudokuTest.cpp -o "$out/sudoku"
"$out/sudoku"

for flags in "" "-DTOOLKIT_IDLE_REFRESH_MS=0" "-DTOOLKIT_IDLE_REFRESH_MS=100" \
  "-DTOOLKIT_IDLE_REFRESH_FULL=1 -DEXPECT_IDLE_FULL=1" \
  "-DTOOLKIT_IDLE_REFRESH_FULL=1 -DTOOLKIT_IDLE_REFRESH_MS=0"; do
  "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror $flags -Isrc test/sticky_games/IdleRefreshTest.cpp -o "$out/idle"
  "$out/idle"
done
echo "Game idle refresh (FAST default, FULL opt-in, disabled and custom delay) passed."
