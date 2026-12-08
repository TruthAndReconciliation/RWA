#include "HardwareProtocol.h"
#include <stdio.h>

namespace {
bool valid(const HardwareCommand& c) {
  return c.angle >= -50 && c.angle <= 50 && c.brake >= 0 && c.brake <= 100 &&
         c.throttle >= 0 && c.throttle <= 100 && c.emergency >= 0 && c.emergency <= 1;
}

bool integer(const char*& p, int& value) {
  bool negative = *p == '-';
  if (negative) ++p;
  if (*p < '0' || *p > '9') return false;
  int n = 0;
  do {
    n = n * 10 + (*p++ - '0');
    if (n > 100) return false;  // no field permits a larger magnitude
  } while (*p >= '0' && *p <= '9');
  value = negative ? -n : n;
  return true;
}
}

bool parseCommand(const char* line, HardwareCommand& command) {
  HardwareCommand c;
  if (!integer(line, c.angle) || *line++ != ',' ||
      !integer(line, c.brake) || *line++ != ',' ||
      !integer(line, c.throttle) || *line++ != ',' ||
      !integer(line, c.emergency) || *line != '\0' || !valid(c)) return false;
  command = c;
  return true;
}

size_t serializeCommand(const HardwareCommand& c, char* out, size_t capacity) {
  if (!valid(c)) return 0;
  int n = snprintf(out, capacity, "%d,%d,%d,%d\n", c.angle, c.brake, c.throttle, c.emergency);
  return n > 0 && size_t(n) < capacity ? size_t(n) : 0;
}
