// Exercise the sketch scheduler with a simulated I2C register bank and Wi-Fi transport.
#include "../MB001_Comms/MB001_Comms.ino"
#include <cassert>

#include <WiFiUdp.h>
void beginXbox(BenchController&, GamepadInput&) {}
void pollXbox(uint32_t) {}
void formatXboxHealth(char*, size_t) {}

int main() {
  Wire.fail = true;
  setup();
  Serial.rx = "XBOX\n";
  loop();
  assert(Serial.tx.find("packet=0,0,0,0 packet_valid=0") != std::string::npos);
  Serial.rx = "TELEMETRY 1\n";
  loop();
  assert(usbTelemetry);
  network::send("25,0,50,0"); loop();
  assert(!isIMUReady() && !zeroIMU() && Serial1.tx == "25,0,50,0\n");
  network::send("0,1,0,1", 2);
  loop();
  assert(sent == 1 && network::lastReply.ip == 2 && network::lastReply.data == "ERR BRIDGE_BUSY\n");
  network::send(std::string(513, '9'));
  loop();
  assert(sent == 1 && network::lastReply.data == "ERR BRIDGE_PACKET_TOO_LONG\n");
  Wire.fail = false;
  uint8_t ids[] = {0xa0,0xfb,0x32,0x0f};
  memcpy(Wire.regs,ids,4);
  Wire.regs[0x35] = 0x3c; Wire.regs[0x39] = 5;
  Wire.regs[0x32] = 0xd5; Wire.regs[0x33] = 3; // Z = 9.81 m/s^2
  assert(setupIMU());
  for (int i=0;i<100;++i) {
    mockMs += 9; network::send("0,0,0,0"); loop();
  }
  assert(sent == 101 && isIMUReady());
  network::send("IMU_ZERO"); loop(); assert(network::lastReply.data == "OK IMU_ZERO\n");
  Wire.regs[0x14] = 32;
  mockMs += 10; network::send("IMU_ZERO"); loop();
  assert(network::lastReply.data == "ERR IMU_INVALID_OR_MOVING\n");
  Wire.regs[0x14] = 0; Wire.regs[0x28] = 32;
  mockMs += 10; loop(); assert(!zeroIMU());
  network::send("IMU"); loop(); assert(network::lastReply.data.find("valid=1") != std::string::npos);
  mockMs += 51; assert(!isIMUReady() && !getIMUData().zeroed);
  network::send("STOP"); loop(); assert(sent == 101 && network::lastReply.data == "ERR INVALID_COMMAND\n");
  Serial1.rx = "RX 1 1\n"; network::send("BRIDGE"); loop();
  assert(network::lastReply.data.find("link=UP commands=FRESH latch=1") != std::string::npos);
  Wire.fail = true; mockMs += 501; network::send("BRIDGE"); loop();
  assert(!isIMUReady() && network::lastReply.data.find("link=DOWN commands=UNKNOWN") != std::string::npos);
  Serial.rx = "0,1,0,1\r\n";
  loop();
  assert(sent == 102 && Serial1.tx.substr(Serial1.tx.size()-8) == "0,1,0,1\n");
  Serial.rx = "2\r5,0,50,0\n";
  loop(); assert(sent == 102);
  puts("PASS sketch scheduling, IMU health and zeroing, command routing and receiver status");
}
