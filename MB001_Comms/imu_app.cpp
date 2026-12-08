#include "imu_app.h"
#include "imu_math.h"
#include <math.h>

namespace {
BNO055 imu;
IMUData data;
bool initialized = false, sampled = false;
uint32_t previousUs = 0;
constexpr uint32_t sampleUs = 10000, staleMs = 50;
float leanZero = 0, pitchZero = 0;

float magnitude(const BNO055Vector& v) {
  return sqrtf(v.x*v.x + v.y*v.y + v.z*v.z);
}

void invalidate() {
  data.valid = data.zeroed = false;
  leanZero = pitchZero = 0;
}
}

bool setupIMU() {
  invalidate();
  sampled = false;
  initialized = Wire.begin(8, 9, 100000);
  if (initialized) {
    Wire.setTimeOut(5);
    initialized = imu.begin();
  }
  previousUs = micros();
  return initialized;
}

const IMUData& getIMUData() {
  if (uint32_t(millis() - data.timestamp) > staleMs) invalidate();
  return data;
}

bool isIMUReady() { return getIMUData().valid; }

void updateIMU() {
  uint32_t now = micros();
  uint32_t elapsed = now - previousUs;
  if (!initialized || elapsed < sampleUs) return;
  previousUs = now;
  IMUData next;
  BNO055CalibrationStatus cal;
  BNO055SystemCodes health;
  if (!imu.getGravity(next.gravity) || !imu.getLinearAcceleration(next.acceleration) ||
      !imu.getAngularVelocity(next.rates) || !imu.getCalibrationStatus(cal) ||
      !imu.getSystemCodes(health)) {
    invalidate();
    sampled = false;
    return;
  }
  if (elapsed > staleMs * 1000) invalidate();
  next.timestamp = millis();
  next.gyroCal = cal.getGyroscopeCalibrationStatus();
  next.accelCal = cal.getAccelerometerCalibrationStatus();
  next.status = health.getStatus();
  next.error = health.getError();
  float g = magnitude(next.gravity);
  next.valid = sampled && elapsed <= staleMs * 1000 && g > 8 && g < 11 &&
               next.gyroCal == 3 && next.accelCal == 3 && next.status == 5 && next.error == 0;
  next.zeroed = data.zeroed;
  next.lean = bench::wrap(bench::lean(next.gravity.y, next.gravity.z) - leanZero);
  next.pitch = bench::wrap(bench::pitch(next.gravity.x, next.gravity.y, next.gravity.z) - pitchZero);
  data = next;
  sampled = true;
}

bool zeroIMU() {
  if (!isIMUReady() || magnitude(data.rates) >= 2 || magnitude(data.acceleration) >= .3f)
    return false;
  leanZero = bench::lean(data.gravity.y, data.gravity.z);
  pitchZero = bench::pitch(data.gravity.x, data.gravity.y, data.gravity.z);
  data.lean = data.pitch = 0;
  data.zeroed = true;
  return true;
}
