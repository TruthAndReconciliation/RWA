#include "../MB001_Control/imu_app.h"
#include "imu_stubs/Preferences.h"
#include <Wire.h>
#include <cassert>
#include <cstdio>
#include <cstring>

static void sample() {
  mockMs += 10;
  updateIMU();
}

int main() {
  Wire.regs[0] = 0xa0;
  Wire.regs[1] = 0xfb;
  Wire.regs[2] = 0x32;
  Wire.regs[3] = 0x0f;
  Wire.regs[0x35] = 0x30; // Gyro 3, accelerometer 0.
  Wire.regs[0x39] = 5;
  Wire.regs[0x32] = 0xd5;
  Wire.regs[0x33] = 3;
  assert(setupIMU());
  assert(Wire.timeoutMs == 50);
  assert(probeIMUAddress(0x28) == 0);
  assert(!wasIMUCalibrationRestored());
  assert(!saveIMUCalibration());
  sample(); sample();
  assert(isIMUReady());
  assert(getIMUData().gyroCal == 3 && getIMUData().accelCal == 0);
  assert(zeroIMU()); // Upright reference does not require accel calibration 3/3.
  assert(getIMUData().zeroed);
  assert(!saveIMUCalibration());
  Wire.regs[0x35] = 0x3c;
  sample();
  assert(isIMUReady() && getIMUData().accelCal == 3);
  for (int i=0; i<22; ++i) Wire.regs[0x55+i] = i+1;
  assert(saveIMUCalibration());
  assert(savedProfileLength == 32);
  memset(Wire.regs+0x55, 0, 22);
  assert(setupIMU());
  assert(wasIMUCalibrationRestored());
  for (int i=0; i<22; ++i) assert(Wire.regs[0x55+i] == i+1);
  char diagnostics[180];
  assert(formatIMUDiagnostics(diagnostics, sizeof(diagnostics)));
  assert(strstr(diagnostics, "mode=0x08") != nullptr);
  assert(setupIMU(false));
  assert(!wasIMUCalibrationRestored());
  assert(savedProfileLength == 32);
  savedProfile[12] ^= 1;
  assert(setupIMU());
  assert(!wasIMUCalibrationRestored());
  puts("PASS calibration save, restore, and damaged profile rejection");
}
