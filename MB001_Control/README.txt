MB001 CONTROL BOARD — Xbox Bluetooth and BNO055 bench firmware

CURRENT BRAKE/LINK BENCH BUILD (0.8.2-proportional-bench): FeatureConfig.h
sets ENABLE_IMU=false and ENABLE_PID=false. The BNO055 may be unplugged.
The controller arms after a neutral Xbox report without waiting for the IMU.
LT still sends B=1 with T=0 and E=0; PID never modifies A. Full left-stick
travel maps proportionally to -20..20 degrees, and full RT travel maps
proportionally to 0..25% throttle. X, a confirmed Xbox disconnect,
or another latched control fault still sends E=1. STATUS reports imu_enabled=0
and pid_enabled=0; IMU commands return ERR IMU_DISABLED_IN_FEATURE_CONFIG.
To restore IMU/PID later, change both switches to true, reconnect the sensor,
and validate its steering direction with actuator power disconnected. The
IMU and PID sections below describe that later configuration.

Open MB001_Control.ino in Arduino IDE using esp32_bluepad32 4.1.0.
For the project's N16R8 module choose 16 MB flash, OPI PSRAM, and USB CDC
On Boot enabled when using the native USB port. Keep actuator power disconnected.

The Xbox 1914 pairs directly over BLE. It arms automatically after the first
fresh report with neutral stick and released triggers. With ENABLE_IMU=true,
arming also requires a valid IMU.
RT requests 0..100% throttle. The UART output scales the full trigger range
to MAX_THROTTLE_PERCENT (currently 25) in ControlLimits.h. Set that constant
to 100 and re-upload to use the full range. LT requests braking and suppresses throttle. Left stick X
requests steering. X latches
emergency. Y requests an upright IMU zero on its next press. Hold the sensor
stationary and truly upright when pressing Y. The USB IMU_ZERO command has
the same effect. A refused zero prints ERR IMU_INVALID_OR_MOVING.

Connect the BNO055 to GPIO8 SDA, GPIO9 SCL, 3.3 V and GND. Address is 0x28,
bus frequency 100 kHz, IMU fusion mode uses gyro and accelerometer.
The sensor must achieve gyro calibration 3/3 before valid=1. Accelerometer
calibration is reported but does not block bench arming or UART packets. Its
gravity magnitude and sensor status must still pass the validity checks.
A full accelerometer calibration 3/3 is required for IMU_SAVE. IMU_ZERO can
set the temporary upright reference when the sensor is valid and stationary,
even if accel_cal is below 3. This reference is not saved across resets.
A Y press establishes the mounting upright reference, not the sensor's internal
gyro/accelerometer calibration. After the sensor reaches gyro/accelerometer 3/3, hold the
motorcycle still, and send IMU_SAVE on USB. The command stores the BNO055
22-byte offset/radius profile in this ESP32's NVS partition. On later boots
the sketch restores that profile before sampling. STATUS shows
imu_profile_restored=1 when a saved profile was loaded. A save requires a
valid stationary IMU and DISARMED state. A flash erase, module replacement,
or changed mounting requires calibration and a new save. The upright Y
reference is still set separately after each boot.
A failed read or sample older than 50 ms invalidates IMU data and zero.
When ENABLE_IMU=true, an invalid IMU while armed latches IMU_INVALID.

STATUS and TELEMETRY 1 show gamepad requests, current IMU health and the last
four-field packet actually written on UART. GAMEPAD mapped_angle,
mapped_brake and mapped_throttle show the stick and trigger mapping even while
disarmed. Read these only when GAMEPAD fresh=1. GAMEPAD report_age_ms is the
time since the latest input report; last_gap_ms and max_gap_ms measure gaps
between reports since connection. Bluepad32 may stop sending reports while a
control is held in one place. The board keeps the last request while the
controller remains connected; GAMEPAD fresh=0 can coexist with an active
packet. A confirmed disconnect or X press latches E=1. PACKET a,b,t,e show what was
actually sent; movement fields stay zero until a fresh neutral report arms the controller
(and, when enabled, the IMU is valid). TELEMETRY 0 stops periodic output.
The packet is A,B,T,E followed by newline. A is steering [-20,20] degrees,
B is binary brake [0,1] (any LT request becomes 1), T is throttle [0,100],
E is emergency. STATUS throttle_limit shows the active maximum; GAMEPAD
mapped_throttle and PACKET t show the scaled output. This board sends a
packet every 20 ms while the Xbox remains connected. USB DISARM disarms and sends a
neutral packet. Reset the board to allow automatic arming again. A fault sends E=1 until board reset. The separate actuator board
must independently validate frames, time out stale input, and latch E=1 until
hardware reset. The restored rc-motorcycle firmware lacks that UART receiver.

Serial1 TX GPIO17 is the outgoing packet pin; Serial1 RX GPIO18 is reserved.
Connect TX17 to the actuator board's UART RX and share ground. Check actuator
board pin assignments before wiring. No actuator drivers are initialized here.
After IMU_ZERO or Y sets the upright reference, PID uses lean and gyro X to
correct the Xbox steering request toward zero lean. The PID correction is
limited to +/-10 degrees, then the combined A packet is clamped to +/-20 degrees.
Before upright zero, the Xbox steering request is still clamped to +/-20 degrees
and PID applied=0. PID candidate_a shows the clamped combined request; PACKET a
shows the last value actually sent. The default gains and PID_STEERING_SIGN in
PidTuning.h are unverified. Check the sign with the actuator disconnected and
supported motorcycle before applying power. Reversing the correction requires
changing PID_STEERING_SIGN to -1 and re-uploading.

Bench checks: send VERSION over USB at 115200 baud and expect
0.8.2-proportional-bench. Send STATUS, pair the controller, and verify live
GAMEPAD and PACKET values. In the current bench configuration, expect PID
applied=0, imu_enabled=0, and pid_enabled=0. Press LT and verify PACKET
b=1 t=0 e=0; release LT and verify b=0. Test X and check PACKET e=1
remains until reset. With the
actuator board disconnected, use a 3.3 V UART adapter to inspect TX17 packets.
Do not connect actuator power for these checks.

The sketch tries sensor initialization again one second after an initial
failure, before the controller begins running. If sample_ms stays 0 after
reset, send IMU_PROBE while DISARMED. It reports
I2C acknowledgement codes for addresses 0x28 and 0x29 (0 means detected).
The driver expects 0x28. If 0x28 acknowledges, send IMU_RETRY to reinitialize
and report success or failure without rebooting the ESP32. A retry can take
about one second because the BNO055 driver resets the sensor. A device at
0x29 requires correcting the BNO055 address selection or driver address.
The bus timeout is 50 ms, matching the standalone IMU prototype.

For a sensor that acknowledges 0x28 but keeps status=1 and zero gravity,
send IMU_DIAG and record its raw chip ID, operating mode, power mode, clock,
self-test and system error. IMU_RETRY_RAW reinitializes the sensor without
loading the saved calibration profile. It does not erase the stored profile.
After this command, wait a few seconds and check STATUS again. Keep the
controller DISARMED for all diagnostic commands.
