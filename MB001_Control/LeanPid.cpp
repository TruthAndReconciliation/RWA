#include "LeanPid.h"
#include <math.h>

namespace {
float clamp(float value, float low, float high) {
  return value < low ? low : (value > high ? high : value);
}
}

void LeanPid::reset() {
  sampled_ = false;
  previousSampleMs_ = 0;
  error_ = p_ = integral_ = d_ = correction_ = 0;
}

bool LeanPid::update(float targetLeanDeg, float leanDeg,
                     float leanRateDegPerSec, uint32_t sampleMs) {
  if (!isfinite(targetLeanDeg) || !isfinite(leanDeg) ||
      !isfinite(leanRateDegPerSec)) {
    reset();
    return false;
  }
  if (sampled_ && sampleMs == previousSampleMs_) return false;
  uint32_t elapsedMs = sampled_ ? uint32_t(sampleMs - previousSampleMs_) : 0;
  if (elapsedMs > 100) integral_ = 0; // Do not integrate across a missing sample.
  error_ = targetLeanDeg - leanDeg;
  p_ = gains_.kp * error_;
  d_ = -gains_.kd * leanRateDegPerSec; // Derivative on measurement avoids target kick.
  if (sampled_ && elapsedMs <= 100) {
    float candidate = clamp(integral_ + gains_.ki * error_ * (elapsedMs / 1000.0f),
                            -gains_.maxIntegralDeg, gains_.maxIntegralDeg);
    float proposed = p_ + candidate + d_;
    if ((proposed <= gains_.maxCorrectionDeg || error_ < 0) &&
        (proposed >= -gains_.maxCorrectionDeg || error_ > 0)) integral_ = candidate;
  }
  correction_ = clamp(p_ + integral_ + d_,
                      -gains_.maxCorrectionDeg, gains_.maxCorrectionDeg);
  previousSampleMs_ = sampleMs;
  sampled_ = true;
  return true;
}
