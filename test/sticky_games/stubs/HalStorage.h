#pragma once

#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct HalFile {
  std::vector<uint8_t>* bytes = nullptr;
  bool failClose = false;
  bool shortWrite = false;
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
  bool failClose = false;
  bool shortWrite = false;
  bool ensureDirectoryExists(const char*) { return true; }
  bool exists(const char* path) const { return files.count(path); }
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
