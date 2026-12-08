#include "../MB001_Control/SteeringMix.h"
#include <assert.h>

int main() {
  static_assert(MAX_STEERING_DEG == 20, "Final steering limit");
  assert(limitedSteering(0, 0, false) == 0);
  assert(limitedSteering(50, 0, false) == 20);
  assert(limitedSteering(-50, 0, false) == -20);
  assert(limitedSteering(5, 4.6f, true) == 10);
  assert(limitedSteering(-5, -4.6f, true) == -10);
  assert(limitedSteering(18, 10, true) == 20);
  assert(limitedSteering(-18, -10, true) == -20);
  assert(limitedSteering(5, 10, false) == 5);
}
