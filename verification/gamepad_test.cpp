#include "../MB001_Control/GamepadInput.h"
#include <assert.h>
#include <stdio.h>

int main() {
  BenchController c;
  GamepadInput p;
  GamepadSample s;
  p.connect(c);
  s.enable = true; p.report(c, s, 0); assert(c.state == DISARMED);
  s.enable = false; p.report(c, s, 1); assert(p.ready);
  s.throttle = 500; s.enable = true; p.report(c, s, 2); assert(c.state == DISARMED);
  s.enable = false; s.throttle = 0; p.report(c, s, 3);
  s.enable = true; p.report(c, s, 4); assert(c.state == ARMED);
  s.throttle = 1023; s.steering = -511; p.report(c, s, 5);
  assert(c.target.throttle == 100 && c.target.steering == -100);
  s.brake = 1023; s.steering = 512; p.report(c, s, 6);
  assert(c.target.brake == 100 && c.target.throttle == 0 && c.target.steering == 100);
  Targets mapped = p.mappedTargets();
  assert(mapped.brake == 100 && mapped.throttle == 0 && mapped.steering == 100);
  s.enable = false; p.report(c, s, 7); assert(c.state == ARMED);
  s.enable = true; p.report(c, s, 8); assert(c.state == DISARMED);
  assert(c.target.throttle == 0 && c.target.brake == 0 && c.target.steering == 0);
  p.report(c, s, 9); assert(c.state == DISARMED);
  s.enable = false; s.brake = 0; s.throttle = 0; s.steering = 0; p.report(c, s, 10);
  s.enable = true; p.report(c, s, 11); assert(c.state == ARMED);
  p.tick(c, 511); assert(c.state == FAULT && c.fault == GAMEPAD_TIMEOUT);
  c.clearFault(); p.inhibit(); p.report(c, s, 512); assert(c.state == DISARMED);
  s.enable = false; p.report(c, s, 513);
  s.enable = true; p.report(c, s, 514); assert(c.state == ARMED);
  s.stop = true; p.report(c, s, 515); assert(c.fault == USER_STOP);
  p.disconnect(c); c.clearFault(); p.connect(c);
  s = GamepadSample(); p.report(c, s, 516);
  s.enable = true; p.report(c, s, 517); assert(c.state == ARMED);
  p.disconnect(c); assert(c.fault == GAMEPAD_DISCONNECTED);
  puts("PASS: X toggle, neutral arm gate, brake priority, stop, timeout, disconnect");
}
