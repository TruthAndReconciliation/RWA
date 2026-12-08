/*
  Temporary UART wiring test for the separate ESP32-S3 actuator board.
  Motor power must stay disconnected. This sketch never drives the motors.
  Control TX GPIO17 -> this board RX GPIO18; connect GND to GND.
*/
#include <Arduino.h>

constexpr int LINK_RX = 18;
constexpr int LINK_BAUD = 115200;
char frame[32];
size_t frameLength = 0;
bool discardFrame = false;
uint32_t framesReceived = 0;

void setup() {
  // Match the active-high relay and active-low stepper-enable assumptions in
  // the existing rc-motorcycle firmware while motor power is disconnected.
  digitalWrite(40, LOW);  pinMode(40, OUTPUT); // E-stop relay off
  digitalWrite(41, LOW);  pinMode(41, OUTPUT); // Brake relay off
  digitalWrite(42, LOW);  pinMode(42, OUTPUT); // Brake relay off
  digitalWrite(15, HIGH); pinMode(15, OUTPUT); // Stepper driver disabled

  Serial.begin(115200);
  Serial1.setRxBufferSize(512);
  Serial1.begin(LINK_BAUD, SERIAL_8N1, LINK_RX, -1);
  Serial.println("ACTUATOR_LINK_BENCH rx_gpio=18 baud=115200 outputs_disabled=1");
}

void loop() {
  while (Serial1.available()) {
    char value = char(Serial1.read());
    if (value == '\n') {
      if (!discardFrame && frameLength) {
        frame[frameLength] = '\0';
        ++framesReceived;
        Serial.printf("RX frame=%s count=%lu\n", frame, (unsigned long)framesReceived);
      } else if (discardFrame) {
        Serial.println("RX frame_too_long");
      }
      frameLength = 0;
      discardFrame = false;
    } else if (value == '\r') {
      // Accept CRLF as well as LF while checking the link.
    } else if (!discardFrame) {
      if (value < 32 || value > 126 || frameLength >= sizeof(frame) - 1)
        discardFrame = true;
      else frame[frameLength++] = value;
    }
  }
}
