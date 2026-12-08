#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

inline uint32_t mockMs = 0;
inline uint32_t millis() { return mockMs; }
inline uint32_t micros() { return mockMs * 1000; }
inline void delay(unsigned long ms) { mockMs += ms; }
constexpr int SERIAL_8N1 = 0;
struct TestPort {
  std::string rx, tx;
  void begin(int, int = 0, int = 0, int = 0) {}
  void setRxBufferSize(int) {}
  int available() { return rx.size(); }
  int availableForWrite() { return 128; }
  int read() { char c = rx.front(); rx.erase(0,1); return c; }
  size_t write(const uint8_t* p, size_t n) { tx.append((const char*)p,n); return n; }
  template<class... Args> void printf(const char*, Args...) {}
  void println(const char* s) { tx += s; tx += '\n'; }
};
inline TestPort Serial, Serial1;
