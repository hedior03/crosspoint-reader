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
