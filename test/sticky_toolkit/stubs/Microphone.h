#pragma once
#include <cstddef>
#include <cstdint>

struct Microphone {
  bool begin(uint32_t);
  int read(int16_t*, size_t, uint32_t);
  void end();
};
