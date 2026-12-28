#pragma once

#include <cassert>
#include <string>

#define FREEINK_DEVICE_STICKY 1
namespace BoardConfig {
struct FakePort {
  std::string input;
  std::string output;
  void begin(unsigned baud) { assert(baud == 115200); }
  bool available() const { return !input.empty(); }
  int read() {
    const auto c = input.front();
    input.erase(0, 1);
    return c;
  }
  void printf(const char*, const char* message) { output = message; }
};
inline FakePort port;
inline FakePort& serialTransport() { return port; }
}  // namespace BoardConfig
