#pragma once
#include "Arduino.h"

constexpr int WIFI_STA = 1;
constexpr int WL_CONNECTED = 3;

struct IPAddress {
  IPAddress(uint32_t address = 0) : value(address) {}
  operator uint32_t() const { return value; }
  std::string toString() const { return std::to_string(value); }
  uint32_t value;
};

struct TestWiFi {
  void mode(int) {}
  void setHostname(const char*) {}
  void setAutoReconnect(bool) {}
  void begin(const char*, const char*) {}
  int status() const { return WL_CONNECTED; }
  IPAddress localIP() const { return IPAddress(42); }
  int RSSI() const { return -50; }
};
inline TestWiFi WiFi;
