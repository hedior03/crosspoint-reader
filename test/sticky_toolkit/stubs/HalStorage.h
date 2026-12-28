#pragma once
#include <cstddef>
#include <cstdint>
#include <fcntl.h>

struct HalFile {
  bool valid;
  explicit operator bool() const { return valid; }
  size_t write(const void*, size_t);
  bool close();
  bool seekSet(size_t);
};
struct FakeStorage {
  bool exists(const char*) const;
  HalFile open(const char*, int);
  bool rename(const char*, const char*);
  bool remove(const char*);
};
extern FakeStorage Storage;
