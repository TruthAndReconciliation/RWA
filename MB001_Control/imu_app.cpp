#include "imu_app.h"
#include "imu_math.h"
#include <math.h>
#include <Preferences.h>

namespace {
BNO055 imu;
IMUData data;
bool initialized = false, sampled = false, profileRestored = false, busStarted = false;
uint32_t previousUs = 0;
constexpr uint32_t sampleUs = 10000, staleMs = 50;
float leanZero = 0, pitchZero = 0;
struct SavedCalibration {
  uint32_t magic;
  uint8_t profile[BNO055::CALIBRATION_PROFILE_SIZE];
  uint32_t checksum;
};
constexpr uint32_t calibrationMagic = 0x424E4F31;

uint32_t checksum(const uint8_t* bytes, size_t count) {
  uint32_t hash = 2166136261u;
  for (size_t i = 0; i < count; ++i) hash = (hash ^ bytes[i]) * 16777619u;
  return hash;
}

bool restoreCalibration() {
  Preferences preferences;
  if (!preferences.begin("bno055", true)) return false;
  SavedCalibration saved{};
  size_t length = preferences.getBytesLength("profile");
  size_t read = length == sizeof(saved)
      ? preferences.getBytes("profile", &saved, sizeof(saved)) : 0;
  preferences.end();
  return read == sizeof(saved) && saved.magic == calibrationMagic &&
         saved.checksum == checksum(saved.profile, sizeof(saved.profile)) &&
         imu.writeCalibrationProfile(saved.profile);
}


float magnitude(const BNO055Vector& v) {
  return sqrtf(v.x*v.x + v.y*v.y + v.z*v.z);
}

void invalidate() {
  data.valid = data.zeroed = false;
  leanZero = pitchZero = 0;
}
}

bool setupIMU(bool restoreSavedProfile) {
  invalidate();
  sampled = false;
  profileRestored = false;
  if (!busStarted) busStarted = Wire.begin(8, 9, 100000);
  initialized = busStarted;
  if (initialized) {
    Wire.setTimeOut(50);
    initialized = imu.begin();
    if (initialized && restoreSavedProfile) profileRestored = restoreCalibration();
  }
  previousUs = micros();
  return initialized;
}

bool formatIMUDiagnostics(char* out, size_t capacity) {
  uint8_t chip = 0, mode = 0, power = 0, clock = 0, trigger = 0, selfTest = 0;
  BNO055SystemCodes codes;
  if (!busStarted ||
      !imu.getDiagnostics(chip, mode, power, clock, trigger, selfTest) ||
      !imu.getSystemCodes(codes)) return false;
  snprintf(out, capacity,
           "IMU_DIAG chip=0x%02x mode=0x%02x power=0x%02x clock=0x%02x trigger=0x%02x selftest=0x%02x status=%d error=%d restored=%d",
           chip, mode, power, clock, trigger, selfTest,
           codes.getStatus(), codes.getError(), profileRestored);
  return true;
}

uint8_t probeIMUAddress(uint8_t address) {
  if (!busStarted) return 0xff;
  Wire.beginTransmission(address);
  return Wire.endTransmission();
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
               next.gyroCal == 3 && next.status == 5 && next.error == 0;
  next.zeroed = data.zeroed;
  next.lean = bench::wrap(bench::lean(next.gravity.y, next.gravity.z) - leanZero);
  next.pitch = bench::wrap(bench::pitch(next.gravity.x, next.gravity.y, next.gravity.z) - pitchZero);
  data = next;
  sampled = true;
}

bool zeroIMU() {
  if (!isIMUReady() || data.accelCal != 3 || magnitude(data.rates) >= 2 ||
      magnitude(data.acceleration) >= .3f)
    return false;
  leanZero = bench::lean(data.gravity.y, data.gravity.z);
  pitchZero = bench::pitch(data.gravity.x, data.gravity.y, data.gravity.z);
  data.lean = data.pitch = 0;
  data.zeroed = true;
  return true;
}

bool wasIMUCalibrationRestored() { return profileRestored; }

bool saveIMUCalibration() {
  if (!initialized || !isIMUReady() || data.accelCal != 3 || magnitude(data.rates) >= 2 ||
      magnitude(data.acceleration) >= .3f) return false;
  SavedCalibration saved{};
  saved.magic = calibrationMagic;
  invalidate();
  sampled = false;
  bool readOK = imu.readCalibrationProfile(saved.profile);
  previousUs = micros();
  if (!readOK) return false;
  saved.checksum = checksum(saved.profile, sizeof(saved.profile));
  Preferences preferences;
  if (!preferences.begin("bno055", false)) return false;
  size_t written = preferences.putBytes("profile", &saved, sizeof(saved));
  preferences.end();
  return written == sizeof(saved);
}
