#include "CommsConfig.h"
#include "BridgeLogic.h"
#include "HardwareProtocol.h"
#include "WifiLink.h"
#include "imu_app.h"
#include "Controller.h"
#include "GamepadInput.h"
#include "XboxBle.h"

LineReader usbReader(MAX_COMMAND_LINE), controlReader(16);
uint32_t sent = 0, rejected = 0, lastReport = 0;
bool linkUp = false, fresh = false, emergency = false;
BenchController xboxController;
GamepadInput xboxInput;
uint32_t lastXboxSend = 0, xboxSent = 0;
bool xboxEmergency = false;
HardwareCommand lastXboxPacket{};
bool hasXboxPacket = false;
uint32_t lastXboxPacketMs = 0;
bool usbTelemetry = false, wifiTelemetry = false;
uint32_t lastUsbTelemetryMs = 0, lastWifiTelemetryMs = 0;
const uint32_t XBOX_SEND_INTERVAL_MS = 20;

void sendXboxCommand(uint32_t now) {
  xboxController.tick(now);
  bool current = xboxInput.connected && xboxInput.received &&
                 uint32_t(now - xboxInput.lastReportMs) < GamepadInput::TIMEOUT_MS;
  if (xboxController.state == FAULT) xboxEmergency = true;
  if ((!current && !xboxEmergency) || uint32_t(now - lastXboxSend) < XBOX_SEND_INTERVAL_MS) return;
  lastXboxSend = now;
  HardwareCommand command{};
  if (xboxEmergency) command.emergency = 1;
  else if (xboxController.state == ARMED) {
    command.angle = xboxController.target.steering / 2;
    command.brake = xboxController.target.brake > 0 ? 1 : 0;
    command.throttle = xboxController.target.throttle;
  }
  char packet[20];
  size_t n = serializeCommand(command, packet, sizeof(packet));
  if (n && Serial1.availableForWrite() >= int(n)) {
    Serial1.write((const uint8_t*)packet, n);
    ++sent;
    ++xboxSent;
    lastXboxPacket = command;
    lastXboxPacketMs = now;
    hasXboxPacket = true;
  }
}

// Drain USB diagnostics in chunks so a full or disconnected console cannot stall sampling.
char usbReply[400];
size_t usbOffset = 0, usbLength = 0;
uint32_t usbDropped = 0;

void flushUsbReply() {
  int room = Serial.availableForWrite();
  if (room <= 0 || usbOffset == usbLength) return;
  size_t n = usbLength - usbOffset;
  if (n > size_t(room)) n = room;
  usbOffset += Serial.write((const uint8_t*)usbReply + usbOffset, n);
}

void replyTo(bool wifi, const char* text) {
  if (wifi) sendToWifiClient(text);
  else if (usbOffset == usbLength) {
    usbOffset = 0;
    snprintf(usbReply, sizeof(usbReply), "%s\n", text);
    usbLength = strlen(usbReply);
    flushUsbReply();
  } else ++usbDropped;
}

void sendXboxStatus(bool wifi) {
  char text[280];
  snprintf(text, sizeof(text),
           "XBOX connected=%d fresh=%d state=%s fault=%s rt=%d lt=%d x=%d lb=%d b=%d packet=%d,%d,%d,%d packet_valid=%d packet_ms=%lu sent=%lu",
           xboxInput.connected,
           xboxInput.received && uint32_t(millis() - xboxInput.lastReportMs) < GamepadInput::TIMEOUT_MS,
           stateName(xboxController.state), faultName(xboxController.fault),
           xboxInput.raw.throttle, xboxInput.raw.brake, xboxInput.raw.steering,
           xboxInput.raw.enable, xboxInput.raw.stop,
           lastXboxPacket.angle, lastXboxPacket.brake, lastXboxPacket.throttle,
           lastXboxPacket.emergency, hasXboxPacket,
           (unsigned long)lastXboxPacketMs, (unsigned long)xboxSent);
  replyTo(wifi, text);
}

