#include "../MB001_Control/ControlLimits.h"
#include <assert.h>

int main() {
  static_assert(MAX_THROTTLE_PERCENT == 25, "Check the initial throttle cap");
  assert(limitedThrottle(0) == 0);
  assert(limitedThrottle(20) == 20);
  assert(limitedThrottle(100) == 25);
}
