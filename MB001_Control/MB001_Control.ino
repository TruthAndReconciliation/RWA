/*
  MB001 control board. ESP32-S3-N16R8. USB uploads only.
  Fresh neutral Xbox input automatically arms BENCH logic. No motor outputs.
  Targets are requests, NOT measured/applied motor positions.
  Defaults: throttle 0%, brake 0% (released), steering 0 (-100..100 units).
  STOP/timeout reset stored requests; they are NOT a physical brake or
  emergency stop. The team must design hardware stopping behavior.
  Serial Monitor: 115200 baud, Newline or Both NL & CR.

  USB accepts diagnostics. Serial1 sends A,B,T,E to the separate actuator board.
*/
#include "Controller.h"
#include "Protocol.h"
#include "PinAssignments.h"
#include "XboxBle.h"
#include "imu_app.h"
#include "HardwareProtocol.h"
#include "ControlLimits.h"
#include "LeanPid.h"
#include "PidTuning.h"
#include "SteeringMix.h"
#include "FeatureConfig.h"
#include <esp_system.h>
#include <math.h>

const char FIRMWARE_VERSION[] = "0.8.2-proportional-bench";
const uint32_t FRAME_TIMEOUT_MS = 250;
const uint32_t TELEMETRY_INTERVAL_MS = 250;
const uint32_t LINK_BAUD = 115200;
BenchController controller;
GamepadInput gamepad;
LeanPid leanPid(PID_GAINS);
uint32_t rejectedCommands = 0;
uint32_t frameErrors = 0;
uint32_t lastPacketMs = 0, packetCount = 0;
HardwareCommand lastPacket{};
bool packetSent = false, emergencyLatched = false, lastZeroButton = false;
const uint32_t PACKET_INTERVAL_MS = 20;

bool pidActive() {
  const IMUData& imu = getIMUData();
  return ENABLE_PID && ENABLE_IMU && controller.state == ARMED && imu.valid && imu.zeroed && leanPid.hasSample();
}

bool zeroForControl() {
  if (!zeroIMU()) return false;
  leanPid.reset();
  return true;
}

void sendHardwareCommand(uint32_t now) {
  if (controller.state == FAULT) emergencyLatched = true;
  if ((!gamepad.connected && !emergencyLatched) ||
      uint32_t(now - lastPacketMs) < PACKET_INTERVAL_MS) return;

  HardwareCommand command{};
  if (emergencyLatched) command.emergency = 1;
  else if (gamepad.connected && gamepad.received && controller.state == ARMED &&
           (!ENABLE_IMU || isIMUReady())) {
    command.angle = limitedSteering(scaledStickAngle(controller.target.steering),
                                    leanPid.correctionDeg(), pidActive());
    command.brake = controller.target.brake > 0 ? 1 : 0;
    command.throttle = scaledThrottle(controller.target.throttle);
  }
  char packet[20];
  size_t length = serializeCommand(command, packet, sizeof(packet));
  if (length && Serial1.availableForWrite() >= int(length)) {
    Serial1.write((const uint8_t*)packet, length);
    lastPacket = command;
    packetSent = true;
    lastPacketMs = now;
    ++packetCount;
  }
}

// USB command input with bounded line framing and optional telemetry.
struct CommandPort {
  Stream* stream;                // USB Serial
  char buffer[96] = {};          // current line being received
  size_t length = 0;             // characters in buffer so far
  bool discard = false;          // throwing away a bad line until the next '\n'
  uint32_t lastByteMs = 0;       // for the partial-line timeout
  bool telemetry = false;        // TELEMETRY 1 sent on this port?
  uint32_t lastTelemetryMs = 0;
  uint32_t commands = 0;         // complete lines received (shown in HEALTH)
  explicit CommandPort(Stream* s) : stream(s) {}
};
void processCommand(CommandPort& port, char* line);
void rejectFrame(CommandPort& port);
void readPort(CommandPort& port);
void sendTelemetry(CommandPort& port, uint32_t now);
CommandPort usbPort(&Serial);

