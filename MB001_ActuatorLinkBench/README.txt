MB001 actuator board UART link test

Upload MB001_ActuatorLinkBench.ino to the ESP32-S3 actuator board. This is a
temporary link test, not the motor-control receiver. Keep actuator and motor
power disconnected. It disables the relay outputs and stepper driver using the
polarity assumptions in the existing rc-motorcycle firmware.

With power removed, wire control-board GPIO17 (Serial1 TX) to actuator-board
GPIO18 (Serial1 RX), and connect one GND pin on each board. Do not connect
5V/3V3 between boards or connect GPIO17 to GPIO17. Each board can use its own
USB cable for logic power. The BNO055 stays connected to the control board.

Open the actuator board's USB Serial Monitor at 115200. Expect
ACTUATOR_LINK_BENCH rx_gpio=18 baud=115200 outputs_disabled=1, then lines such
as RX frame=0,0,0,0 count=1. Move the Xbox stick and check that A changes only
within -20..20 after the control board arms. LT sends B=1; RT sends T up to 25.
Pressing X sends E=1 until the control board resets.

This sketch only prints received text. It does not parse commands or drive the
throttle servo, brake relays, steering stepper, or emergency relay. The original
rc-motorcycle firmware also does not receive A,B,T,E and starts homing at boot.
Do not connect actuator power until a validated receiver and hardware stop
behavior are implemented and tested.
