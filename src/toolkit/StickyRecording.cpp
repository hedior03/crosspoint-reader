#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY
#include "toolkit/StickyRecording.h"

#include <HalStorage.h>
#include <Microphone.h>
#include <esp_timer.h>

#include <algorithm>
#include <array>
#include <cstring>

#include "toolkit/RecordingWav.h"

namespace toolkit::recording {
namespace {
constexpr auto kRate = SampleRate::Voice;
constexpr auto kSamplesPerSecond = static_cast<uint32_t>(kRate);
constexpr int64_t kMicStallTimeoutUs = 1000000;
constexpr size_t kChunkSamples = 512;

CaptureResult streamSamples(HalFile& file, const uint32_t maxSeconds, const StopRequested stopRequested,
                            void* context) {
  WavHeader header{};
  if (file.write(header.data(), header.size()) != header.size()) {
    return CaptureResult::StorageError;
  }

  Microphone mic;
  if (!mic.begin(kSamplesPerSecond)) {
    return CaptureResult::MicError;
  }

  std::array<int16_t, kChunkSamples> samples{};
  const auto maxSamples = maxSeconds * kSamplesPerSecond;
  const int64_t startedAt = esp_timer_get_time();
  const int64_t deadline = startedAt + static_cast<int64_t>(maxSeconds) * 1000000;
  int64_t lastSampleAt = startedAt;
  uint32_t sampleCount = 0;
  CaptureResult result = CaptureResult::Saved;

  while (sampleCount < maxSamples && esp_timer_get_time() < deadline &&
         !stopRequested(context)) {
    const auto requested = std::min<size_t>(samples.size(), maxSamples - sampleCount);
    const int count = mic.read(samples.data(), requested, 80);
    if (count < 0 || static_cast<size_t>(count) > requested) {
      result = CaptureResult::MicError;
      break;
    }
    if (count == 0) {
      if (esp_timer_get_time() - lastSampleAt >= kMicStallTimeoutUs) {
        result = CaptureResult::MicError;
        break;
      }
      delay(1);
      continue;
    }
    lastSampleAt = esp_timer_get_time();
    const auto bytes = static_cast<size_t>(count) * kBytesPerSample;
    if (file.write(samples.data(), bytes) != bytes) {
      result = CaptureResult::StorageError;
      break;
    }
    sampleCount += static_cast<uint32_t>(count);
  }
  mic.end();
  if (result != CaptureResult::Saved) {
    return result;
  }
  if (sampleCount == 0) {
    return CaptureResult::NoAudio;
  }

  if (!makeWavHeader(kRate, sampleCount * kBytesPerSample, header) || !file.seekSet(0) ||
      file.write(header.data(), header.size()) != header.size()) {
    return CaptureResult::StorageError;
  }
  return CaptureResult::Saved;
}
}  // namespace

CaptureResult captureStickyNote(const char* partialPath, const char* finalPath, const uint32_t maxSeconds,
                                const StopRequested stopRequested, void* context) {
  if (!partialPath || !*partialPath || !finalPath || !*finalPath || !stopRequested || maxSeconds == 0 ||
      maxSeconds > kMaxDurationSeconds || std::strcmp(partialPath, finalPath) == 0) {
    return CaptureResult::InvalidRequest;
  }
  if (Storage.exists(finalPath)) {
    return CaptureResult::StorageError;
  }
  auto file = Storage.open(partialPath, O_RDWR | O_CREAT | O_EXCL);
  if (!file) {
    return CaptureResult::StorageError;
  }

  const auto result = streamSamples(file, maxSeconds, stopRequested, context);
  const bool closed = file.close();
  if (result == CaptureResult::Saved && closed && Storage.rename(partialPath, finalPath)) {
    return CaptureResult::Saved;
  }
  Storage.remove(partialPath);
  return result == CaptureResult::Saved ? CaptureResult::StorageError : result;
}

}  // namespace toolkit::recording
#endif
