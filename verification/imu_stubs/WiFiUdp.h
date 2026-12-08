#pragma once
#include "WiFi.h"
#include <deque>

namespace network {
struct Datagram {
  std::string data;
  uint32_t ip;
  uint16_t port;
};
inline std::deque<Datagram> incoming;
inline Datagram lastReply;
inline void send(const std::string& data, uint32_t ip = 1, uint16_t port = 2000) {
  incoming.push_back({data, ip, port});
}
}

class WiFiUDP {
 public:
  bool begin(uint16_t) { return true; }
  void stop() { flush(); }
  int parsePacket() {
    if (pending || network::incoming.empty()) return 0;
    current = network::incoming.front();
    network::incoming.pop_front();
    pending = true;
    return current.data.size();
  }
  IPAddress remoteIP() const { return current.ip; }
  uint16_t remotePort() const { return current.port; }
  int read(uint8_t* out, size_t capacity) {
    size_t n = current.data.copy((char*)out, capacity);
    pending = false;
    return n;
  }
  void flush() { pending = false; }
  void beginPacket(IPAddress ip, uint16_t port) { output = {"",ip,port}; }
  void print(const char* s) { output.data += s; }
  void print(char c) { output.data += c; }
  void endPacket() { network::lastReply = output; }

 private:
  bool pending = false;
  network::Datagram current{}, output{};
};
