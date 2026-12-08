#pragma once
#include "PidTuning.h"
#include <math.h>

inline int limitedSteering(int stickDeg, float pidCorrectionDeg, bool pidActive) {
  int correction = pidActive ? int(roundf(PID_STEERING_SIGN * pidCorrectionDeg)) : 0;
  int combined = stickDeg + correction;
  if (combined < -MAX_STEERING_DEG) return -MAX_STEERING_DEG;
  if (combined > MAX_STEERING_DEG) return MAX_STEERING_DEG;
  return combined;
}
