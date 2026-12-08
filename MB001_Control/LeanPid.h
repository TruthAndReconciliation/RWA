#pragma once
#include <stdint.h>

struct LeanPidGains {
  float kp;
  float ki;
  float kd;
  float maxCorrectionDeg;
  float maxIntegralDeg;
};

// Computes a proposed steering correction in degrees. It does not drive A.
class LeanPid {
 public:
  explicit LeanPid(LeanPidGains gains) : gains_(gains) {}
  void reset();
  bool update(float targetLeanDeg, float leanDeg, float leanRateDegPerSec,
              uint32_t sampleMs);
  float errorDeg() const { return error_; }
  float pDeg() const { return p_; }
  float iDeg() const { return integral_; }
  float dDeg() const { return d_; }
  float correctionDeg() const { return correction_; }
  bool hasSample() const { return sampled_; }

 private:
  LeanPidGains gains_;
  bool sampled_ = false;
  uint32_t previousSampleMs_ = 0;
  float error_ = 0, p_ = 0, integral_ = 0, d_ = 0, correction_ = 0;
};
