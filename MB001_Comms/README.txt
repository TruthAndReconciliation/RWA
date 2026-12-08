MB001 communications and IMU board

Build MB001_Comms for an ESP32-S3 using the Arduino ESP32 core. Copy
WifiSecrets.example.h to WifiSecrets.h beside the sketch and enter the private
2.4 GHz network credentials locally. The project ignores this file. In the IDE
select ESP32S3 Dev Module and choose flash/PSRAM settings for your module.
For the project's N16R8 module the CLI compile command from RWA is:

  arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi MB001_Comms

Connect the communications board and the rc-motorcycle PlatformIO bench receiver
using 3.3 V UART, 115200 baud, 8N1:

  Comms GPIO17 TX -> receiver GPIO18 RX
  Comms GPIO18 RX <- receiver GPIO21 TX
  Comms GND       -- receiver GND

Use a shared ground with separate USB power and leave actuator power disconnected
for the bench procedure. GPIO17 on the hardware controller drives stepper pulses.
Confirm actual board headers, external loads and UART pin availability before wiring.

Mount the BNO055 X forward, Y left, Z up. Use GPIO8 SDA, GPIO9 SCL, address 0x28
and a 100 kHz bus. Verify breakout power/pull-ups and the external crystal
assumed by the team driver. IMU fusion mode 0x08 uses gyro and accelerometer.
The polling target is 100 Hz. Samples require complete reads, calibration 3/3
on both sensors, status 5, error 0, gravity magnitude between 8 and 11 m/s²
and successive samples within 50 ms. A sample older than 50 ms is invalid.
An I2C read failure clears the upright reference. After failed startup or a
sensor power cycle, check the wiring and reset the comms board to reconfigure.
The driver's startup reset takes about one second.

Commands work from USB serial (115200, LF or CRLF) or UDP port 4210 at
mb001-comms.local or the IP printed on USB. One Wi-Fi sender IP and source port
holds the existing 1 s inactivity lease. USB can also send bench inputs. The
lease provides no authentication. Use one command source on a private network.
Each UDP datagram ends a line; multiple LF-separated lines are accepted.

  IMU         Last complete sample and health. Check valid before using values.
              gravity/linear in m/s², gyro in degrees/s, lean/pitch in degrees,
              sample_ms in board uptime. Tilt comes from the gravity vector.
  IMU_ZERO    Hold calibrated sensor upright and stationary. Requires rate
              below 2 degrees/s and linear acceleration below 0.3 m/s².
  BRIDGE      Return link state, receiver-reported command freshness and latch,
              Wi-Fi state and error counters. DOWN makes receiver state unknown.
  A,B,T,E     Signed steering degrees [-50,50], brake [0,1], throttle [0,100],
              emergency [0,1]. Use decimal integers, commas and no spaces.
              0 requests retract and 1 requests extension. E=1 requests a latched stop.

Only validated four-field commands go out on Serial1, normalized and terminated
by LF. Each input is sent once. The sender chooses its update rate (e.g. 50 Hz
for testing). IMU/BRIDGE and rejected inputs do not refresh the command stream.
A fresh return report indicates receiver liveness; it does not acknowledge a
specific packet. UDP has no sequence number, delivery guarantee or replay
protection. Lean never supplies commanded steering. There is no speed estimator.

Bench procedure
1. Build the independent hardware project with 'pio run -e bench'. Select this
   bench environment for the receiver upload. It excludes all actuator objects.
   Use the USB connection appropriate for each board's console.
2. With both firmwares running, query BRIDGE. Expect link=UP, commands=STALE.
   Send 25,0,50,0. The hardware console should show A=25 B=0 T=50 E=0 and a
   higher accepted count. Observe fresh=0 once inputs stop for 250 ms.
3. On comms USB send 51,0,0,0 and PING. Expect ERR INVALID_COMMAND and no
   change to the receiver count. For receiver validation inject malformed LF
   frames directly using a 3.3 V USB-UART adapter with comms TX disconnected.
4. While sending commands over UDP, query IMU on USB. Calibrate gyro at rest
   and accelerometer on six faces. Hold upright and send IMU_ZERO. Check sign
   and magnitude at known positive/negative tilts and confirm advancing sample_ms.
   Disconnect the sensor on an unpowered setup, then boot without it and verify
   USB, Wi-Fi and UART commands still work with valid=0.
5. Send 0,1,0,1 then 0,0,0,0. The receiver should report latch=1 after both.
   Reset the receiver and verify latch=0. Interrupt only the return wire and
   verify BRIDGE reports DOWN after 500 ms. Interrupt only the forward wire
   while streaming and verify the receiver reports stale after 250 ms.
6. Verify timing under Wi-Fi load, IMU calibration, pin routing and receiver
   timeouts on the actual boards before the team uses the command interface.

Example UDP bench sender (use the printed IP if mDNS is unavailable):

  import socket, time
  board = ("mb001-comms.local", 4210)
  with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
      s.settimeout(2)
      for _ in range(50):
          s.sendto(b"25,0,50,0\n", board)
          time.sleep(0.02)
      s.sendto(b"BRIDGE", board)
      print(s.recvfrom(512)[0].decode())

Xbox controller on the communications board
Use the esp32_bluepad32 board package (4.1.0) to build MB001_Comms when pairing
the model 1914 controller. Choose ESP32S3 Dev Module, 16 MB flash, OPI PSRAM,
and USB CDC On Boot enabled for the native USB connection. The gamepad mapping
comes from MB001_Control: hold LB after a neutral report to arm, RT is throttle,
LT has brake priority, left stick X is steering, and B requests emergency.
Send XBOX over USB or Wi-Fi to inspect the raw input and mapping state.

While fresh gamepad reports arrive, the comms board sends one four-field UART
packet every 20 ms. Steering is the mapped -100..100 request divided by two
to degrees. Any positive mapped LT brake request becomes B=1. Releasing LB sends
neutral packets. A fault sends E=1 packets until the comms board is reset.
A disconnected or silent controller cannot continue sending nominal movement
requests. While the controller supplies fresh input, direct USB/UDP four-field
commands return ERR XBOX_ACTIVE. The hardware board must implement the matching
UART receiver and latch E=1 until hardware reset. The restored rc-motorcycle
manual USB firmware has no receiver yet. Keep actuator power disconnected during
the controller and two-board bench tests.

Xbox packet telemetry
Send XBOX for a one-shot report or TELEMETRY 1 for reports every 250 ms on
that input (USB or the current Wi-Fi client). TELEMETRY 0 stops them.
packet=A,B,T,E is the most recent Xbox packet actually written to UART.
packet_valid=0 means no Xbox packet has been written since startup, and
packet_ms is its send timestamp. Use fresh=1 and advancing packet_ms to
confirm live controller input; retained packet values are historical.
The original MB001_Control sketch has a separate STATUS/TELEMETRY format.
