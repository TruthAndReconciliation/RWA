#pragma once
#include "PidTuning.h"
#include <math.h>

// Map the full stick request (-100..100) to the allowed angle.
inline int scaledStickAngle(int stickPercent) {
  if (stickPercent < -100) stickPercent = -100;
  if (stickPercent > 100) stickPercent = 100;
  return int(roundf(stickPercent * MAX_STEERING_DEG / 100.0f));
}

inline int limitedSteering(int stickDeg, float pidCorrectionDeg, bool pidActive) {
  int correction = pidActive ? int(roundf(PID_STEERING_SIGN * pidCorrectionDeg)) : 0;
  int combined = stickDeg + correction;
  if (combined < -MAX_STEERING_DEG) return -MAX_STEERING_DEG;
  if (combined > MAX_STEERING_DEG) return MAX_STEERING_DEG;
  return combined;
}
