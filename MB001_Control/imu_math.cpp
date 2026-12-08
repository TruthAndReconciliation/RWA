#include "imu_math.h"
#include <cmath>

namespace bench {
namespace {
constexpr double RAD_TO_DEGREES = 57.29577951308232;
}

double wrap(double degrees) {
  while (degrees > 180.0) degrees -= 360.0;
  while (degrees <= -180.0) degrees += 360.0;
  return degrees;
}

double lean(double gy, double gz) {
  return std::atan2(gy, gz) * RAD_TO_DEGREES;
}

double pitch(double gx, double gy, double gz) {
  return std::atan2(-gx, std::hypot(gy, gz)) * RAD_TO_DEGREES;
}

}
