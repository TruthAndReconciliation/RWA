#include "../MB001_Control/GamepadInput.h"
#include <assert.h>
#include <stdio.h>

int main() {
  BenchController c;
  GamepadInput p;
  GamepadSample s;
  p.connect(c);
  p.setImuReady(true);
  s.throttle = 1023; p.report(c, s, 0);
  assert(c.state == DISARMED && c.target.throttle == 0);
  s.throttle = 0; p.report(c, s, 1); assert(c.state == ARMED);
  assert(p.reportCount == 2 && p.lastGapMs == 1 && p.maxGapMs == 1);
  s.throttle = 1023; s.steering = -511; p.report(c, s, 2);
  assert(c.target.throttle == 100 && c.target.steering == -100);
  s.brake = 1023; s.steering = 512; p.report(c, s, 3);
  assert(c.target.brake == 100 && c.target.throttle == 0 && c.target.steering == 100);
  Targets mapped = p.mappedTargets();
  assert(mapped.brake == 100 && mapped.throttle == 0 && mapped.steering == 100);
  p.tick(c, 503); assert(c.state == DISARMED && c.fault == NO_FAULT);
  assert(c.target.throttle == 0 && c.target.brake == 0 && c.target.steering == 0);
  p.report(c, s, 504);
  assert(p.lastGapMs == 501 && p.maxGapMs == 501);
  assert(c.state == DISARMED); // Held controls cannot rearm after a report gap.
  p.inhibit(); s = GamepadSample(); p.report(c, s, 504);
  assert(c.state == DISARMED); // USB DISARM prevents automatic rearming.
  p.disconnect(c); assert(c.state == FAULT && c.fault == GAMEPAD_DISCONNECTED);
  c.clearFault(); p.connect(c); p.report(c, s, 505);
  assert(c.state == DISARMED); // Reconnect cannot bypass USB DISARM.
  BenchController d;
  GamepadInput q;
  q.connect(d); q.report(d, s, 0); assert(d.state == DISARMED);
  q.setImuReady(true); q.report(d, s, 1); assert(d.state == ARMED);
  s.stop = true; q.report(d, s, 1);
  assert(d.state == FAULT && d.fault == USER_STOP);
  s.stop = false; q.report(d, s, 2); assert(d.state == FAULT);
  q.disconnect(d); d.clearFault(); q.connect(d); q.report(d, s, 3);
  assert(d.state == ARMED);
  q.disconnect(d); assert(d.fault == GAMEPAD_DISCONNECTED);
  puts("PASS: automatic neutral arming, brake priority, X stop, timeout, DISARM, disconnect");
}
