#pragma once
#include <stddef.h>

struct HardwareCommand {
  int angle, brake, throttle, emergency;
};

bool parseCommand(const char* line, HardwareCommand& command);
// Includes LF. Returns the byte count, or zero on invalid input or insufficient space.
size_t serializeCommand(const HardwareCommand& command, char* out, size_t capacity);