void printStatus(Print& out) {
  const IMUData& imu = getIMUData();
  out.printf("STATUS version=%s mode=BENCH state=%s fault=%s uptime_ms=%lu "
             "requested_throttle=%d requested_brake=%d requested_steering=%d "
             "outputs_applied=0 throttle_limit=%d steering_limit=%d imu_enabled=%d pid_enabled=%d imu_valid=%d imu_zeroed=%d imu_profile_restored=%d lean=%.2f pitch=%.2f\n",
             FIRMWARE_VERSION, stateName(controller.state), faultName(controller.fault),
             (unsigned long)millis(), controller.target.throttle,
             controller.target.brake, controller.target.steering,
             MAX_THROTTLE_PERCENT, MAX_STEERING_DEG, ENABLE_IMU, ENABLE_PID, imu.valid, imu.zeroed, wasIMUCalibrationRestored(), imu.valid ? imu.lean : NAN, imu.valid ? imu.pitch : NAN);
  out.printf("PACKET valid=%d a=%d b=%d t=%d e=%d sent=%lu last_ms=%lu\n",
             packetSent, lastPacket.angle, lastPacket.brake, lastPacket.throttle,
             lastPacket.emergency, (unsigned long)packetCount, (unsigned long)lastPacketMs);
  out.printf("IMU gravity=%.3f,%.3f,%.3f linear=%.3f,%.3f,%.3f gyro=%.3f,%.3f,%.3f gyro_cal=%d accel_cal=%d status=%d error=%d sample_ms=%lu\n",
             imu.gravity.x, imu.gravity.y, imu.gravity.z,
             imu.acceleration.x, imu.acceleration.y, imu.acceleration.z,
             imu.rates.x, imu.rates.y, imu.rates.z,
             imu.gyroCal, imu.accelCal, imu.status, imu.error, (unsigned long)imu.timestamp);
  Targets mapped = gamepad.mappedTargets();
  out.printf("GAMEPAD connected=%d ready=%d fresh=%d report_age_ms=%lu last_gap_ms=%lu max_gap_ms=%lu reports=%lu raw_rt=%d raw_lt=%d raw_x=%d x=%d mapped_angle=%d mapped_brake=%d mapped_throttle=%d\n",
             gamepad.connected, gamepad.ready,
             gamepad.received && uint32_t(millis()-gamepad.lastReportMs) < GamepadInput::TIMEOUT_MS,
             (unsigned long)(gamepad.received ? uint32_t(millis()-gamepad.lastReportMs) : 0),
             (unsigned long)gamepad.lastGapMs, (unsigned long)gamepad.maxGapMs,
             (unsigned long)gamepad.reportCount,
             gamepad.raw.throttle, gamepad.raw.brake, gamepad.raw.steering,
             gamepad.raw.stop,
             scaledStickAngle(mapped.steering), mapped.brake, scaledThrottle(mapped.throttle));
  int candidate = limitedSteering(scaledStickAngle(mapped.steering), leanPid.correctionDeg(), pidActive());
  out.printf("PID available=%d applied=%d reference_zeroed=%d sign=%d target_lean=0.00 lean=%.2f gyro_x=%.2f kp=%.3f ki=%.3f kd=%.3f error=%.2f p=%.2f i=%.2f d=%.2f correction=%.2f candidate_a=%d\n",
             imu.valid && leanPid.hasSample(), pidActive(), imu.zeroed,
             PID_STEERING_SIGN,
             imu.valid ? imu.lean : NAN, imu.valid ? imu.rates.x : NAN,
             PID_GAINS.kp, PID_GAINS.ki, PID_GAINS.kd,
             leanPid.errorDeg(), leanPid.pDeg(), leanPid.iDeg(), leanPid.dDeg(),
             leanPid.correctionDeg(), candidate);
}
void printHealth(Print& out) {
  out.printf("HEALTH heap_free=%lu heap_min=%lu psram_total=%lu psram_free=%lu "
             "flash_bytes=%lu reset_reason=%d rejected=%lu frame_errors=%lu faults=%lu\n",
             (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getMinFreeHeap(),
             (unsigned long)ESP.getPsramSize(), (unsigned long)ESP.getFreePsram(),
             (unsigned long)ESP.getFlashChipSize(), (int)esp_reset_reason(),
             (unsigned long)rejectedCommands, (unsigned long)frameErrors,
             (unsigned long)controller.faultCount);
  out.println("HEALTH motors=NOT_IMPLEMENTED hardware_outputs=DISABLED");
  char bluetooth[128];
  formatXboxHealth(bluetooth, sizeof(bluetooth));
  out.println(bluetooth);
  out.printf("LINK tx=%d rx=%d baud=%lu usb_commands=%lu packets=%lu\n",
             Pins::LINK_TX, Pins::LINK_RX, (unsigned long)LINK_BAUD,
             (unsigned long)usbPort.commands, (unsigned long)packetCount);
  out.printf("PINS reserved_only=1 throttle_step=%d throttle_dir=%d throttle_en=%d "
             "brake_step=%d brake_dir=%d brake_en=%d "
             "steering_step=%d steering_dir=%d steering_en=%d imu_sda=%d imu_scl=%d\n",
             Pins::THROTTLE_STEP, Pins::THROTTLE_DIR, Pins::THROTTLE_ENABLE,
             Pins::BRAKE_STEP, Pins::BRAKE_DIR, Pins::BRAKE_ENABLE,
             Pins::STEERING_STEP, Pins::STEERING_DIR, Pins::STEERING_ENABLE,
             Pins::IMU_SDA, Pins::IMU_SCL);
}
void reject(Print& out, const char* reason) {
  rejectedCommands++;
  out.print("ERR "); out.println(reason);
}
void processCommand(CommandPort& port, char* line) {
  Print& out = *port.stream; // replies go back where the command came from
  Command command;
  if (!ENABLE_IMU && strncmp(line, "IMU_", 4) == 0) {
    out.println("ERR IMU_DISABLED_IN_FEATURE_CONFIG");
    return;
  }
  if (strcmp(line, "IMU_DIAG") == 0) {
    char diagnostic[180];
    if (controller.state != DISARMED) out.println("ERR DISARM_BEFORE_IMU_DIAG");
    else if (formatIMUDiagnostics(diagnostic, sizeof(diagnostic))) out.println(diagnostic);
    else out.println("ERR IMU_DIAG_READ_FAILED");
    return;
  }
  if (strcmp(line, "IMU_RETRY_RAW") == 0) {
    if (controller.state != DISARMED) out.println("ERR DISARM_BEFORE_IMU_RETRY");
    else out.println(setupIMU(false) ? "OK IMU_RETRY_RAW" : "ERR IMU_INIT_FAILED");
    return;
  }
  if (strcmp(line, "IMU_PROBE") == 0) {
    if (controller.state != DISARMED) out.println("ERR DISARM_BEFORE_IMU_PROBE");
    else out.printf("IMU_PROBE addr28=%u addr29=%u (0=detected)\n",
                    probeIMUAddress(0x28), probeIMUAddress(0x29));
    return;
  }
  if (strcmp(line, "IMU_RETRY") == 0) {
    if (controller.state != DISARMED) out.println("ERR DISARM_BEFORE_IMU_RETRY");
    else out.println(setupIMU() ? "OK IMU_RETRY" : "ERR IMU_INIT_FAILED");
    return;
  }
  if (strcmp(line, "IMU_SAVE") == 0) {
    if (controller.state != DISARMED) out.println("ERR DISARM_BEFORE_IMU_SAVE");
    else out.println(saveIMUCalibration() ? "OK IMU_SAVE" : "ERR IMU_NOT_CALIBRATED_OR_SAVE_FAILED");
    return;
  }
  if (strcmp(line, "IMU_ZERO") == 0) {
    out.println(zeroForControl() ? "OK IMU_ZERO" : "ERR IMU_INVALID_OR_MOVING");
    return;
  }
  if (!parseCommand(line, command)) { reject(out, "SYNTAX"); return; }
  uint32_t now = millis();
  controller.tick(now);
  // USB supports diagnostics and stop/recovery; Xbox owns movement.
  const char* error = nullptr;
  switch (command.kind) {
    case CMD_HELP:
      out.println("HELP VERSION PING STATUS HEALTH IMU_DIAG IMU_PROBE IMU_RETRY IMU_RETRY_RAW IMU_ZERO IMU_SAVE DISARM STOP CLEAR_FAULT TELEMETRY 0|1");
      out.println("XBOX: RT throttle, LT brake priority, left stick steer, X emergency stop.");
      out.println("Fresh neutral stick and triggers arm automatically. Motor outputs DISABLED.");
      return;
    case CMD_VERSION: out.println(FIRMWARE_VERSION); return;
    case CMD_PING: out.println("PONG"); return;
    case CMD_STATUS: printStatus(out); return;
    case CMD_HEALTH: printHealth(out); return;
    case CMD_DISARM: controller.disarm(); gamepad.inhibit(); break;
    case CMD_STOP: controller.trip(USER_STOP); gamepad.inhibit(); break;
    case CMD_CLEAR_FAULT:
      if (controller.state != FAULT) error = "NO_LATCHED_FAULT";
      else if (emergencyLatched) error = "HARDWARE_RESET_REQUIRED";
      else { controller.clearFault(); gamepad.inhibit(); }
      break;
    case CMD_TELEMETRY:
      if (command.value < 0 || command.value > 1) error = "TELEMETRY_EXPECTS_0_OR_1";
      else port.telemetry = command.value == 1; // only for this port
      break;
    default: error = "UNKNOWN_COMMAND";
  }
  if (error) reject(out, error);
  else out.println("OK");
}
void rejectFrame(CommandPort& port) {
  if (port.discard) return;
  port.discard = true; port.length = 0; frameErrors++;
  // Garbage on either input while armed latches a fault (fail safe).
  if (controller.state == ARMED) controller.trip(SERIAL_FRAME_ERROR);
  reject(*port.stream, "SERIAL_FRAME_DISCARDED_SEND_NEWLINE");
}
void readPort(CommandPort& port) {
  uint32_t now = millis();
  if (port.length > 0 && uint32_t(now - port.lastByteMs) >= FRAME_TIMEOUT_MS) rejectFrame(port);
  // Bound work so a continuous stream cannot starve the controller timeout.
  for (int bytes = 0; bytes < 64 && port.stream->available() > 0; bytes++) {
    int value = port.stream->read(); port.lastByteMs = millis();
    if (value == '\r') continue;
    if (value == '\n') {
      if (!port.discard && port.length > 0) {
        port.buffer[port.length] = '\0';
        port.commands++;
        processCommand(port, port.buffer);
      }
      port.length = 0; port.discard = false;
    } else if (!port.discard) {
      if ((value < 32 && value != '\t') || value > 126 ||
          port.length >= sizeof(port.buffer) - 1) rejectFrame(port);
      else port.buffer[port.length++] = char(value);
    }
  }
}
void sendTelemetry(CommandPort& port, uint32_t now) {
  if (!port.telemetry || uint32_t(now - port.lastTelemetryMs) < TELEMETRY_INTERVAL_MS) return;
  port.lastTelemetryMs = now;
  // Drop periodic reports when congested instead of accumulating a backlog.
  if (port.stream->availableForWrite() >= 2048) printStatus(*port.stream);
}
void setup() {
  Serial.setTxBufferSize(4096);
  Serial.begin(115200);
  // UART output to the separate actuator board. Buffer sizes precede begin().
  Serial1.setRxBufferSize(512);
  Serial1.setTxBufferSize(1024);
  Serial1.begin(LINK_BAUD, SERIAL_8N1, Pins::LINK_RX, Pins::LINK_TX);
  beginXbox(controller, gamepad);
  if (ENABLE_IMU) {
    bool imuStarted = setupIMU();
    if (!imuStarted) {
      delay(1000);
      imuStarted = setupIMU();
    }
    if (!imuStarted)
      Serial.println("IMU initialization failed; send IMU_PROBE, then IMU_RETRY");
  }
  // No wait for Serial: the controller runs with the monitor closed, too.
}
void loop() {
  controller.tick(millis());
  readPort(usbPort);

  uint32_t now = millis();
  gamepad.setImuReady(!ENABLE_IMU || isIMUReady());
  pollXbox(now);
  if (ENABLE_IMU) updateIMU();
  const IMUData& pidImu = getIMUData();
  if (ENABLE_IMU && ENABLE_PID && pidImu.valid && pidImu.zeroed)
    leanPid.update(0.0f, pidImu.lean, pidImu.rates.x, pidImu.timestamp);
  else leanPid.reset();
  bool zeroButton = gamepad.connected && gamepad.received && gamepad.raw.zero;
  if (zeroButton && !lastZeroButton) {
    Serial.println(zeroForControl() ? "OK IMU_ZERO" : "ERR IMU_INVALID_OR_MOVING");
  }
  lastZeroButton = zeroButton;
  now = millis(); controller.tick(now);
  if (ENABLE_IMU && controller.state == ARMED && !isIMUReady()) controller.trip(IMU_INVALID);
  sendHardwareCommand(now);
  // This board reports requests; the separate actuator board owns outputs.
  sendTelemetry(usbPort, now);

  delay(1); // Let the Bluetooth/RTOS tasks run.
}
