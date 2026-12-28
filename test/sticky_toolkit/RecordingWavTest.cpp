#include <cassert>
#include <cstring>

#include "toolkit/RecordingWav.h"

namespace {
using namespace toolkit::recording;

uint32_t read32(const WavHeader& header, const size_t offset) {
  uint32_t value = 0;
  for (size_t i = 0; i < sizeof(value); ++i) {
    value |= static_cast<uint32_t>(header[offset + i]) << (8 * i);
  }
  return value;
}

void checkHeader(const SampleRate rate) {
  WavHeader header{};
  const auto hz = static_cast<uint32_t>(rate);
  const auto bytes = hz * kBytesPerSample;
  const auto cap = bytes * kMaxDurationSeconds;
  assert(makeWavHeader(rate, bytes, header));
  assert(std::memcmp(header.data(), "RIFF", 4) == 0);
  assert(std::memcmp(header.data() + 8, "WAVEfmt ", 8) == 0);
  assert(std::memcmp(header.data() + 36, "data", 4) == 0);
  assert(read32(header, 4) == bytes + 36);
  assert(read32(header, 16) == 16);
  assert(header[20] == 1 && header[22] == 1 && header[32] == 2 && header[34] == 16);
  assert(read32(header, 24) == hz);
  assert(read32(header, 28) == bytes);
  assert(read32(header, 40) == bytes);
  assert(makeWavHeader(rate, cap, header));
  assert(read32(header, 4) == cap + 36);
  assert(!makeWavHeader(rate, cap + 2, header));
  assert(!makeWavHeader(rate, 0, header));
  assert(!makeWavHeader(rate, 3, header));
}
}  // namespace

int main() {
  checkHeader(SampleRate::Voice);
  checkHeader(SampleRate::QuickNote);
  WavHeader header{};
  assert(!makeWavHeader(static_cast<SampleRate>(8000), 2, header));
}