void handleCommand(const char* line, bool wifi) {
  char text[384];
  if (strcmp(line, "XBOX") == 0) {
    sendXboxStatus(wifi);
    return;
  } else if (strcmp(line, "TELEMETRY 1") == 0 ||
             strcmp(line, "TELEMETRY 0") == 0) {
    (wifi ? wifiTelemetry : usbTelemetry) = line[10] == '1';
    replyTo(wifi, "OK");
    return;
  } else if (strcmp(line, "BRIDGE") == 0) {
    char network[180];
    formatWifiStatus(network, sizeof(network), millis());
    snprintf(text, sizeof(text), "BRIDGE link=%s commands=%s latch=%s %s sent=%lu rejected=%lu usb_errors=%lu link_errors=%lu usb_dropped=%lu",
             linkUp ? "UP" : "DOWN", linkUp ? (fresh ? "FRESH" : "STALE") : "UNKNOWN",
             linkUp ? (emergency ? "1" : "0") : "UNKNOWN", network,
             (unsigned long)sent, (unsigned long)rejected, (unsigned long)usbReader.errors,
             (unsigned long)controlReader.errors, (unsigned long)usbDropped);
  } else if (strcmp(line, "IMU") == 0) {
    const IMUData& d = getIMUData();
    snprintf(text, sizeof(text), "IMU valid=%d zeroed=%d sample_ms=%lu gravity=%.3f,%.3f,%.3f linear=%.3f,%.3f,%.3f gyro=%.3f,%.3f,%.3f lean=%.2f pitch=%.2f gyro_cal=%d accel_cal=%d status=%d error=%d",
             d.valid, d.zeroed, (unsigned long)d.timestamp, d.gravity.x,d.gravity.y,d.gravity.z,
             d.acceleration.x,d.acceleration.y,d.acceleration.z,d.rates.x,d.rates.y,d.rates.z,
             d.valid ? d.lean : NAN,d.valid ? d.pitch : NAN,d.gyroCal,d.accelCal,d.status,d.error);
  } else if (strcmp(line, "IMU_ZERO") == 0) {
    replyTo(wifi, zeroIMU() ? "OK IMU_ZERO" : "ERR IMU_INVALID_OR_MOVING");
    return;
  } else {
    if (xboxEmergency || (xboxInput.connected && xboxInput.received &&
        uint32_t(millis() - xboxInput.lastReportMs) < GamepadInput::TIMEOUT_MS)) {
      ++rejected;
      replyTo(wifi, "ERR XBOX_ACTIVE");
      return;
    }
    HardwareCommand command;
    char packet[20];
    size_t n = parseCommand(line, command) ? serializeCommand(command, packet, sizeof(packet)) : 0;
    if (!n || Serial1.availableForWrite() < int(n)) {
      ++rejected;
      replyTo(wifi, n ? "ERR UART_BUSY" : "ERR INVALID_COMMAND");
      return;
    }
    Serial1.write((const uint8_t*)packet, n);
    ++sent;
    return;
  }
  replyTo(wifi, text);
}

void handleWifiCommand(const char* line) { handleCommand(line, true); }

void setup() {
  Serial.begin(115200);
  Serial1.setRxBufferSize(1024);
  Serial1.begin(LINK_BAUD, SERIAL_8N1, CommsPins::LINK_RX, CommsPins::LINK_TX);
  beginXbox(xboxController, xboxInput);
  beginWifi();
  if (!setupIMU()) Serial.println("IMU initialization failed; check sensor and reset comms");
}

void loop() {
  pollXbox(millis());
  sendXboxCommand(millis());
  updateIMU();
  flushUsbReply();
  uint32_t now = millis();
  controlReader.expire(now);
  for (int i = 0; i < 64 && Serial1.available(); ++i) {
    if (controlReader.feed(Serial1.read(), now) != LINE_READY) continue;
    const char* s = controlReader.line();
    if (strlen(s) != 6 || strncmp(s, "RX ", 3) || s[4] != ' ' ||
        (s[3] != '0' && s[3] != '1') || (s[5] != '0' && s[5] != '1')) {
      ++controlReader.errors;
      continue;
    }
    lastReport = now;
    linkUp = true;
    fresh = s[3] == '1';
    emergency = s[5] == '1';
  }
  if (uint32_t(now - lastReport) >= 500) linkUp = false;
  if (usbReader.expire(now)) replyTo(false, "ERR USB_PARTIAL");
  for (int i = 0; i < 64 && Serial.available(); ++i) {
    FeedResult r = usbReader.feed(Serial.read(), now);
    if (r == LINE_READY) handleCommand(usbReader.line(), false);
    if (r == LINE_REJECTED) replyTo(false, "ERR USB_FRAME");
  }
  pollWifi(now, handleWifiCommand);
  if (usbTelemetry && uint32_t(now - lastUsbTelemetryMs) >= 250) {
    lastUsbTelemetryMs = now;
    sendXboxStatus(false);
  }
  if (wifiTelemetry && uint32_t(now - lastWifiTelemetryMs) >= 250) {
    lastWifiTelemetryMs = now;
    sendXboxStatus(true);
  }
  delay(1);
}
