#pragma once

#include <fcntl.h>

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct HalFile {
  std::vector<uint8_t>* bytes = nullptr;
  bool failClose = false;
  bool shortWrite = false;
  explicit operator bool() const { return bytes != nullptr; }
  uint64_t fileSize64() const { return bytes->size(); }
  int read(void* out, size_t n) {
    if (n > bytes->size()) return -1;
    std::memcpy(out, bytes->data(), n);
    return static_cast<int>(n);
  }
  size_t write(const void* data, size_t n) {
    auto* src = static_cast<const uint8_t*>(data);
    bytes->assign(src, src + n - shortWrite);
    return bytes->size();
  }
  bool close() { return !failClose; }
};

struct FakeStorage {
  std::map<std::string, std::vector<uint8_t>> files;
  bool failRead = false;
  bool failExists = false;
  bool failClose = false;
  bool shortWrite = false;
  bool ensureDirectoryExists(const char*) { return true; }
  bool exists(const char* path) const { return !failExists && files.count(path); }
  HalFile open(const char* path, int flags) {
    if (files.count(path)) {
      if ((flags & O_CREAT) && (flags & O_EXCL)) return {};
      if (flags & O_TRUNC) files[path].clear();
    } else if (!(flags & O_CREAT)) {
      return {};
    }
    return {&files[path], failClose, shortWrite};
  }
  bool openFileForRead(const char*, const char* path, HalFile& file) {
    file.bytes = &files.at(path);
    return !failRead;
  }
  bool openFileForWrite(const char*, const char* path, HalFile& file) {
    file = {&files[path], failClose, shortWrite};
    return true;
  }
};
inline FakeStorage Storage;
