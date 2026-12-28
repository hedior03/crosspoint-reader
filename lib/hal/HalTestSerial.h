#pragma once

#include <BoardConfig.h>

#if FREEINK_DEVICE_STICKY && defined(CROSSPOINT_SERIAL_TEST_HOOKS)
#include <cstddef>

// Sticky's physical USB bridge is separate from the native CDC console.
namespace HalTestSerial {
inline void begin() { BoardConfig::serialTransport().begin(115200); }

// Bound work per loop and discard the whole line on overflow or binary input.
inline const char* readLine() {
  static char buffer[32];
  static size_t used = 0;
  auto& port = BoardConfig::serialTransport();
  for (size_t i = 0; i < sizeof(buffer) && port.available(); ++i) {
    const int c = port.read();
    if (c < 0) break;
    if (c == '\n') {
      if (used && used < sizeof(buffer) && buffer[used - 1] == '\r') --used;
      buffer[used < sizeof(buffer) ? used : 0] = '\0';
      used = 0;
      return buffer;
    }
    if (used >= sizeof(buffer) - 1 || (c < ' ' && c != '\r') || c > '~') {
      used = sizeof(buffer);
    } else {
      buffer[used++] = static_cast<char>(c);
    }
  }
  return nullptr;
}

inline void reply(const char* message) { BoardConfig::serialTransport().printf("2048 %s\n", message); }
}  // namespace HalTestSerial
#endif
