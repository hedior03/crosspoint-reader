#include <HalStorage.h>
#include <Microphone.h>

#include <cassert>
#include <cstring>
#include <vector>

#include "toolkit/StickyRecording.h"

namespace {
using toolkit::recording::CaptureResult;
using toolkit::recording::captureStickyNote;
constexpr char kTemp[] = "/notes/test.part";
constexpr char kFinal[] = "/notes/test.wav";

struct Fixture {
  std::vector<uint8_t> bytes;
  size_t position = 0;
  int64_t clock = 0;
  int reads = 0;
  int micStops = 0;
  bool micStarts = true;
  bool micStalls = false;
  bool shortWrite = false;
  bool renameFails = false;
  bool finalExists = false;
  bool partialExists = false;
} state;

bool stopAfterFirst(void*) { return state.reads > 0; }
bool stopNow(void*) { return true; }
bool keepGoing(void*) { return false; }

CaptureResult capture(const toolkit::recording::StopRequested stop = stopAfterFirst) {
  return captureStickyNote(kTemp, kFinal, 10, stop, nullptr);
}
}  // namespace

FakeStorage Storage;
bool FakeStorage::exists(const char*) const { return state.finalExists; }
HalFile FakeStorage::open(const char* path, const int flags) {
  assert(std::strcmp(path, kTemp) == 0 && (flags & O_EXCL));
  if (state.partialExists) return {false};
  state.partialExists = true;
  return {true};
}
bool FakeStorage::rename(const char*, const char*) {
  if (state.renameFails) return false;
  state.partialExists = false;
  state.finalExists = true;
  return true;
}
bool FakeStorage::remove(const char*) {
  state.partialExists = false;
  return true;
}
size_t HalFile::write(const void* input, const size_t size) {
  if (state.shortWrite && state.position == 44) return 0;
  if (state.position + size > state.bytes.size()) state.bytes.resize(state.position + size);
  std::memcpy(state.bytes.data() + state.position, input, size);
  state.position += size;
  return size;
}
bool HalFile::close() { return true; }
bool HalFile::seekSet(const size_t offset) {
  state.position = offset;
  return true;
}

bool Microphone::begin(const uint32_t rate) {
  assert(rate == 16000);
  return state.micStarts;
}
int Microphone::read(int16_t* samples, const size_t max, uint32_t) {
  ++state.reads;
  if (state.micStalls) return 0;
  assert(max >= 2);
  samples[0] = 0x1234;
  samples[1] = -2;
  return 2;
}
void Microphone::end() { ++state.micStops; }
int64_t esp_timer_get_time() { return state.clock += 10000; }
void delay(uint32_t) {}

int main() {
  assert(capture() == CaptureResult::Saved);
  assert(state.finalExists && !state.partialExists && state.micStops == 1);
  assert(state.bytes.size() == 48 && state.bytes[40] == 4);
  assert(state.bytes[44] == 0x34 && state.bytes[45] == 0x12);
  assert(state.bytes[46] == 0xfe && state.bytes[47] == 0xff);

  state = {};
  assert(capture(stopNow) == CaptureResult::NoAudio);
  assert(!state.finalExists && !state.partialExists && state.micStops == 1);

  state = {};
  state.micStarts = false;
  assert(capture() == CaptureResult::MicError);
  assert(!state.partialExists);

  state = {};
  state.micStalls = true;
  assert(capture(keepGoing) == CaptureResult::MicError);
  assert(!state.partialExists && state.micStops == 1);

  state = {};
  state.shortWrite = true;
  assert(capture() == CaptureResult::StorageError);
  assert(!state.finalExists && !state.partialExists && state.micStops == 1);

  state = {};
  state.renameFails = true;
  assert(capture() == CaptureResult::StorageError);
  assert(!state.finalExists && !state.partialExists);

  state = {};
  state.finalExists = true;
  assert(capture() == CaptureResult::StorageError);
  assert(state.finalExists && !state.partialExists && state.reads == 0);

  state = {};
  state.partialExists = true;
  assert(capture() == CaptureResult::StorageError);
  assert(state.partialExists && state.reads == 0);
}
