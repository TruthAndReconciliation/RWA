#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

inline uint8_t savedProfile[64] = {};
inline size_t savedProfileLength = 0;
struct Preferences {
  bool begin(const char*, bool = false) { return true; }
  void end() {}
  size_t getBytesLength(const char*) { return savedProfileLength; }
  size_t getBytes(const char*, void* out, size_t size) {
    if (size < savedProfileLength) return 0;
    memcpy(out, savedProfile, savedProfileLength);
    return savedProfileLength;
  }
  size_t putBytes(const char*, const void* data, size_t size) {
    if (size > sizeof(savedProfile)) return 0;
    memcpy(savedProfile, data, size);
    savedProfileLength = size;
    return size;
  }
};
