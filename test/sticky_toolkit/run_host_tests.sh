#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
cxx="${CXX:-c++}"
flags=(-std=c++17 -Wall -Wextra -Werror -Isrc)
"$cxx" "${flags[@]}" test/sticky_toolkit/RecordingWavTest.cpp -o "$out/wav"
"$out/wav"
"$cxx" "${flags[@]}" -Itest/sticky_toolkit/stubs src/toolkit/StickyRecording.cpp \
  test/sticky_toolkit/StickyRecordingTest.cpp -o "$out/capture"
"$out/capture"
echo "Sticky WAV and capture host tests passed."
