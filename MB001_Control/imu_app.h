#pragma once
#include "bno055.h"

struct IMUData {
  BNO055Vector gravity, acceleration, rates;
  float lean = 0, pitch = 0;
  int gyroCal = 0, accelCal = 0, status = -1, error = -1;
  bool valid = false, zeroed = false;
  uint32_t timestamp = 0;  // millis at last complete read
};

bool setupIMU(bool restoreSavedProfile = true);
bool formatIMUDiagnostics(char* out, size_t capacity);
uint8_t probeIMUAddress(uint8_t address);
void updateIMU();
bool isIMUReady();
bool zeroIMU();
bool saveIMUCalibration();
bool wasIMUCalibrationRestored();
const IMUData& getIMUData();
