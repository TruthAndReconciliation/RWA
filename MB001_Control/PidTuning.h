#pragma once
#include "LeanPid.h"

// Initial PID steering gains. These are unverified on the motorcycle.
// Units: Kp = steering deg / lean deg; Ki = steering deg / (lean deg * s);
// Kd = steering deg / (lean deg / s). Output is limited to +/-10 steering deg.
constexpr LeanPidGains PID_GAINS = {0.5f, 0.02f, 0.1f, 10.0f, 5.0f};

// Verify this sign with the motorcycle supported before powering steering.
// Change to -1 if the correction moves the steering in the wrong direction.
constexpr int PID_STEERING_SIGN = 1;

// Final A limit applies to the Xbox request plus PID correction.
constexpr int MAX_STEERING_DEG = 20;
