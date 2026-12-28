#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace toolkit::recording {

using WavHeader = std::array<uint8_t, 44>;

enum class SampleRate : uint32_t { Voice = 16000, QuickNote = 24000 };
constexpr uint32_t kBytesPerSample = 2;
constexpr uint32_t kMaxDurationSeconds = 5 * 60;

// The payload is signed 16-bit little-endian PCM, streamed directly to storage.
inline bool makeWavHeader(const SampleRate rate, const uint32_t payloadBytes, WavHeader& header) {
  const auto samplesPerSecond = static_cast<uint32_t>(rate);
  if ((rate != SampleRate::Voice && rate != SampleRate::QuickNote) || payloadBytes == 0 ||
      payloadBytes % kBytesPerSample != 0 ||
      payloadBytes > samplesPerSecond * kBytesPerSample * kMaxDurationSeconds) {
    return false;
  }

  header = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ',
            16,  0,   0,   0,   1, 0, 1, 0, 0,   0,   0,   0,   0,   0,   0,   0,
            2,   0,   16,  0,   'd', 'a', 't', 'a'};
  const auto put32 = [&](const size_t offset, const uint32_t value) {
    for (size_t i = 0; i < sizeof(value); ++i) {
      header[offset + i] = static_cast<uint8_t>(value >> (8 * i));
    }
  };
  put32(4, payloadBytes + 36);
  put32(24, samplesPerSecond);
  put32(28, samplesPerSecond * kBytesPerSample);
  put32(40, payloadBytes);
  return true;
}

}  // namespace toolkit::recording
