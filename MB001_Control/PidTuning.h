#pragma once
#include "LeanPid.h"

// Bench telemetry defaults. These gains are unverified on the motorcycle.
// Units: Kp = steering deg / lean deg; Ki = steering deg / (lean deg * s);
// Kd = steering deg / (lean deg / s). Output is limited to +/-10 steering deg.
constexpr LeanPidGains PID_GAINS = {0.5f, 0.02f, 0.1f, 10.0f, 5.0f};
