#include "../MB001_Control/LeanPid.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static bool near(float a, float b) { return fabsf(a - b) < 0.001f; }

int main() {
  LeanPid pid({1.0f, 1.0f, 0.5f, 10.0f, 3.0f});
  assert(pid.update(0, 2, 1, 100));
  assert(near(pid.pDeg(), -2) && near(pid.dDeg(), -0.5f));
  assert(near(pid.correctionDeg(), -2.5f));
  assert(!pid.update(0, 2, 1, 100)); // One integration per IMU sample.
  assert(pid.update(0, 2, 1, 200));
  assert(near(pid.iDeg(), -0.2f) && near(pid.correctionDeg(), -2.7f));
  assert(pid.update(0, 50, 0, 300));
  assert(near(pid.correctionDeg(), -10)); // Output clamp and anti-windup.
  assert(near(pid.iDeg(), -0.2f));
  assert(pid.update(0, 0, 0, 500));
  assert(near(pid.iDeg(), 0)); // Missing sample clears accumulated error.
  assert(!pid.update(0, NAN, 0, 510));
  assert(!pid.hasSample() && near(pid.correctionDeg(), 0));
  assert(pid.update(0, -2, 0, UINT32_MAX - 5));
  assert(pid.update(0, -2, 0, 4)); // millis rollover.
  assert(near(pid.iDeg(), 0.02f));
  puts("PASS: lean PID terms, sample timing, output cap, anti-windup, reset, rollover");
}
