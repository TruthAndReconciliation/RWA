# MB001 RC motorcycle firmware

`MB001_Comms` is the Arduino firmware for the Wi-Fi and IMU ESP32-S3. It reads the BNO055, accepts USB or gated UDP input and sends validated steering, brake, throttle and emergency requests to the independent **rc-motorcycle** PlatformIO project. The hardware receiver exposes those requests to the hardware team and reports freshness and its emergency latch. Its default bench environment leaves all actuator drivers out of the build.

See the [comms build, wiring, protocol, IMU and two-board bench procedure](MB001_Comms/README.txt). The hardware project's README covers its PlatformIO environments and receiver API.

`MB001_Control` is the earlier standalone Xbox/Bluepad32 controller. It uses its own legacy commands and wiring. Its [controller instructions](MB001_Control/README.txt) apply to that firmware only.

## Legacy MB001_Control

The following controls and states apply when running the earlier Xbox controller sketch.

### Xbox controller (movement)

| Input | Action |
|---|---|
| Hold **LB** | Arms the board. First release LB, both triggers and the stick, then hold LB while the triggers and stick stay neutral. Releasing LB disarms and resets requests to 0. |
| **RT** | Throttle request, 0–100%. |
| **LT** | Brake request, 0–100%. Brake wins over throttle. |
| **Left stick X** | Steering request, -100 to 100. |
| **B** | Latches `USER_STOP`. Needs `CLEAR_FAULT` to recover. |

### States and fault codes

`STATUS` shows `state=` as `DISARMED`, `ARMED` or `FAULT`. A fault stays latched until `CLEAR_FAULT`, and `fault=` keeps the **first** cause:

| Fault | Cause |
|---|---|
| `NONE` | No fault. |
| `USER_STOP` | `STOP` command or the Xbox **B** button. |
| `SERIAL_FRAME_ERROR` | Bad data on USB or the link while armed. |
| `GAMEPAD_DISCONNECTED` | Xbox controller disconnected while armed. |
| `GAMEPAD_TIMEOUT` | No new Xbox input for 500 ms while armed. |
| `COMMAND_TIMEOUT` | Backup watchdog: no new movement request for 2 s while armed. |

## Running the tests

```
cd verification
g++ -std=c++17 -fsanitize=address,undefined comms_test.cpp ../MB001_Comms/BridgeLogic.cpp -o comms_test && ./comms_test
g++ -std=c++17 -fsanitize=address,undefined controller_test.cpp ../MB001_Control/Controller.cpp ../MB001_Control/Protocol.cpp -o controller_test && ./controller_test
g++ -std=c++17 -fsanitize=address,undefined gamepad_test.cpp ../MB001_Control/GamepadInput.cpp ../MB001_Control/Controller.cpp -o gamepad_test && ./gamepad_test
g++ -std=c++17 -fsanitize=address,undefined -Istubs ble_adapter_test.cpp ../MB001_Control/XboxBle.cpp ../MB001_Control/GamepadInput.cpp ../MB001_Control/Controller.cpp -o ble_adapter_test && ./ble_adapter_test
```

The integration test uses simulated serial, Wi-Fi delivery and BNO055 registers. From `verification`:

```sh
test_config=$(mktemp -d)
cp ../MB001_Comms/WifiSecrets.example.h "$test_config/WifiSecrets.h"
c++ -std=c++17 -fsanitize=address,undefined -Iimu_stubs -I"$test_config" integration_test.cpp ../MB001_Comms/{BridgeLogic,WifiLink,HardwareProtocol,bno055,imu_math,imu_app}.cpp -o /tmp/comms-integration
/tmp/comms-integration
```
