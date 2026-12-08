#include "GamepadInput.h"

static int limit(int value, int low, int high) {
  return value < low ? low : (value > high ? high : value);
}
static int triggerPercent(int value) {
  value = limit(value, 0, 1023);
  // Three-percent dead zone, then continuous scaling to full travel.
  return value <= 30 ? 0 : (value - 30) * 100 / (1023 - 30);
}
static int steeringPercent(int value) {
  value = limit(value, -511, 512);
  if (value >= -50 && value <= 50) return 0;
  if (value < 0) return (value + 50) * 100 / (511 - 50);
  return (value - 50) * 100 / (512 - 50);
}
static Targets mapSample(const GamepadSample& sample) {
  int brake = triggerPercent(sample.brake);
  int throttle = sample.brake > 30 ? 0 : triggerPercent(sample.throttle);
  Targets mapped;
  mapped.throttle = throttle;
  mapped.brake = brake;
  mapped.steering = steeringPercent(sample.steering);
  return mapped;
}

Targets GamepadInput::mappedTargets() const { return mapSample(raw); }

void GamepadInput::connect(BenchController& controller) {
  controller.disarm();
  connected = true; received = false; ready = false;
  reportCount = lastGapMs = maxGapMs = 0;
  raw = GamepadSample();
}
void GamepadInput::disconnect(BenchController& controller) {
  if (connected && received) controller.trip(GAMEPAD_DISCONNECTED);
  else controller.disarm();
  connected = false; received = false; ready = false;
  raw = GamepadSample();
}
void GamepadInput::tick(BenchController& controller, uint32_t now) {
  // Bluepad32 reports may pause while the controls are held unchanged.
  // Keep the last request active only while the controller remains connected.
  if (connected && received && controller.state == ARMED) {
    Targets mapped = mapSample(raw);
    controller.setTargets(mapped.throttle, mapped.brake, mapped.steering, now);
  }
  if (controller.state == FAULT) ready = false;
}
void GamepadInput::report(BenchController& controller, const GamepadSample& sample,
                          uint32_t now) {
  if (!connected) return;
  tick(controller, now);
  if (received) {
    lastGapMs = uint32_t(now - lastReportMs);
    if (lastGapMs > maxGapMs) maxGapMs = lastGapMs;
  }
  ++reportCount;
  received = true; lastReportMs = now; raw = sample;
  if (sample.stop) { controller.trip(USER_STOP); ready = false; return; }
  if (controller.state == FAULT) { ready = false; return; }
  bool neutral = sample.throttle >= 0 && sample.throttle <= 30 &&
                 sample.brake >= 0 && sample.brake <= 30 &&
                 sample.steering >= -50 && sample.steering <= 50;
  ready = neutral && autoArmAllowed && imuReady;
  if (controller.state == DISARMED && ready) controller.arm(now);
  if (controller.state != ARMED) return;
  Targets mapped = mapSample(sample);
  controller.setTargets(mapped.throttle, mapped.brake, mapped.steering, now);
}
